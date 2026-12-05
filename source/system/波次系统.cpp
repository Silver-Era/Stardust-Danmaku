#include "波次系统.h"
#include "常量表.h"
#include "设置数据.h"
#include "视口.h"

/*
波次系统实现
*/

using namespace Stardust_Barrage;

//接入事件总线
Wave_System::Wave_System(SilverEngine::Event_Broker& broker)
        : node(broker, "Wave_System", vector<SilverEngine::Event>{}, nullptr)
{
        //纯发送方：只发布 Wave 事件，不订阅任何事件
}

//推进一帧
void Wave_System::update(float dt, Entity_Store& store)
{
        //累计本局时间
        elapsed += dt;

        //按时间推算当前难度档位
        int now_wave = 1 + static_cast<int>(elapsed / setting::spawn_rate_period);

        //跨档则发布波次事件，供界面提示与统计消费
        if (now_wave != wave_num)
        {
                wave_num = now_wave;

                shared_ptr<SilverEngine::Event> evt = node.build_event(event_category_combat,
                        event_tag_wave);
                if (evt != nullptr)
                {
                        evt->config[event_field_wave] = wave_num;
                        evt->config[event_field_rate] = spawn_rate();
                        node.send(evt);
                }
        }

        //---------- 首领档调度 ----------
        //本档为首领档、当前无首领在场、且本档尚未生成过 → 生成一只。
        //"无首领在场"这一条同时避免了下一档到来时前一只还活着而出现双首领
        if (boss_wave(wave_num) && !store.boss_present() && boss_wave_done != wave_num)
        {
                spawn_boss(store);
                boss_wave_done = wave_num;
        }

        //同屏敌人已达上限则暂停投放（保护性能，不改变难度进度）
        //上限取自设置，故设置界面一调，下一帧的投放判定即随之改变
        if (store.enemy_alive() >= config::get().difficulty.enemy_cap)
                return;

        //投放速率：首领在场期间按缩放比例压低杂兵压力，让玩家能专注破 Boss
        float rate = spawn_rate();
        if (store.boss_present())
                rate *= setting::boss_spawn_rate_scale;

        //投放计时推进
        timer -= dt;

        //未到投放时刻
        if (timer > 0.0f)
                return;

        //投放一只并把计时重置为一个投放间隔
        spawn_one(store);
        timer = 1.0f / rate;
}

//当前波次
int Wave_System::wave(void) const
{
        return wave_num;
}

//当前刷怪速率
float Wave_System::spawn_rate(void) const
{
        //已过的完整周期数（0 起）
        int period_num = static_cast<int>(elapsed / setting::spawn_rate_period);

        //速率基数与增长比例均取当前设置值（设置一改，下一帧的投放间隔即变）
        const config::difficulty_setting& diff = config::get().difficulty;

        //按周期线性增长
        float rate = diff.spawn_rate_base
                * (1.0f + diff.spawn_rate_growth * static_cast<float>(period_num));

        //夹到上限
        if (rate > setting::spawn_rate_cap)
                rate = setting::spawn_rate_cap;

        return rate;
}

//本局累计投放数
int Wave_System::spawned(void) const
{
        return spawn_num;
}

//本局已进行时间
float Wave_System::elapsed_time(void) const
{
        return elapsed;
}

//复位
void Wave_System::reset(void)
{
        elapsed = 0.0f;
        timer = 0.0f;
        wave_num = 1;
        spawn_num = 0;
        boss_wave_done = 0;
}

//是否为首领档
bool Wave_System::boss_wave(int wave) const
{
        //间隔取设置值（设置界面可调，改动下一档即生效）
        int interval = config::get().progression.boss_wave_interval;
        if (interval < 1)
                interval = 1;

        return (wave % interval) == 0;
}

//生成一只首领
void Wave_System::spawn_boss(Entity_Store& store)
{
        //出场位置：玩家四周随机方向、固定距离处
        float deg = static_cast<float>(rng(0, 359));
        float rad = deg * (std::numbers::pi_v<float> / 180.0f);
        vec2 dir{ cos(rad), sin(rad) };

        vec2 pos = store.hero().pos + dir * setting::boss_spawn_distance;

        //夹进地图（按首领半径内缩，避免半个身子在地图外）
        float limit_x = setting::map_half_width - setting::boss_radius;
        float limit_y = setting::map_half_height - setting::boss_radius;
        pos.x = clamp(pos.x, -limit_x, limit_x);
        pos.y = clamp(pos.y, -limit_y, limit_y);

        //站桩：速度传零，Entity_Store::advance 每帧按速度标量重算方向，故恒不移动
        uint64_t id = store.spawn_enemy(pos, { 0.0f, 0.0f }, enemy_kind::boss);
        if (id == 0)
                return;

        //发布出场事件（载荷血量，供表现层做入场冲击与血条初始化）
        shared_ptr<SilverEngine::Event> evt = node.build_event(event_category_combat,
                event_tag_boss_spawn);
        if (evt == nullptr)
                return;

        evt->config[event_field_hp] = setting::boss_hp;
        evt->config[event_field_max_hp] = setting::boss_hp;
        //出场位置一并下发：表现层据此做出场冲击与震动（表现层不认识实体）
        evt->config[event_field_pos_x] = pos.x;
        evt->config[event_field_pos_y] = pos.y;

        node.send(evt);
}

