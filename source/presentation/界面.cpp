#include "界面.h"
#include "配色.h"
#include "界面文案.h"
#include "视口.h"
#include "渲染上下文.h"

/*
界面实现（中性主题）

坐标一律按 1280x720 设计单位书写，由渲染上下文换算为像素后绘制。
三张画面共用同一套色板：深灰蓝底、近白标题、灰蓝次文字、天蓝强调。
*/

using namespace Stardust_Barrage;

namespace
{
        //==================== 主题色板（中性深灰蓝 + 白字 + 天蓝强调）====================

        //标题（近白）
        constexpr Color color_title = palette::ui_title_color;
        //标题阴影（深灰）
        constexpr Color color_shadow = palette::ui_shadow_color;
        //主文字（近白）
        constexpr Color color_text = palette::ui_text_color;
        //次文字（灰蓝）
        constexpr Color color_text_dim = palette::ui_text_dim_color;
        //强调色（天蓝）
        constexpr Color color_accent = palette::ui_accent_color;
        //新纪录提示（亮蓝）
        constexpr Color color_record{ 140, 205, 255, 255 };
        //整屏遮罩（深灰蓝）
        constexpr Color color_mask = palette::ui_mask;
        //面板底色（深灰蓝半透明）
        constexpr Color color_panel = palette::ui_panel;
        //面板底色（主菜单用，更浅）
        constexpr Color color_panel_light = palette::ui_panel_light;

        //==================== 共用绘制件 ====================

        //布局尺寸是否合法
        //启动 / 全屏切换瞬间可能出现零尺寸帧：此时 view::scale() 为 0，
        //layout_width() 等产出 inf / NaN，若照常落笔会把非法坐标灌入
        //ImGui 绘制列表（访问违例 / 设备丢失，无日志崩溃），故整帧跳过
        bool layout_valid(float width, float height)
        {
                return std::isfinite(width) && std::isfinite(height)
                        && width > 0.0f && height > 0.0f;
        }

        //绘制暖金描边圆角面板
        void panel_draw(float x, float y, float width, float height, const Color& fill)
        {
                //面板底
                render_ctx::ui_rect_round(x, y, width, height, 12.0f, fill);
                //面板暖金描边
                render_ctx::ui_rect_round_line(x, y, width, height, 12.0f, 1.2f,
                        Color{ color_accent.r, color_accent.g, color_accent.b, 90 });
        }

        //绘制带阴影的暖金标题（水平居中）
        void title_draw(const char* title, float center_x, float y, float size)
        {
                //阴影偏移层
                render_ctx::ui_text(title, center_x + 2.0f, y + 2.0f, size, color_shadow, 1);
                //暖金主层
                render_ctx::ui_text(title, center_x, y, size, color_title, 1);
        }

        //绘制标题下的橙金强调短线
        void accent_line_draw(float center_x, float y, float width)
        {
                render_ctx::ui_rect(center_x - width * 0.5f, y, width, 2.0f,
                        Color{ color_accent.r, color_accent.g, color_accent.b, 150 });
        }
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

        //若本帧布局尺寸异常（零尺寸帧）
        if (!layout_valid(w, h))
                return;

        //整屏底色：上下两段深灰蓝渐变（夜景蓝灰）
        render_ctx::ui_rect_gradient_v(0.0f, 0.0f, w, h * 0.55f,
                palette::ui_menu_top, palette::ui_menu_mid);
        render_ctx::ui_rect_gradient_v(0.0f, h * 0.55f, w, h * 0.45f,
                palette::ui_menu_mid, palette::ui_menu_bottom);

        //标题
        title_draw(text::game_title, center_x, 140.0f, 46.0f);

        //标题下的强调线
        accent_line_draw(center_x, 212.0f, 220.0f);

        //副标题
        render_ctx::ui_text(text::game_subtitle, center_x, 228.0f, 18.0f, color_text_dim, 1);

        //生涯记录
        if (best_score > 0 || best_wave > 0)
        {
                char record[96];
                std::snprintf(record, sizeof(record), text::menu_best, best_score, best_wave);
                render_ctx::ui_text(record, center_x, 260.0f, 15.0f, color_accent, 1);
        }

        //操作说明（半透明暖棕面板）
        constexpr float panel_w = 600.0f;
        constexpr float panel_h = 214.0f;
        const float panel_x = center_x - panel_w * 0.5f;
        const float panel_y = 322.0f;

        panel_draw(panel_x, panel_y, panel_w, panel_h, color_panel_light);

        const char* lines[] = {
                text::menu_line_move,
                text::menu_line_fire,
                text::menu_line_pause,
                text::menu_line_start,
                text::menu_line_quit
        };

        constexpr float line_size = 16.0f;
        float y = panel_y + 24.0f;

        for (const char* line : lines)
        {
                render_ctx::ui_text(line, center_x, y, line_size, color_text, 1);
                y += 32.0f;
        }
}

//绘制结算画面
void Screen::draw_over(const result_summary& result) const
{
        const float w = view::layout_width();
        const float h = view::layout_height();
        const float center_x = w * 0.5f;

        //若本帧布局尺寸异常（零尺寸帧）
        if (!layout_valid(w, h))
                return;

        //整屏暖棕遮罩
        render_ctx::ui_rect(0.0f, 0.0f, w, h, color_mask);

        //结算面板
        constexpr float panel_w = 620.0f;
        constexpr float panel_h = 430.0f;
        const float panel_x = center_x - panel_w * 0.5f;
        const float panel_y = (h - panel_h) * 0.5f;

        panel_draw(panel_x, panel_y, panel_w, panel_h, color_panel);

        //标题
        title_draw(text::over_title, center_x, panel_y + 24.0f, 34.0f);

        //标题下的强调线
        accent_line_draw(center_x, panel_y + 64.0f, 160.0f);

        //刷新纪录提示
        if (result.new_record)
                render_ctx::ui_text(text::over_record, center_x, panel_y + 78.0f, 16.0f, color_record, 1);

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

        constexpr float row_size = 20.0f;
        constexpr float row_step = 30.0f;
        float y = panel_y + 112.0f;

        for (const auto& row : rows)
        {
                render_ctx::ui_text(row, center_x, y, row_size, color_text, 1);
                y += row_step;
        }

        //重开与返回说明
        render_ctx::ui_text(text::over_hint, center_x, panel_y + panel_h - 34.0f, 14.0f,
                color_text_dim, 1);
}

//绘制暂停浮层
void Screen::draw_pause(void) const
{
        const float w = view::layout_width();
        const float h = view::layout_height();
        const float center_x = w * 0.5f;
        const float center_y = h * 0.5f;

        //若本帧布局尺寸异常（零尺寸帧）
        if (!layout_valid(w, h))
                return;

        //整屏暖棕压暗
        render_ctx::ui_rect(0.0f, 0.0f, w, h, color_mask);

        //暂停面板
        constexpr float panel_w = 440.0f;
        constexpr float panel_h = 190.0f;
        const float panel_x = center_x - panel_w * 0.5f;
        const float panel_y = center_y - panel_h * 0.5f;

        panel_draw(panel_x, panel_y, panel_w, panel_h, color_panel);

        //三段纵排
        title_draw(text::pause_title, center_x, panel_y + 26.0f, 34.0f);
        render_ctx::ui_text(text::pause_subtitle, center_x, panel_y + 86.0f, 16.0f, color_text, 1);
        render_ctx::ui_text(text::pause_hint, center_x, panel_y + 128.0f, 14.0f, color_text_dim, 1);
}
