#include "Boss系统.h"
#include "常量表.h"
#include "设置数据.h"

/*
Boss 系统实现

弹幕参数一律取自常量表第十五组，故调参不必改本文件；
所有弹幕都用 store.spawn_projectile(..., bullet_owner::enemy) 生成，
命中判定仍由战斗系统统一结算，本模块不下任何战斗结论
*/

using namespace Stardust_Barrage;

namespace
{
        //角度转弧度
        float deg_to_rad(float deg)
        {
                return deg * (std::numbers::pi_v<float> / 180.0f);
        }

        //由 from 指向 to 的角度（度）
        float angle_to(const vec2& from, const vec2& to)
        {
                vec2 diff = to - from;
                return atan2f(diff.y, diff.x) * (180.0f / std::numbers::pi_v<float>);
        }
}

//接入事件总线
Boss_System::Boss_System(SilverEngine::Event_Broker& broker)
        : node(broker, "Boss_System", vector<SilverEngine::Event>{}, nullptr)
{
        //纯发送方：只发布阶段切换事件，不订阅任何事件
}

//复位
void Boss_System::reset(void)
{
        pattern_turn = 0;
}

//取当前在场的首领
enemy* Boss_System::current_boss(Entity_Store& store) const
{
        for (enemy& foe : store.enemies())
        {
                if (foe.kind == enemy_kind::boss)
                        return &foe;
        }
        return nullptr;
}

//推进一帧
void Boss_System::update(float dt, Entity_Store& store)
{
        //无首领在场则空转
        enemy* boss = current_boss(store);
        if (boss == nullptr)
                return;

        //---------- 阶段推进：按血量比例均分 ----------
        float ratio = 1.0f;
        if (boss->max_hp > 0)
                ratio = static_cast<float>(boss->hp) / static_cast<float>(boss->max_hp);
        if (ratio < 0.0f)
                ratio = 0.0f;
        if (ratio > 1.0f)
                ratio = 1.0f;

        int phase = static_cast<int>((1.0f - ratio)
                * static_cast<float>(setting::boss_phase_count));
        if (phase < 0)
                phase = 0;
        if (phase >= setting::boss_phase_count)
                phase = setting::boss_phase_count - 1;

        //阶段变化：重置节拍与交替计数、发事件、并立即发一轮（给玩家"变招"的强反馈）
        if (phase != boss->phase)
        {
                boss->phase = phase;
                boss->pattern_timer = interval_of(phase);
                pattern_turn = 0;

                publish_boss_phase(phase, ratio, boss->pos);
                fire_pattern(*boss, store, phase);
                return;
        }

        //---------- 弹幕节拍 ----------
        boss->pattern_timer -= dt;
        if (boss->pattern_timer > 0.0f)
                return;

        boss->pattern_timer = interval_of(phase);
        fire_pattern(*boss, store, phase);
}

//按阶段释放一轮弹幕
void Boss_System::fire_pattern(enemy& boss, Entity_Store& store, int phase)
{
        switch (phase)
        {
        case 0:
        {
                //阶段一：环形与扇形交替（偶数轮环形，奇数轮扇形）
                if ((pattern_turn % 2) == 0)
                {
                        float base_deg = static_cast<float>(rng(0, 359));
                        float step = 360.0f / static_cast<float>(setting::boss_ring_count);

                        for (int k = 0; k < setting::boss_ring_count; k++)
                                fire_at_angle(boss, store, base_deg + step * static_cast<float>(k));
                }
                else
                {
                        //扇形：以"指向玩家"为中心均匀展开
                        float aim = angle_to(boss.pos, store.hero().pos);
                        float half = setting::boss_fan_spread_deg * 0.5f;
                        int count = setting::boss_fan_count;
                        float step = (count > 1)
                                ? setting::boss_fan_spread_deg / static_cast<float>(count - 1)
                                : 0.0f;

                        for (int k = 0; k < count; k++)
                                fire_at_angle(boss, store, aim - half + step * static_cast<float>(k));
                }
                break;
        }
        case 1:
        {
                //阶段二：对生螺旋（每轮转一个固定角）+ 追踪单发
                boss.spiral_angle += deg_to_rad(setting::boss_spiral_step_deg);
                float base = boss.spiral_angle * (180.0f / std::numbers::pi_v<float>);

                fire_at_angle(boss, store, base);
                fire_at_angle(boss, store, base + 180.0f);
                fire_at_angle(boss, store, angle_to(boss.pos, store.hero().pos));
                break;
        }
        default:
        {
                //阶段三：双重螺旋（四条）+ 扇形爆发
                boss.spiral_angle += deg_to_rad(setting::boss_spiral_step_deg);
                float base = boss.spiral_angle * (180.0f / std::numbers::pi_v<float>);
                float offset = setting::boss_double_ring_offset_deg;

                fire_at_angle(boss, store, base);
                fire_at_angle(boss, store, base + 180.0f);
                fire_at_angle(boss, store, base + offset);
                fire_at_angle(boss, store, base + offset + 180.0f);

                //扇形爆发：以"指向玩家"为中心，张角加倍、发数加二
                float aim = angle_to(boss.pos, store.hero().pos);
                float half = setting::boss_fan_spread_deg;
                int count = setting::boss_fan_count + 2;
                float step = (count > 1)
                        ? (setting::boss_fan_spread_deg * 2.0f) / static_cast<float>(count - 1)
                        : 0.0f;

                for (int k = 0; k < count; k++)
                        fire_at_angle(boss, store, aim - half + step * static_cast<float>(k));
                break;
        }
        }

        pattern_turn++;
}

//阶段对应的弹幕节拍
float Boss_System::interval_of(int phase) const
{
        switch (phase)
        {
        case 0:
                return setting::boss_pattern_interval_1;
        case 1:
                return setting::boss_pattern_interval_2;
        default:
                return setting::boss_pattern_interval_3;
        }
}

//按角度发射一发敌弹
void Boss_System::fire_at_angle(const enemy& boss, Entity_Store& store, float angle_deg)
{
        float rad = deg_to_rad(angle_deg);
        vec2 dir{ cosf(rad), sinf(rad) };

        store.spawn_projectile(boss.pos, dir * setting::boss_bullet_speed,
                setting::boss_bullet_radius, setting::boss_bullet_damage,
                setting::boss_bullet_life, bullet_owner::enemy);
}

//发布阶段切换事件
void Boss_System::publish_boss_phase(int phase, float hp_ratio, const vec2& pos)
{
        shared_ptr<SilverEngine::Event> evt = node.build_event(event_category_combat,
                event_tag_boss_phase);

        //引擎 build 内部 new(nothrow)，分配失败返回空指针，必须判空
        if (evt == nullptr)
                return;

        evt->config[event_field_phase] = phase;
        evt->config[event_field_hp_ratio] = hp_ratio;
        //阶段切换位置一并下发：表现层据此在原地放一圈扩散环
        evt->config[event_field_pos_x] = pos.x;
        evt->config[event_field_pos_y] = pos.y;

        node.send(evt);
}
