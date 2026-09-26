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

namespace Gluttonous_Snake::text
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
        //操作说明：退出
        inline constexpr const char* menu_line_quit = "ESC      退出";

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
        // 五、全部文案索引（字体模块据此收集码点，新增文案必须登记于此）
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
                notice_hurt
        };
}

#endif