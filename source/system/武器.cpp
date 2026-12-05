#include "武器.h"
#include "设置数据.h"
#include "../foundation/视口.h"

/*
武器实现

出膛是"生成"动作，故必须发生在主循环重建世界索引之前（见 帧推进.h 的帧序约定）；
Fire 事件在出膛的同一处发布，表现层因此与弹丸出生严格同帧，不会有延迟感。

瞄准模式（设置项 combat.aim_mode）：
<1>0 自动索敌：朝向取射程内最近的敌人，无目标不开火（本作原行为）
<2>1 鼠标校准：朝向取"玩家 → 鼠标世界点"，但仍需射程内有敌人才开火
<3>2 鼠标自由：朝向取鼠标世界点，且按冷却即可开火（不需要索敌）
鼠标世界点由 视口::pointer_world 反解，本模块不直接接触窗口系统的输入接口
*/

using namespace Stardust_Barrage;

//接入事件总线
Weapon_System::Weapon_System(SilverEngine::Event_Broker& broker)
        : node(broker, "Weapon_System", vector<SilverEngine::Event>{}, nullptr)
{
        //纯发送方：出膛时发布 Fire 事件，不订阅任何事件
}

//推进一帧
void Weapon_System::update(Entity_Store& store)
{
        player& hero = store.hero();

        //玩家阵亡则停火
        if (!hero.alive)
                return;

        //索敌：取射程内最近的敌人方向
        vec2 dir{ 0.0f, 0.0f };
        bool found = store.nearest_enemy(hero.pos, setting::weapon_range, dir);

        //瞄准模式（每帧现取，设置一改下一帧即生效）
        int aim_mode = config::get().combat.aim_mode;

        //鼠标模式：朝向改由"玩家 → 鼠标世界点"给出
        if (aim_mode >= 1)
        {
                vec2 to_pointer = view::pointer_world() - hero.pos;

                //鼠标与玩家几乎重合时不改朝向（保持上一次，避免方向抖动）
                if (to_pointer.length_sq() > 4.0f)
                        hero.aim = vec_normalize(to_pointer);
        }
        //自动索敌模式：有目标则更新朝向（无目标时保持上一次朝向待机）
        else if (found)
                hero.aim = dir;

        //开火条件：鼠标自由模式不需要索敌；其余两种模式必须有目标
        bool can_fire = (aim_mode >= 2) ? true : found;

        //不满足开火条件则不开火
        if (!can_fire)
                return;

        //冷却未结束不开火
        if (hero.fire_timer > 0.0f)
                return;

        //基础伤害取当前设置值（设置一改，下一发出膛即按新值结算）
        const config::combat_setting& fight = config::get().combat;

        //---------- 伤害：基础值 x 局内伤害倍率，再按暴击倍率放大 ----------
        float damage_value = static_cast<float>(fight.weapon_damage) * hero.stats.damage_mul();

        //暴击掷定（万分位精度；概率为 0 时恒不暴击）
        bool crit = false;
        if (hero.stats.crit_chance > 0.0f)
        {
                float roll = static_cast<float>(rng(0, 9999)) / 10000.0f;
                crit = roll < hero.stats.crit_chance;
        }
        if (crit)
                damage_value *= hero.stats.crit_mul();

        int damage = static_cast<int>(lround(static_cast<double>(damage_value)));
        if (damage < 1)
                damage = 1;

        //---------- 多重弹：以瞄准方向为中心，在该角度内均匀散开 ----------
        int bullet_count = 1 + hero.stats.bullet_count_add;
        if (bullet_count < 1)
                bullet_count = 1;

        //瞄准角与发散全角（弧度）
        float aim_angle = atan2f(hero.aim.y, hero.aim.x);
        float spread = setting::weapon_multishot_spread_deg
                * (std::numbers::pi_v<float> / 180.0f);

        //弹丸存活时长取"射程 / 弹速"，使弹丸恰在射程边缘消散
        float bullet_life = setting::weapon_range / setting::weapon_bullet_speed;

        for (int k = 0; k < bullet_count; k++)
        {
                //单发时偏移为 0；多发时在 [-spread/2, +spread/2] 内均匀取值
                float offset = 0.0f;
                if (bullet_count > 1)
                        offset = spread * (static_cast<float>(k)
                                / static_cast<float>(bullet_count - 1) - 0.5f);

                float angle = aim_angle + offset;
                vec2 shot_dir{ cosf(angle), sinf(angle) };

                store.spawn_projectile(hero.pos, shot_dir * setting::weapon_bullet_speed,
                        setting::weapon_bullet_radius, damage, bullet_life, bullet_owner::player,
                        hero.stats.pierce_add, crit);
        }

        //枪口迸发：把出膛位置与朝向交给表现层（表现层只画效果，不改任何状态）
        publish_fire(hero.pos, hero.aim);

        //重置冷却：射击间隔按射速倍率缩短（倍率越高，间隔越短）
        hero.fire_timer = fight.weapon_cooldown / hero.stats.fire_rate_mul();
        shot_num++;
}

//本局累计出膛数
int Weapon_System::shot_fired(void) const
{
        return shot_num;
}

//复位
void Weapon_System::reset(void)
{
        shot_num = 0;
}

//发布出膛事件
void Weapon_System::publish_fire(const vec2& pos, const vec2& aim)
{
        shared_ptr<SilverEngine::Event> evt = node.build_event(event_category_combat, event_tag_fire);

        //引擎 build 内部 new(nothrow)，分配失败返回空指针，必须判空
        if (evt == nullptr)
                return;

        evt->config[event_field_pos_x] = pos.x;
        evt->config[event_field_pos_y] = pos.y;
        evt->config[event_field_aim_x] = aim.x;
        evt->config[event_field_aim_y] = aim.y;

        node.send(evt);
}

