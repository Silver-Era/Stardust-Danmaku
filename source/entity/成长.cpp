#include "成长.h"

/*
成长实现
取值一律为"基础 1 + 加值"，故重开一局把修饰清零即回到设置给出的基础强度
*/

using namespace Stardust_Barrage;

//伤害倍率
float player_stats::damage_mul(void) const
{
        return 1.0f + damage_mul_add;
}

//射速倍率
float player_stats::fire_rate_mul(void) const
{
        return 1.0f + fire_rate_mul_add;
}

//移动速度倍率
float player_stats::speed_mul(void) const
{
        return 1.0f + speed_mul_add;
}

//暴击倍率
float player_stats::crit_mul(void) const
{
        return 1.5f + crit_mul_add;
}

//拾取半径倍率
float player_stats::pickup_radius_mul(void) const
{
        return 1.0f + pickup_radius_mul_add;
}

//经验获取倍率
float player_stats::xp_gain_mul(void) const
{
        return 1.0f + xp_gain_mul_add;
}
