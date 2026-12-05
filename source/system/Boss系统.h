#ifndef 星屑弹幕_Boss系统_H
#define 星屑弹幕_Boss系统_H

#include "前置头文件包含.h"
#include "公共类型.h"
#include "实体.h"
#include "事件总线.h"

/*
Boss 系统
首领的"在场期间每帧规则"：阶段推进与三套弹幕模式

调度分工（关键）：
<1>出场由 波次系统 负责——它掌握难度档位与投放节奏，并在出场时发 Combat/BossSpawn
<2>本模块只管在场期间的规则：按血量比例推进阶段、按阶段释放弹幕、发 Combat/BossPhase
两者分开，是为了让"难度调度"与"首领行为"各自只有一处实现

阶段模型（按血量均分，粗粒度三档）：
phase = floor((1 - hp/max_hp) x 阶段数)，再夹到 [0, 阶段数-1]
阶段一：环形 / 扇形交替
阶段二：对生螺旋 + 追踪单发
阶段三：双重螺旋 + 扇形爆发

首领为"站桩弹幕塔"：不移动（速度为零），以弹幕密度与高接触伤害施压；
血量上限存于 enemy::max_hp，阶段与螺旋累积角存于 enemy::phase / spiral_angle，
本模块不新增任何实体字段，只写这些既有字段
*/

namespace Stardust_Barrage
{
        //Boss 系统
        class Boss_System
        {
        public:
                //接入事件总线（发布阶段切换事件）
                explicit Boss_System(SilverEngine::Event_Broker& broker);

                //禁止拷贝（含不可拷贝的事件节点）
                Boss_System(const Boss_System&) = delete;
                Boss_System& operator=(const Boss_System&) = delete;

                //推进一帧：阶段推进 + 弹幕节拍（无首领在场时空转）
                void update(float dt, Entity_Store& store);

                //复位（首领自身的数值数据随 Entity_Store::reset 一并清空，此处只清内部计数）
                void reset(void);

        private:
                //取当前在场的首领（无则返回 nullptr）
                enemy* current_boss(Entity_Store& store) const;
                //按阶段释放一轮弹幕
                void fire_pattern(enemy& boss, Entity_Store& store, int phase);
                //阶段对应的弹幕节拍（秒）
                float interval_of(int phase) const;
                //按角度发射一发敌弹
                void fire_at_angle(const enemy& boss, Entity_Store& store, float angle_deg);
                //发布阶段切换事件（pos 为阶段切换时首领所在位置，供表现层做扩散环）
                void publish_boss_phase(int phase, float hp_ratio, const vec2& pos);

                //事件节点
                Event_Node node;
                //随机数生成器（引擎层 PCG32；供环形弹幕起始角与形态交替使用）
                SilverEngine::Random_Generator<int64_t> rng;
                //阶段一"环形 / 扇形"交替的轮次计数（偶数轮环形，奇数轮扇形）
                int pattern_turn = 0;
        };
}

#endif
