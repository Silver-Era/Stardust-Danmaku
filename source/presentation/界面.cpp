#include "界面.h"
#include "界面文案.h"
#include "视口.h"
#include "渲染上下文.h"

/*
界面实现
坐标一律按 1280x720 设计单位书写，由渲染上下文换算为像素后绘制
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
        //强调色
        constexpr Color color_accent{ 90, 200, 255, 255 };
        //新纪录提示
        constexpr Color color_record{ 255, 214, 110, 255 };
        //遮罩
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
        pause_flag = false;
}

//切到结算
void Screen::to_over(void)
{
        phase = game_state::over;
        pause_flag = false;
}

//切回主菜单
void Screen::to_menu(void)
{
        phase = game_state::menu;
        pause_flag = false;
}

//是否处于暂停
bool Screen::paused(void) const
{
        return pause_flag;
}

//设置暂停态
void Screen::set_paused(bool value)
{
        pause_flag = value;
}

//绘制主菜单
void Screen::draw_menu(int best_score, int best_wave) const
{
        const float w = view::layout_width();
        const float h = view::layout_height();
        const float center_x = w * 0.5f;

        //整屏底色
        render_ctx::ui_rect(0.0f, 0.0f, w, h, color_back);

        //标题与副标题
        render_ctx::ui_text(text::game_title, center_x, 150.0f, 62.0f, color_title, 1);
        render_ctx::ui_text(text::game_subtitle, center_x, 226.0f, 24.0f, color_text_dim, 1);

        //生涯记录
        if (best_score > 0 || best_wave > 0)
        {
                char record[96];
                std::snprintf(record, sizeof(record), text::menu_best, best_score, best_wave);
                render_ctx::ui_text(record, center_x, 266.0f, 22.0f, color_accent, 1);
        }

        //操作说明
        const char* lines[] = {
                text::menu_line_move,
                text::menu_line_fire,
                text::menu_line_pause,
                text::menu_line_start,
                text::menu_line_quit
        };

        constexpr float line_size = 22.0f;
        float y = 366.0f;

        for (const char* line : lines)
        {
                render_ctx::ui_text(line, center_x, y, line_size, color_text, 1);
                y += line_size + 12.0f;
        }
}

//绘制结算画面
void Screen::draw_over(const result_summary& result) const
{
        const float w = view::layout_width();
        const float h = view::layout_height();
        const float center_x = w * 0.5f;

        //整屏遮罩
        render_ctx::ui_rect(0.0f, 0.0f, w, h, color_mask);

        //标题
        render_ctx::ui_text(text::over_title, center_x, 108.0f, 56.0f, color_title, 1);

        //刷新纪录提示
        if (result.new_record)
                render_ctx::ui_text(text::over_record, center_x, 168.0f, 26.0f, color_record, 1);

        //时长格式化为 mm:ss
        int total_seconds = static_cast<int>(result.elapsed + 0.5f);
        if (total_seconds < 0)
                total_seconds = 0;
        char time_text[32];
        std::snprintf(time_text, sizeof(time_text), "%02d:%02d", total_seconds / 60, total_seconds % 60);

        //战绩九行
        char rows[9][64];
        std::snprintf(rows[0], sizeof(rows[0]), text::over_score, result.score);
        std::snprintf(rows[1], sizeof(rows[1]), text::over_wave, result.wave);
        std::snprintf(rows[2], sizeof(rows[2]), text::over_kills, result.kills);
        std::snprintf(rows[3], sizeof(rows[3]), text::over_level, result.level);
        std::snprintf(rows[4], sizeof(rows[4]), text::over_boss, result.boss_kills);
        std::snprintf(rows[5], sizeof(rows[5]), text::over_time, time_text);
        std::snprintf(rows[6], sizeof(rows[6]), text::over_dps, static_cast<double>(result.dps));
        std::snprintf(rows[7], sizeof(rows[7]), text::over_max_combo, result.best_combo);
        std::snprintf(rows[8], sizeof(rows[8]), text::over_best, result.best_score);

        constexpr float row_size = 26.0f;
        constexpr float row_step = 34.0f;
        float y = 212.0f;

        for (const auto& row : rows)
        {
                render_ctx::ui_text(row, center_x, y, row_size, color_text, 1);
                y += row_step;
        }

        //重开与返回说明
        render_ctx::ui_text(text::over_hint, center_x, y + 16.0f, 20.0f, color_text_dim, 1);
}

//绘制暂停浮层
void Screen::draw_pause(void) const
{
        const float w = view::layout_width();
        const float h = view::layout_height();
        const float center_x = w * 0.5f;
        const float center_y = h * 0.5f;

        //整屏压暗
        render_ctx::ui_rect(0.0f, 0.0f, w, h, color_mask);

        //三段纵排
        render_ctx::ui_text(text::pause_title, center_x, center_y - 46.0f, 52.0f, color_title, 1);
        render_ctx::ui_text(text::pause_subtitle, center_x, center_y + 24.0f, 24.0f, color_text, 1);
        render_ctx::ui_text(text::pause_hint, center_x, center_y + 62.0f, 20.0f, color_text_dim, 1);
}
