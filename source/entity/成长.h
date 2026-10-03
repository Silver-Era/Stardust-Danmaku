#ifndef 星屑弹幕_成长_H
#define 星屑弹幕_成长_H

#include "../foundation/前置头文件包含.h"
#include "../foundation/常量表.h"

/*
成长
局内成长的纯数据结构：玩家属性修饰与等级经验

设计要点：
<1>属性采用"基础值 + 修饰累加"两段式：
   基础值来自设置（玩家可调的移动速度、射击间隔、单发伤害），
   修饰来自局内升级卡。二者分离存储，故"设置界面改数值"与"升级卡叠加"互不污染，
   重开一局只清修饰、不清设置（见 Entity_Store::reset 与 Progression_System::reset）
<2>本模块只放数据与取值，不含任何规则：
   升级判定、候选抽取、卡效果落地一律在 system/成长系统，实体层不得出现这些逻辑
<3>所有修饰以"加值"表达（倍率类记为 +0.15 而非 x1.15），取值时统一折成 1 + 加值。
   加法叠加天然线性，避免指数叠乘把数值推到崩坏
*/

namespace Stardust_Barrage
{
        //玩家属性修饰（全部为"加值"，最终倍率 = 基础 1 + 加值）
        struct player_stats
        {
                //伤害倍率加值
                float damage_mul_add = 0.0f;
                //射速倍率加值（射击间隔 = 基础间隔 / (1 + 本值)）
                float fire_rate_mul_add = 0.0f;
                //移动速度倍率加值
                float speed_mul_add = 0.0f;
                //生命上限加值
                int max_hp_add = 0;
                //多重弹追加发数（每次出膛额外发射的弹数）
                int bullet_count_add = 0;
                //穿透追加数（一发弹可额外命中的敌人数）
                int pierce_add = 0;
                //暴击概率（0~1）
                float crit_chance = 0.0f;
                //暴击倍率加值（最终暴击倍率 = 基础 1.5 + 本值）
                float crit_mul_add = 0.0f;
                //拾取半径倍率加值
                float pickup_radius_mul_add = 0.0f;
                //经验获取倍率加值
                float xp_gain_mul_add = 0.0f;

                //伤害倍率
                float damage_mul(void) const;
                //射速倍率
                float fire_rate_mul(void) const;
                //移动速度倍率
                float speed_mul(void) const;
                //暴击倍率
                float crit_mul(void) const;
                //拾取半径倍率
                float pickup_radius_mul(void) const;
                //经验获取倍率
                float xp_gain_mul(void) const;
        };

        //等级与经验
        struct progression
        {
                //当前等级（自 1 起）
                int level = 1;
                //当前经验（不足一级的部分）
                int xp = 0;
                //升到下一级所需经验（<=0 表示尚未初始化，由成长系统补算）
                int xp_need = 0;
                //待选升级次数（>0 时表现层弹出升级浮层）
                int pending_picks = 0;
                //本局累计升级次数
                int level_up_total = 0;
        };
}

#endif
