#ifndef 星屑弹幕_界面文案_H
#define 星屑弹幕_界面文案_H

/*
界面文案
全部界面文本的唯一定义处

两个用途：
<1>绘制方（界面 / 渲染器 / 事件总线）按名取用，同一句话不在多处硬编码
<2>字体模块按 all_texts 收集全部用字——自定义字体只栅格化传入的码点，
   漏字会直接显示为空白，故码点集合必须与文案同源，不能靠手抄

格式串统一采用 printf 风格（由 raylib 的 TextFormat 填充），
以便与引擎/raylib 既有文本接口保持一致
*/

namespace Stardust_Barrage::text
{
        //========================================================================
        // 一、主菜单
        //========================================================================

        //游戏名
        inline constexpr const char* game_title = "星屑弹幕";
        //副标题
        inline constexpr const char* game_subtitle = "在星潮中活下去";
        //操作说明：移动
        inline constexpr const char* menu_line_move = "WASD / 方向键      移动";
        //操作说明：开火
        inline constexpr const char* menu_line_fire = "武器自动瞄准最近的敌人开火";
        //操作说明：开始
        inline constexpr const char* menu_line_start = "回车 / 空格      开始";
        //操作说明：设置
        inline constexpr const char* menu_line_quit = "ESC      设置";
        //操作说明：暂停
        inline constexpr const char* menu_line_pause = "P        暂停 / 继续";
        //主菜单生涯记录行（得分与波次）
        inline constexpr const char* menu_best = "历史最高分 %d      最高波次 %d";

        //========================================================================
        // 二、抬头显示（HUD）
        //========================================================================

        //得分
        inline constexpr const char* hud_score = "得分 %d";
        //波次
        inline constexpr const char* hud_wave = "波次 %d";
        //击杀数
        inline constexpr const char* hud_kills = "击杀 %d";
        //生命值
        inline constexpr const char* hud_hp = "生命 %d / %d";
        //等级
        inline constexpr const char* hud_level = "等级 %d";
        //经验（升级进度）
        inline constexpr const char* hud_xp = "经验 %d / %d";
        //首领（血条标签）
        inline constexpr const char* hud_boss = "首领";
        //首领阶段（血条右侧）
        inline constexpr const char* hud_boss_phase = "第 %d 阶段";
        //连击数（连击达到 2 层以上才显示）
        inline constexpr const char* hud_combo = "连击 %d";

        //========================================================================
        // 三、结算画面
        //========================================================================

        //标题
        inline constexpr const char* over_title = "游戏结束";
        //得分行
        inline constexpr const char* over_score = "得分   %d";
        //波次行
        inline constexpr const char* over_wave = "波次   %d";
        //击杀行
        inline constexpr const char* over_kills = "击杀   %d";
        //等级行
        inline constexpr const char* over_level = "等级   %d";
        //首领击杀行
        inline constexpr const char* over_boss = "首领   %d";
        //存活时长行（参数为已格式化的 mm:ss）
        inline constexpr const char* over_time = "时长   %s";
        //每秒伤害行
        inline constexpr const char* over_dps = "每秒伤害   %.1f";
        //最高连击行
        inline constexpr const char* over_max_combo = "最高连击   %d";
        //历史最高分行
        inline constexpr const char* over_best = "历史最高分   %d";
        //刷新纪录标记
        inline constexpr const char* over_record = "新纪录！";
        //重开与返回说明
        inline constexpr const char* over_hint = "回车 / 空格 / R   重新开始      ESC   返回菜单";

        //========================================================================
        // 四、滚动提示
        //========================================================================

        //精英被击杀
        inline constexpr const char* notice_elite_down = "精英击破";
        //新波次来袭
        inline constexpr const char* notice_wave = "第 %d 波来袭";
        //玩家受击
        inline constexpr const char* notice_hurt = "受击！剩余生命 %d";
        //首领降临
        inline constexpr const char* notice_boss_spawn = "首领降临！";
        //首领阶段切换
        inline constexpr const char* notice_boss_phase = "首领进入第 %d 阶段";
        //首领被击破
        inline constexpr const char* notice_boss_down = "首领击破！";
        //等级提升
        inline constexpr const char* notice_level_up = "等级提升 %d";

