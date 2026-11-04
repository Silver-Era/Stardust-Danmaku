#ifndef 星屑弹幕_设置数据_H
#define 星屑弹幕_设置数据_H

#include "前置头文件包含.h"
#include "常量表.h"

/*
设置数据
运行时可调设置项的存储、默认值与取值范围

为什么需要本模块：
常量表里的数值是 inline constexpr，编译期即固化，运行时无法修改；
而设置界面要求"改动下一帧即生效"，故必须把"可调项"从常量表搬到本模块的运行时存储。
常量表于是只保留"不随设置变化"的固定值（设计分辨率、地图尺寸、四叉树参数、字体基准字号等）。

分组与项数（共五组 25 项）：
难度：刷怪速率 / 难度增长 / 精英概率 / 敌人上限
战斗：玩家速度 / 玩家生命 / 射击间隔 / 单发伤害 / 瞄准模式
渲染：屏幕震动 / 投射物拖尾 / 命中粒子 / 帧率显示 / 地形细节 / 伤害数字 / 小地图 / 建模精度
窗口：全屏 / 分辨率 / 视野缩放 / 帧率上限
成长：经验获取 / 升级经验系数 / 拾取半径 / 首领间隔

实时生效的实现口径：
本模块只管"存值"，不主动推送；各系统每帧现取 config::get() 的字段，
故改动在下一帧自动生效，无需重启、无需重建任何对象。
窗口类设置（全屏 / 分辨率）需要立刻作用于操作系统窗口，
由调用方在改动后追加调用 view::apply_window() 完成（见 视口.h）。

数值范围与默认值集中在本模块定义，设置界面据同一份界表生成控件，
避免"界面里再抄一遍范围"造成的两处漂移。
*/

namespace Stardust_Barrage::config
{
        //========================================================================
        // 一、设置项分组
        //========================================================================

        //难度组设置
        struct difficulty_setting
        {
                //初始刷怪速率（只/秒）
                float spawn_rate_base = 8.0f;
                //难度提升周期内的速率增长比例
                float spawn_rate_growth = 0.45f;
                //精英出现概率（0~1）
                float elite_chance = 0.12f;
                //同屏敌人上限
                int enemy_cap = 400;
        };

        //战斗组设置
        struct combat_setting
        {
                //玩家移动速度（像素/秒）
                float player_speed = 280.0f;
                //玩家生命上限
                int player_hp = 120;
                //射击间隔（秒，越小射速越高）
                float weapon_cooldown = 0.12f;
                //单发伤害
                int weapon_damage = 12;
                /*
                瞄准模式（决定出膛朝向与开火条件的来源）
                <1>0 = 自动索敌：朝向取射程内最近的敌人，无目标不开火（本作原行为）
                <2>1 = 鼠标校准：朝向取"玩家 → 鼠标世界点"，但仍需射程内有敌人才开火
                <3>2 = 鼠标自由：朝向取鼠标世界点，且不需要索敌即可按冷却开火
                */
                int aim_mode = 0;
        };

        //渲染组设置
        struct render_setting
        {
                //屏幕震动开关
                bool screen_shake = true;
                //投射物拖尾开关
                bool bullet_trail = true;
                //命中粒子开关
                bool hit_particle = true;
                //帧率显示开关
                bool show_fps = false;
                //地形细节开关（草丛与花朵；关掉只留草地与河道，仅影响呈现）
                bool terrain_detail = true;
                //伤害数字开关（命中时在命中点显示上浮伤害数值）
                bool damage_number = true;
                //帧率上限（每帧现取，直接交给 SetTargetFPS）
                int fps_limit = 60;
                //小地图开关（HUD 右下角的地图轮廓与敌我标记）
                bool minimap = true;
                /*
                建模精度档位（0 低 / 1 中 / 2 高）
                档位越高的球面分段、条带段数与核心棱线越多，观感越细，图元开销也越大；
                实际取值表见常量表"十六、扩展玩法"的 *_by_detail 数组
                */
                int model_detail = 2;
        };

        //窗口组设置
        struct window_setting
        {
                //全屏开关
                bool fullscreen = false;
                //分辨率档位下标（0 号为按显示器自动，其余见下方档位表）
                int resolution_index = 0;
                //视野缩放（世界相机缩放倍率，大于 1 看得更远、目标更小）
                float view_zoom = 1.0f;
        };

