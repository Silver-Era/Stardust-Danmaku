#include "界面.h"
#include "界面文案.h"
#include "视口.h"
#include "字体.h"

/*
界面实现
坐标一律按 1280x720 设计单位书写，由 view::ui_camera() 统一映射到真实屏幕
*/

using namespace Stardust_Barrage;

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

        //居中基准（设计单位）
        float center_x = view::layout_width() * 0.5f;

        BeginMode2D(view::ui_camera());

        //标题与副标题
        ui_font::draw_center(text::game_title, center_x, 170.0f, 62.0f, color_title);
        ui_font::draw_center(text::game_subtitle, center_x, 248.0f, 24.0f, color_text_dim);

        //操作说明
        const char* lines[] = {
                text::menu_line_move,
                text::menu_line_fire,
                text::menu_line_start,
                text::menu_line_quit
        };

        constexpr float line_size = 22.0f;
        float y = 380.0f;

        for (const char* line : lines)
        {
                ui_font::draw_center(line, center_x, y, line_size, color_text);
                y += line_size + 12.0f;
        }

        EndMode2D();
}

//绘制结算画面
void Screen::draw_over(int score, int wave, int kills, int level, int boss_kills) const
{
        //居中基准（设计单位）
        float center_x = view::layout_width() * 0.5f;

        BeginMode2D(view::ui_camera());

        //半透明遮罩压暗冻结的游玩画面（整屏设计区域）
        DrawRectangle(0, 0, static_cast<int>(view::layout_width()),
                static_cast<int>(view::layout_height()), color_mask);

        //标题
        ui_font::draw_center(text::over_title, center_x, 168.0f, 56.0f, color_title);

        //战绩五行（居中）：得分 / 波次 / 击杀 / 等级 / 首领击杀
        const char* rows[] = {
                TextFormat(text::over_score, score),
                TextFormat(text::over_wave, wave),
                TextFormat(text::over_kills, kills),
                TextFormat(text::over_level, level),
                TextFormat(text::over_boss, boss_kills)
        };

        constexpr float row_size = 30.0f;
        float y = 268.0f;

        for (const char* row : rows)
        {
                ui_font::draw_center(row, center_x, y, row_size, color_text);
                y += row_size + 14.0f;
        }

        //重开与返回说明
        ui_font::draw_center(text::over_hint, center_x, y + 36.0f, 20.0f, color_text_dim);

        EndMode2D();
}