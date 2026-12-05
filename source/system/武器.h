#ifndef 星屑弹幕_武器_H
#define 星屑弹幕_武器_H

#include "前置头文件包含.h"
#include "公共类型.h"
#include "实体.h"
#include "常量表.h"
#include "事件总线.h"

/*
武器
玩家的自动瞄准武器：索敌 → 冷却判定 → 出膛

设计要点：
<1>出膛后发布 Fire 事件（载荷含枪口位置与出膛朝向），表现层据此在枪口生成迸发；
   命中与否仍一律由战斗系统结算，本模块不下任何战斗结论
<2>与 Combat_System 同为"纯发送方"：needed_events 为空、handler 为空，
   只取发送通道与密钥
<3>索敌走 Entity_Store::nearest_enemy：同屏敌人上限 240，
   为索敌再维护一份空间索引的收益低于其复杂度
<4>本模块只调用对象池生成弹丸，不写入世界索引——索引由主循环在
   全部生成动作结束后统一重建（帧序约定见主调函数）
<5>冷却不在此处按时间递减，而是由 Entity_Store::advance 统一衰减玩家计时器，
   本模块只读取与重置，避免两处各自计时导致语义分裂
*/

namespace Stardust_Barrage
{
        //武器
        class Weapon_System
        {
        public:
                //接入事件总线（只发不收）
                explicit Weapon_System(SilverEngine::Event_Broker& broker);

                //禁止拷贝（含不可拷贝的事件节点）
                Weapon_System(const Weapon_System&) = delete;
                Weapon_System& operator=(const Weapon_System&) = delete;

                //推进一帧：索敌、冷却判定、出膛
                void update(Entity_Store& store);

                //本局累计出膛数（自检与统计用）
                int shot_fired(void) const;

                //复位
                void reset(void);

        private:
                //发布出膛事件（pos 为枪口位置，aim 为出膛朝向）
                void publish_fire(const vec2& pos, const vec2& aim);

                //累计出膛数
                int shot_num = 0;

                //随机数生成器（引擎层 PCG32；供暴击判定使用）
                SilverEngine::Random_Generator<int64_t> rng;

                //事件节点（必须最后声明：其构造会登记本模块的发送通道与密钥）
                Event_Node node;
        };
}

#endif