        //========================================================================
        // 五、设置界面
        //========================================================================

        //面板标题
        inline constexpr const char* settings_title = "设置";
        //分组标题
        inline constexpr const char* settings_group_difficulty = "难度";
        inline constexpr const char* settings_group_combat = "战斗";
        inline constexpr const char* settings_group_render = "渲染";
        inline constexpr const char* settings_group_window = "窗口";
        inline constexpr const char* settings_group_growth = "成长";

        //难度组
        inline constexpr const char* settings_spawn_rate = "刷怪速率";
        inline constexpr const char* settings_spawn_growth = "难度增长";
        inline constexpr const char* settings_elite_chance = "精英概率";
        inline constexpr const char* settings_enemy_cap = "敌人上限";

        //战斗组
        inline constexpr const char* settings_player_speed = "玩家速度";
        inline constexpr const char* settings_player_hp = "玩家生命";
        inline constexpr const char* settings_fire_interval = "射击间隔";
        inline constexpr const char* settings_weapon_damage = "单发伤害";
        //瞄准模式（下拉框，名称以分号连接，供 raygui 组合框使用）
        inline constexpr const char* settings_aim_mode = "瞄准模式";
        inline constexpr const char* aim_mode_join = "自动索敌;鼠标校准;鼠标自由";

        //渲染组
        inline constexpr const char* settings_screen_shake = "屏幕震动";
        inline constexpr const char* settings_bullet_trail = "投射物拖尾";
        inline constexpr const char* settings_hit_particle = "命中粒子";
        inline constexpr const char* settings_show_fps = "帧率显示";
        inline constexpr const char* settings_terrain_detail = "地形细节";
        inline constexpr const char* settings_damage_number = "伤害数字";
        inline constexpr const char* settings_minimap = "小地图";
        //建模精度（下拉框）
        inline constexpr const char* settings_model_detail = "模型细节";
        inline constexpr const char* model_detail_join = "低;中;高";

        //窗口组
        inline constexpr const char* settings_fullscreen = "全屏";
        inline constexpr const char* settings_resolution = "分辨率";
        inline constexpr const char* settings_view_zoom = "视野缩放";
        inline constexpr const char* settings_fps_limit = "帧率上限";

        //成长组
        inline constexpr const char* settings_xp_gain_mul = "经验获取";
        inline constexpr const char* settings_xp_need_scale = "升级经验系数";
        inline constexpr const char* settings_pickup_radius_mul = "拾取半径";
        inline constexpr const char* settings_boss_interval = "首领间隔";

        //开关取值
        inline constexpr const char* settings_switch_on = "开";
        inline constexpr const char* settings_switch_off = "关";

        //动作按钮
        inline constexpr const char* settings_btn_default = "恢复默认";
        inline constexpr const char* settings_btn_resume = "返回游戏";
        inline constexpr const char* settings_btn_menu = "返回主菜单";
        inline constexpr const char* settings_btn_quit = "退出游戏";

        //底部提示
        inline constexpr const char* settings_hint = "ESC 返回游戏        改动即时生效并自动保存";

        //全部分辨率档位名称（以分号连接，供 raygui 组合框使用；
        //各档位名称在此一处定义，界面不再另存一份）
        inline constexpr const char* resolution_join =
                "自动（屏幕四分之三）;1280x720;1600x900;1920x1080;2560x1440";

        //========================================================================
        // 六、升级界面（三选一）
        //========================================================================

        //标题
        inline constexpr const char* upgrade_title = "升级！";
        //副标题
        inline constexpr const char* upgrade_subtitle = "选择一项强化";
        //底部提示
        inline constexpr const char* upgrade_hint = "用鼠标点击一张卡片";