        //成长组设置
        struct progression_setting
        {
                //经验获取倍率
                float xp_gain_mul = 1.0f;
                //升级所需经验系数（越大升级越慢）
                float xp_need_scale = 1.0f;
                //掉落拾取半径倍率
                float pickup_radius_mul = 1.0f;
                //首领出现的难度档位间隔
                int boss_wave_interval = 5;
        };

        //全部设置项
        struct settings
        {
                //难度组
                difficulty_setting difficulty;
                //战斗组
                combat_setting combat;
                //渲染组
                render_setting render;
                //窗口组
                window_setting window;
                //成长组
                progression_setting progression;
        };

        //========================================================================
        // 二、取值范围（设置界面与合法性夹取共用同一份界表）
        //    每项以"最小值 / 最大值"成对给出，命名与结构体字段一一对应
        //========================================================================

        //难度组
        inline constexpr float spawn_rate_base_min = 1.0f;
        inline constexpr float spawn_rate_base_max = 30.0f;
        inline constexpr float spawn_rate_growth_min = 0.0f;
        inline constexpr float spawn_rate_growth_max = 1.5f;
        inline constexpr float elite_chance_min = 0.0f;
        inline constexpr float elite_chance_max = 0.5f;
        inline constexpr int enemy_cap_min = 80;
        inline constexpr int enemy_cap_max = 900;

        //战斗组
        inline constexpr float player_speed_min = 120.0f;
        inline constexpr float player_speed_max = 520.0f;
        inline constexpr int player_hp_min = 40;
        inline constexpr int player_hp_max = 400;
        inline constexpr float weapon_cooldown_min = 0.03f;
        inline constexpr float weapon_cooldown_max = 0.40f;
        inline constexpr int weapon_damage_min = 2;
        inline constexpr int weapon_damage_max = 80;
        //瞄准模式（0 自动索敌 / 1 鼠标校准 / 2 鼠标自由）
        inline constexpr int aim_mode_min = 0;
        inline constexpr int aim_mode_max = 2;

        //窗口组
        inline constexpr float view_zoom_min = 0.60f;
        inline constexpr float view_zoom_max = 1.60f;
        //帧率上限（30 的倍数更贴合显示器刷新率，但只做范围约束、不强制对齐）
        inline constexpr int fps_limit_min = 30;
        inline constexpr int fps_limit_max = 240;
        //建模精度档位（0 低 / 1 中 / 2 高；上界由常量表 model_detail_levels 给出）
        inline constexpr int model_detail_min = 0;
        inline constexpr int model_detail_max = setting::model_detail_levels - 1;

        //成长组
        inline constexpr float xp_gain_mul_min = 0.5f;
        inline constexpr float xp_gain_mul_max = 3.0f;
        inline constexpr float xp_need_scale_min = 0.5f;
        inline constexpr float xp_need_scale_max = 2.5f;
        inline constexpr float pickup_radius_mul_min = 0.6f;
        inline constexpr float pickup_radius_mul_max = 2.5f;
        inline constexpr int boss_wave_interval_min = 2;
        inline constexpr int boss_wave_interval_max = 12;

        //分辨率档位表（宽高为 0 表示"按显示器四分之三自动"）
        struct resolution_entry
        {
                //目标宽（像素，0 表示自动）
                int width;
                //目标高（像素，0 表示自动）
                int height;
        };

        //全部分辨率档位（下标与 window_setting::resolution_index 对应）
        inline constexpr resolution_entry resolution_table[] = {
                { 0, 0 },
                { 1280, 720 },
                { 1600, 900 },
                { 1920, 1080 },
                { 2560, 1440 }
        };
        //分辨率档位数量
        inline constexpr int resolution_count = 5;

        //========================================================================
        // 三、对外接口
        //========================================================================

        //取当前设置（只读）
        const settings& get(void);

        //整体替换设置（写入后逐项夹取到合法范围；不负责应用窗口）
        void replace(const settings& value);

        //取一份默认设置（与各结构体的字段默认值一致）
        settings make_default(void);
}

#endif