//投放一只敌人
void Wave_System::spawn_one(Entity_Store& store)
{
        //本帧可视区（以相机焦点为中心）：出生点一律贴着"当前画面"外沿，
        //而不是贴着固定的设计分辨率——地图放大五倍且相机跟随之后，
        //若仍按固定尺寸投放，玩家走到地图别处就会看不到任何新敌人
        const vec2& center = view::focus();
        float half_w = view::visible_half_width();
        float half_h = view::visible_half_height();

        //随机选一条屏幕外边缘（0 上 / 1 下 / 2 左 / 3 右）
        int edge = static_cast<int>(rng(0, 3));

        //边缘上的随机游走坐标（相对相机焦点）
        float along_x = center.x + static_cast<float>(rng(
                -static_cast<int64_t>(half_w), static_cast<int64_t>(half_w)));
        float along_y = center.y + static_cast<float>(rng(
                -static_cast<int64_t>(half_h), static_cast<int64_t>(half_h)));

        //按边缘合成出生点：整体落在可视区外一个余量处，
        //使敌人从画面外"走"进来而不是凭空出现
        vec2 pos{};
        switch (edge)
        {
        case 0:
                pos = { along_x, center.y - half_h - setting::spawn_margin };
                break;
        case 1:
                pos = { along_x, center.y + half_h + setting::spawn_margin };
                break;
        case 2:
                pos = { center.x - half_w - setting::spawn_margin, along_y };
                break;
        default:
                pos = { center.x + half_w + setting::spawn_margin, along_y };
                break;
        }

        //夹进地图：相机贴住地图边缘时，"画面外"已在地图之外，
        //此时敌人改为从地图边界上走入场内（否则会出生在地图外并立刻被回收）
        pos.x = clamp(pos.x, -setting::map_half_width, setting::map_half_width);
        pos.y = clamp(pos.y, -setting::map_half_height, setting::map_half_height);

        //初始朝向随机：Entity_Store::advance 每帧会朝玩家重算方向，
        //此处只为决定"出生瞬间"的朝向与速度大小
        float deg = static_cast<float>(rng(0, 359));
        float rad = deg * (std::numbers::pi_v<float> / 180.0f);
        vec2 init_dir{ cos(rad), sin(rad) };

        //---------- 类型与词缀的掷骰 ----------
        //掷骰决定是否为精英（万分位精度足以表达个位数百分比）
        bool elite = rng(0, 9999) < static_cast<int64_t>(
                config::get().difficulty.elite_chance * 10000.0f);

        //先判精英（精英概率取自设置），非精英再按固定权重在三类杂兵间掷骰
        enemy_kind kind = enemy_kind::normal;
        elite_affix affix = elite_affix::none;
        float speed = static_cast<float>(rng(static_cast<int64_t>(setting::normal_speed_min),
                static_cast<int64_t>(setting::normal_speed_max)));

        if (elite)
        {
                kind = enemy_kind::elite;
                speed = setting::elite_speed;

                //精英按概率带词缀：掷到 1~3 分别对应迅捷 / 护盾 / 狂暴
                float affix_roll = static_cast<float>(rng(0, 9999)) / 10000.0f;
                if (affix_roll < setting::elite_affix_chance)
                        affix = static_cast<elite_affix>(1 + rng(0, 2));
        }
        else
        {
                //权重掷骰：射手区间 → 自爆兵区间 → 其余为小兵
                int roll = static_cast<int>(rng(0, 99));
                if (roll < setting::spawn_ranged_percent)
                {
                        kind = enemy_kind::ranged;
                        speed = setting::ranged_speed;
                }
                else if (roll < setting::spawn_ranged_percent + setting::spawn_bomber_percent)
                {
                        kind = enemy_kind::bomber;
                        speed = setting::bomber_speed;
                }
        }

        //入池
        store.spawn_enemy(pos, init_dir * speed, kind, affix);
        spawn_num++;
}