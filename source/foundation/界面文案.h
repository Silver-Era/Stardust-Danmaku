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

        //渲染组
        inline constexpr const char* settings_screen_shake = "屏幕震动";
        inline constexpr const char* settings_bullet_trail = "投射物拖尾";
        inline constexpr const char* settings_hit_particle = "命中粒子";
        inline constexpr const char* settings_show_fps = "帧率显示";
        inline constexpr const char* settings_terrain_detail = "地形细节";

        //窗口组
        inline constexpr const char* settings_fullscreen = "全屏";
        inline constexpr const char* settings_resolution = "分辨率";
        inline constexpr const char* settings_view_zoom = "视野缩放";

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
        // 六、全部文案索引（字体模块据此收集码点，新增文案必须登记于此）
        //========================================================================

        //全部界面文案
        inline constexpr const char* all_texts[] = {
                game_title,
                game_subtitle,
                menu_line_move,
                menu_line_fire,
                menu_line_start,
                menu_line_quit,
                hud_score,
                hud_wave,
                hud_kills,
                hud_hp,
                over_title,
                over_score,
                over_wave,
                over_kills,
                over_hint,
                notice_elite_down,
                notice_wave,
                notice_hurt,
                settings_title,
                settings_group_difficulty,
                settings_group_combat,
                settings_group_render,
                settings_group_window,
                settings_spawn_rate,
                settings_spawn_growth,
                settings_elite_chance,
                settings_enemy_cap,
                settings_player_speed,
                settings_player_hp,
                settings_fire_interval,
                settings_weapon_damage,
                settings_screen_shake,
                settings_bullet_trail,
                settings_hit_particle,
                settings_show_fps,
                settings_terrain_detail,
                settings_fullscreen,
                settings_resolution,
                settings_view_zoom,
                settings_switch_on,
                settings_switch_off,
                settings_btn_default,
                settings_btn_resume,
                settings_btn_menu,
                settings_btn_quit,
                settings_hint,
                resolution_join
        };
}

#endif
