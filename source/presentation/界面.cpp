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
        //强调色（生涯记录等次要高亮）
        constexpr Color color_accent{ 90, 200, 255, 255 };
        //新纪录提示（暖金）
        constexpr Color color_record{ 255, 214, 110, 255 };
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
        ClearBackground(color_back);

        //居中基准（设计单位）
        float center_x = view::layout_width() * 0.5f;

        BeginMode2D(view::ui_camera());

        //标题与副标题
        ui_font::draw_center(text::game_title, center_x, 150.0f, 62.0f, color_title);
        ui_font::draw_center(text::game_subtitle, center_x, 226.0f, 24.0f, color_text_dim);

        //生涯记录：尚无记录时（两项均为 0）不显示，避免开局就是一行 0
        if (best_score > 0 || best_wave > 0)
                ui_font::draw_center(TextFormat(text::menu_best, best_score, best_wave),
                        center_x, 266.0f, 22.0f, color_accent);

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
                ui_font::draw_center(line, center_x, y, line_size, color_text);
                y += line_size + 12.0f;
        }

        EndMode2D();
}

//绘制结算画面
void Screen::draw_over(const result_summary& result) const
{
        //居中基准（设计单位）
        float center_x = view::layout_width() * 0.5f;

        BeginMode2D(view::ui_camera());

        //半透明遮罩压暗冻结的游玩画面（整屏设计区域）
        DrawRectangle(0, 0, static_cast<int>(view::layout_width()),
                static_cast<int>(view::layout_height()), color_mask);

        //标题
        ui_font::draw_center(text::over_title, center_x, 108.0f, 56.0f, color_title);

        //刷新纪录时在标题下方给一条醒目提示
        if (result.new_record)
                ui_font::draw_center(text::over_record, center_x, 168.0f, 26.0f, color_record);

        /*
        战绩九行（居中）：得分 / 波次 / 击杀 / 等级 / 首领 / 时长 / 每秒伤害 / 最高连击 / 历史最高分
        <1>行距与起始位置按"九行 + 提示"在 720 设计高内排布
        <2>每条先格式化成各自的 string 再绘制：raylib 的 TextFormat 只有 4 个轮转静态缓冲区，
           同时持有 5 个以上返回值会互相覆盖（旧版结算的五行就踩在这个坑上）
        */
        //时长格式化为 mm:ss
        int total_seconds = static_cast<int>(result.elapsed + 0.5f);
        if (total_seconds < 0)
                total_seconds = 0;

        string time_text = string(TextFormat("%02d:%02d", total_seconds / 60, total_seconds % 60));

        vector<string> rows;
        rows.reserve(9);
        rows.push_back(string(TextFormat(text::over_score, result.score)));
        rows.push_back(string(TextFormat(text::over_wave, result.wave)));
        rows.push_back(string(TextFormat(text::over_kills, result.kills)));
        rows.push_back(string(TextFormat(text::over_level, result.level)));
        rows.push_back(string(TextFormat(text::over_boss, result.boss_kills)));
        rows.push_back(string(TextFormat(text::over_time, time_text.c_str())));
        rows.push_back(string(TextFormat(text::over_dps, static_cast<double>(result.dps))));
        rows.push_back(string(TextFormat(text::over_max_combo, result.best_combo)));
        rows.push_back(string(TextFormat(text::over_best, result.best_score)));

        constexpr float row_size = 26.0f;
        constexpr float row_step = 34.0f;
        float y = 212.0f;

        for (const string& row : rows)
        {
                ui_font::draw_center(row.c_str(), center_x, y, row_size, color_text);
                y += row_step;
        }

        //重开与返回说明
        ui_font::draw_center(text::over_hint, center_x, y + 16.0f, 20.0f, color_text_dim);

        EndMode2D();
}

//绘制暂停浮层
void Screen::draw_pause(void) const
{
        //居中基准（设计单位）
        float center_x = view::layout_width() * 0.5f;
        float center_y = view::layout_height() * 0.5f;

        BeginMode2D(view::ui_camera());

        //整屏压暗：暂停期间画面应当"停下来"，而不是继续读游玩信息
        DrawRectangle(0, 0, static_cast<int>(view::layout_width()),
                static_cast<int>(view::layout_height()), color_mask);

        //标题 / 副标题 / 提示三段纵排，整体在屏幕中心附近
        ui_font::draw_center(text::pause_title, center_x, center_y - 46.0f, 52.0f, color_title);
        ui_font::draw_center(text::pause_subtitle, center_x, center_y + 24.0f, 24.0f, color_text);
        ui_font::draw_center(text::pause_hint, center_x, center_y + 62.0f, 20.0f, color_text_dim);

        EndMode2D();
}