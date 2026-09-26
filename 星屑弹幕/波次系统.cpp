#include "波次系统.h"
#include "常量表.h"

/*
波次系统实现
*/

using namespace Gluttonous_Snake;

//接入事件总线
Wave_System::Wave_System(engine::Event_Broker& broker)
        : node(broker, "Wave_System", vector<engine::event>{}, nullptr)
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

                shared_ptr<engine::event> evt = node.build_event(event_category_combat,
                        event_tag_wave);
                if (evt != nullptr)
                {
                        evt->config["wave"] = wave_num;
                        evt->config["rate"] = spawn_rate();
                        node.send(evt);
                }
        }

        //同屏敌人已达上限则暂停投放（保护性能，不改变难度进度）
        if (store.enemy_alive() >= setting::enemy_cap)
                return;

        //投放计时推进
        timer -= dt;

        //未到投放时刻
        if (timer > 0.0f)
                return;

        //投放一只并把计时重置为一个投放间隔
        spawn_one(store);
        timer = 1.0f / spawn_rate();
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

        //按周期线性增长
        float rate = setting::spawn_rate_base
                * (1.0f + setting::spawn_rate_growth * static_cast<float>(period_num));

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

//复位
void Wave_System::reset(void)
{
        elapsed = 0.0f;
        timer = 0.0f;
        wave_num = 1;
        spawn_num = 0;
}

//投放一只敌人
void Wave_System::spawn_one(Entity_Store& store)
{
        //随机选一条屏幕外边缘（0 上 / 1 下 / 2 左 / 3 右）
        int edge = static_cast<int>(rng(0, 3));

        //边缘上的随机游走坐标
        float along_x = static_cast<float>(rng(0, setting::view_width));
        float along_y = static_cast<float>(rng(0, setting::view_height));

        //按边缘合成出生点：整体落在视口外一个余量处，
        //使敌人从画面外"走"进来而不是凭空出现
        vec2 pos{};
        switch (edge)
        {
        case 0:
                pos = { along_x, -setting::spawn_margin };
                break;
        case 1:
                pos = { along_x, static_cast<float>(setting::view_height) + setting::spawn_margin };
                break;
        case 2:
                pos = { -setting::spawn_margin, along_y };
                break;
        default:
                pos = { static_cast<float>(setting::view_width) + setting::spawn_margin, along_y };
                break;
        }

        //掷骰决定是否为精英（万分位精度足以表达个位数百分比）
        bool elite = rng(0, 9999) < static_cast<int64_t>(setting::elite_chance * 10000.0f);

        //初始朝向随机：Entity_Store::advance 每帧会朝玩家重算方向，
        //此处只为决定"出生瞬间"的朝向与速度大小
        float deg = static_cast<float>(rng(0, 359));
        float rad = deg * (std::numbers::pi_v<float> / 180.0f);
        vec2 init_dir{ cos(rad), sin(rad) };

        //速度：精英固定，小兵在区间内随机
        float speed = elite ? setting::elite_speed
                : static_cast<float>(rng(static_cast<int64_t>(setting::normal_speed_min),
                        static_cast<int64_t>(setting::normal_speed_max)));

        //入池
        store.spawn_enemy(pos, init_dir * speed,
                elite ? enemy_kind::elite : enemy_kind::normal);
        spawn_num++;
}