#ifndef 星屑弹幕_武器_H
#define 星屑弹幕_武器_H

#include "前置头文件包含.h"
#include "公共类型.h"
#include "实体.h"
#include "常量表.h"

/*
武器
玩家的自动瞄准武器：索敌 → 冷却判定 → 出膛

设计要点：
<1>不持有事件节点：武器不产生"结果事件"，命中与否一律由战斗系统结算，
   本模块只负责"把弹丸放出去"
<2>索敌走 Entity_Store::nearest_enemy：同屏敌人上限 240，
   为索敌再维护一份空间索引的收益低于其复杂度
<3>本模块只调用对象池生成弹丸，不写入世界索引——索引由主循环在
   全部生成动作结束后统一重建（帧序约定见主调函数）
<4>冷却不在此处按时间递减，而是由 Entity_Store::advance 统一衰减玩家计时器，
   本模块只读取与重置，避免两处各自计时导致语义分裂
*/

namespace Gluttonous_Snake
{
        //武器
        class Weapon_System
        {
        public:
                //构造
                Weapon_System(void);

                //推进一帧：索敌、冷却判定、出膛
                void update(Entity_Store& store);

                //本局累计出膛数（自检与统计用）
                int shot_fired(void) const;

                //复位
                void reset(void);

        private:
                //累计出膛数
                int shot_num = 0;
        };
}

#endif