#include "界面.h"

/*
界面实现
*/

using namespace Gluttonous_Snake;

namespace
{
        //背景
        constexpr Color color_back{ 12, 14, 24, 255 };
        //标题
        constexpr Color color_title{ 120, 225, 255, 255 };
        //主文字
        constexpr Color color_text{ 226, 232, 245, 255 };
        //次文字
        constexpr Color color_text_dim{ 140, 152, 178, 255 };
        //结算遮罩
        constexpr Color color_mask{ 0, 0, 0, 170 };
}

//构造
Screen::Screen(void) = default;

//当前阶段
game_state Screen::state(void) const
{
        return phase;
}

//切到游玩
void Screen::to_playing(void)
{
        phase = game_state::playing;
}

//切到结算
void Screen::to_over(void)
{
        phase = game_state::over;
}

//切回主菜单
void Screen::to_menu(void)
{
        phase = game_state::menu;
}

//绘制主菜单
void Screen::draw_menu(void) const
{
        ClearBackground(color_back);

        //标题（水平居中）
        constexpr const char* title = "STARDUST BARRAGE";
        constexpr int title_size = 62;
        int title_width = MeasureText(title, title_size);
        DrawText(title, (setting::view_width - title_width) / 2, 170, title_size, color_title);

        //副标题
        constexpr const char* subtitle = "survive the swarm";
        constexpr int subtitle_size = 24;
        int subtitle_width = MeasureText(subtitle, subtitle_size);
        DrawText(subtitle, (setting::view_width - subtitle_width) / 2, 248, subtitle_size,
                color_text_dim);

        //操作说明
        const char* lines[] = {
                "WASD / ARROW KEYS   move",
                "gun fires automatically at the nearest foe",
                "ENTER / SPACE       start",
                "ESC                 quit"
        };

        constexpr int line_size = 22;
        int y = 380;

        for (const char* line : lines)
        {
                int width = MeasureText(line, line_size);
                DrawText(line, (setting::view_width - width) / 2, y, line_size, color_text);
                y += line_size + 12;
        }
}

//绘制结算画面
void Screen::draw_over(int score, int wave, int kills) const
{
        //半透明遮罩压暗冻结的游玩画面
        DrawRectangle(0, 0, setting::view_width, setting::view_height, color_mask);

        //标题
        constexpr const char* title = "GAME OVER";
        constexpr int title_size = 56;
        int title_width = MeasureText(title, title_size);
        DrawText(title, (setting::view_width - title_width) / 2, 200, title_size, color_title);

        //战绩三行（居中）
        const string rows[] = {
                format("SCORE   {}", score),
                format("WAVE    {}", wave),
                format("KILLS   {}", kills)
        };

        constexpr int row_size = 30;
        int y = 300;

        for (const string& row : rows)
        {
                int width = MeasureText(row.c_str(), row_size);
                DrawText(row.c_str(), (setting::view_width - width) / 2, y, row_size, color_text);
                y += row_size + 14;
        }

        //重开与返回说明
        constexpr const char* hint = "ENTER / SPACE / R    restart        ESC    menu";
        constexpr int hint_size = 20;
        int hint_width = MeasureText(hint, hint_size);
        DrawText(hint, (setting::view_width - hint_width) / 2, y + 40, hint_size, color_text_dim);
}