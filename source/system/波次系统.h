#ifndef 星屑弹幕_波次系统_H
#define 星屑弹幕_波次系统_H

#include "前置头文件包含.h"
#include "公共类型.h"
#include "实体.h"
#include "事件总线.h"

/*
波次系统
随时间推进难度档位，并在屏幕外持续投放敌人

难度模型（闭式公式，不做波次表查表）：
当前刷怪速率 = min(速率上限, 基础速率 x (1 + 每周期增长 x 已过完整周期数))
当前波次     = 1 + floor(已过时间 / 难度提升周期)

"波次"在本作不是"整波一次性投放"，而是"难度档位"：
进入新档位时发一条 Wave 事件，投放则由速率持续进行。
割草题材下持续投放比整波齐射更能维持压迫感，
也避免整波敌人同向移动造成的图形重叠与帧内尖峰
*/

namespace Stardust_Barrage
{
        //波次系统
        class Wave_System
        {
        public:
                //接入事件总线（仅需发送通道与密钥）
                explicit Wave_System(SilverEngine::Event_Broker& broker);

                //禁止拷贝（含不可拷贝的事件节点）
                Wave_System(const Wave_System&) = delete;
                Wave_System& operator=(const Wave_System&) = delete;

                //推进一帧：累计时间、推进难度、按速率投放
                void update(float dt, Entity_Store& store);

                //当前波次
                int wave(void) const;
                //当前刷怪速率（只/秒）
                float spawn_rate(void) const;
                //本局累计投放数（自检与统计用）
                int spawned(void) const;
                //本局已进行时间（秒；结算的"存活时长"与"每秒伤害"据此计算）
                float elapsed_time(void) const;

                //复位
                void reset(void);

        private:
                //投放一只敌人（位置取"当前可视区"外随机边缘，并夹进地图范围）
                void spawn_one(Entity_Store& store);
                //生成一只首领（位置取玩家四周固定距离处，并夹进地图范围）
                void spawn_boss(Entity_Store& store);
                //是否为首领档（每 boss_wave_interval 档出现一只）
                bool boss_wave(int wave) const;

                //事件节点
                Event_Node node;
                //随机数生成器（引擎层 PCG32，按整数类型取随机数）
                SilverEngine::Random_Generator<int64_t> rng;
                //本局已进行时间（秒）
                float elapsed = 0.0f;
                //距下一次投放的剩余时间（秒）
                float timer = 0.0f;
                //当前波次
                int wave_num = 1;
                //本局累计投放数
                int spawn_num = 0;
                //已生成过首领的档位（避免同档重复生成；0 表示尚未生成过）
                int boss_wave_done = 0;
        };
}

#endif