        //卡池：名称与描述（与 成长系统.cpp 的静态卡池一一对应）
        inline constexpr const char* card_damage_name = "伤害强化";
        inline constexpr const char* card_damage_desc = "子弹伤害 +15%";
        inline constexpr const char* card_fire_rate_name = "射速强化";
        inline constexpr const char* card_fire_rate_desc = "射击速度 +15%";
        inline constexpr const char* card_move_speed_name = "疾行";
        inline constexpr const char* card_move_speed_desc = "移动速度 +10%";
        inline constexpr const char* card_max_hp_name = "生命强化";
        inline constexpr const char* card_max_hp_desc = "生命上限 +25，并回复等量生命";
        inline constexpr const char* card_multishot_name = "多重弹";
        inline constexpr const char* card_multishot_desc = "每次射击额外 +1 发";
        inline constexpr const char* card_pierce_name = "穿透";
        inline constexpr const char* card_pierce_desc = "子弹可多穿透 1 个敌人";
        inline constexpr const char* card_crit_chance_name = "暴击率";
        inline constexpr const char* card_crit_chance_desc = "暴击概率 +8%";
        inline constexpr const char* card_crit_mul_name = "暴击伤害";
        inline constexpr const char* card_crit_mul_desc = "暴击伤害 +20%";
        inline constexpr const char* card_pickup_name = "拾取范围";
        inline constexpr const char* card_pickup_desc = "经验拾取范围 +30%";
        inline constexpr const char* card_xp_gain_name = "经验获取";
        inline constexpr const char* card_xp_gain_desc = "经验获取 +20%";

        //========================================================================
        // 七、暂停界面
        //========================================================================

        //标题
        inline constexpr const char* pause_title = "已暂停";
        //副标题
        inline constexpr const char* pause_subtitle = "按 P 继续游戏";
        //底部提示
        inline constexpr const char* pause_hint = "ESC 返回主菜单";

        //========================================================================
        // 八、全部文案索引（字体模块据此收集码点，新增文案必须登记于此）
        //========================================================================

        //全部界面文案
        inline constexpr const char* all_texts[] = {
                game_title,
                game_subtitle,
                menu_line_move,
                menu_line_fire,
                menu_line_start,
                menu_line_quit,
                menu_line_pause,
                menu_best,
                hud_score,
                hud_wave,
                hud_kills,
                hud_hp,
                hud_level,
                hud_xp,
                hud_boss,
                hud_boss_phase,
                hud_combo,
                over_title,
                over_score,
                over_wave,
                over_kills,
                over_level,
                over_boss,
                over_time,
                over_dps,
                over_max_combo,
                over_best,
                over_record,
                over_hint,
                notice_elite_down,
                notice_wave,
                notice_hurt,
                notice_boss_spawn,
                notice_boss_phase,
                notice_boss_down,
                notice_level_up,
                settings_title,
                settings_group_difficulty,
                settings_group_combat,
                settings_group_render,
                settings_group_window,
                settings_group_growth,
                settings_spawn_rate,
                settings_spawn_growth,
                settings_elite_chance,
                settings_enemy_cap,
                settings_player_speed,
                settings_player_hp,
                settings_fire_interval,
                settings_weapon_damage,
                settings_aim_mode,
                aim_mode_join,
                settings_screen_shake,
                settings_bullet_trail,
                settings_hit_particle,
                settings_show_fps,
                settings_terrain_detail,
                settings_damage_number,
                settings_minimap,
                settings_model_detail,
                model_detail_join,
                settings_fullscreen,
                settings_resolution,
                settings_view_zoom,
                settings_fps_limit,
                settings_xp_gain_mul,
                settings_xp_need_scale,
                settings_pickup_radius_mul,
                settings_boss_interval,
                settings_switch_on,
                settings_switch_off,
                settings_btn_default,
                settings_btn_resume,
                settings_btn_menu,
                settings_btn_quit,
                settings_hint,
                resolution_join,
                upgrade_title,
                upgrade_subtitle,
                upgrade_hint,
                card_damage_name,
                card_damage_desc,
                card_fire_rate_name,
                card_fire_rate_desc,
                card_move_speed_name,
                card_move_speed_desc,
                card_max_hp_name,
                card_max_hp_desc,
                card_multishot_name,
                card_multishot_desc,
                card_pierce_name,
                card_pierce_desc,
                card_crit_chance_name,
                card_crit_chance_desc,
                card_crit_mul_name,
                card_crit_mul_desc,
                card_pickup_name,
                card_pickup_desc,
                card_xp_gain_name,
                card_xp_gain_desc,
                pause_title,
                pause_subtitle,
                pause_hint
        };
}

#endif
