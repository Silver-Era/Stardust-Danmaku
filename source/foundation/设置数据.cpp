#include "设置数据.h"

/*
设置数据实现

存储只有一份进程内的静态实例：设置是全局唯一的运行期状态，
不做多实例、不做线程安全（本作主循环单线程）。
写入一律经过 replace()，在其中逐项夹取到合法范围，
使"界面传了越界值""配置文件被手改成越界值"两种情况都不会污染后续计算。
*/

using namespace Stardust_Barrage;

namespace
{
        //当前设置（进程内唯一实例）
        config::settings current{};

        //浮点夹取
        float clamp_float(float value, float low, float high)
        {
                return std::clamp(value, low, high);
        }

        //整数夹取
        int clamp_int(int value, int low, int high)
        {
                return std::clamp(value, low, high);
        }
}

//取当前设置
const config::settings& config::get(void)
{
        return current;
}

//取默认设置
config::settings config::make_default(void)
{
        return settings{};
}

//整体替换设置
void config::replace(const settings& value)
{
        current = value;

        //---------- 难度组 ----------
        current.difficulty.spawn_rate_base =
                clamp_float(current.difficulty.spawn_rate_base, spawn_rate_base_min, spawn_rate_base_max);
        current.difficulty.spawn_rate_growth =
                clamp_float(current.difficulty.spawn_rate_growth, spawn_rate_growth_min, spawn_rate_growth_max);
        current.difficulty.elite_chance =
                clamp_float(current.difficulty.elite_chance, elite_chance_min, elite_chance_max);
        current.difficulty.enemy_cap =
                clamp_int(current.difficulty.enemy_cap, enemy_cap_min, enemy_cap_max);

        //---------- 战斗组 ----------
        current.combat.player_speed =
                clamp_float(current.combat.player_speed, player_speed_min, player_speed_max);
        current.combat.player_hp =
                clamp_int(current.combat.player_hp, player_hp_min, player_hp_max);
        current.combat.weapon_cooldown =
                clamp_float(current.combat.weapon_cooldown, weapon_cooldown_min, weapon_cooldown_max);
        current.combat.weapon_damage =
                clamp_int(current.combat.weapon_damage, weapon_damage_min, weapon_damage_max);
        current.combat.aim_mode =
                clamp_int(current.combat.aim_mode, aim_mode_min, aim_mode_max);

        //---------- 窗口组 ----------
        current.window.view_zoom =
                clamp_float(current.window.view_zoom, view_zoom_min, view_zoom_max);
        current.window.resolution_index =
                clamp_int(current.window.resolution_index, 0, resolution_count - 1);

        //---------- 渲染组（帧率上限 / 建模精度）----------
        current.render.fps_limit =
                clamp_int(current.render.fps_limit, fps_limit_min, fps_limit_max);
        current.render.model_detail =
                clamp_int(current.render.model_detail, model_detail_min, model_detail_max);

        //---------- 成长组 ----------
        current.progression.xp_gain_mul =
                clamp_float(current.progression.xp_gain_mul, xp_gain_mul_min, xp_gain_mul_max);
        current.progression.xp_need_scale =
                clamp_float(current.progression.xp_need_scale, xp_need_scale_min, xp_need_scale_max);
        current.progression.pickup_radius_mul =
                clamp_float(current.progression.pickup_radius_mul, pickup_radius_mul_min,
                        pickup_radius_mul_max);
        current.progression.boss_wave_interval =
                clamp_int(current.progression.boss_wave_interval, boss_wave_interval_min,
                        boss_wave_interval_max);
}