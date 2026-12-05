#include "升级界面.h"
#include "界面文案.h"
#include "配色.h"
#include "视口.h"
#include "渲染上下文.h"

/*
升级界面实现（引擎原生 UI）

浮层语义不变：只在"游玩中且存在候选"时覆盖一层，期间逻辑帧整体冻结。
只读纪律：本界面只读取候选，不修改玩法状态；被点中的下标回传给调用方。

控件生命周期：整屏压暗、面板、三张卡片（底板 + 卡名 + 描述 + 覆盖按钮）与提示
只在首帧构建一次，此后每帧只更新矩形、字号与文本。
*/

using namespace Stardust_Barrage;

namespace
{
        //==================== 面板与卡片尺寸（设计单位） ====================

        //面板设计尺寸
        constexpr float panel_width = 1040.0f;
        constexpr float panel_height = 480.0f;
        //缩放下限护栏
        constexpr float scale_floor = 0.32f;

        //卡片数量与尺寸
        constexpr int card_count = 3;
        constexpr float card_width = 270.0f;
        constexpr float card_height = 270.0f;
        constexpr float card_gap = 30.0f;
        constexpr float card_top = 104.0f;
        //卡片圆角
        constexpr float card_rounding = 8.0f;

        //字号
        constexpr float title_size = 30.0f;
        constexpr float subtitle_size = 16.0f;
        constexpr float name_size = 20.0f;
        constexpr float desc_size = 14.0f;
        constexpr float hint_size = 14.0f;

        //常驻控件句柄
        struct panel_state
        {
                //是否已构建
                bool built = false;
                //整屏压暗 / 面板 / 标题 / 副标题 / 底部提示
                SilverEngine::Ui_Handle mask = 0;
                SilverEngine::Ui_Handle panel = 0;
                SilverEngine::Ui_Handle title = 0;
                SilverEngine::Ui_Handle subtitle = 0;
                SilverEngine::Ui_Handle hint = 0;
                //卡片底板 / 卡名 / 描述 / 覆盖按钮
                SilverEngine::Ui_Handle cards[card_count]{};
                SilverEngine::Ui_Handle names[card_count]{};
                SilverEngine::Ui_Handle descs[card_count]{};
                SilverEngine::Ui_Handle buttons[card_count]{};
        };

        //常驻控件集合（单实例）
        panel_state g_panel;

        //调色板浮点色转原生 UI 颜色
        SilverEngine::Ui_Color ui_color(const palette::rgba& color)
        {
                SilverEngine::Ui_Color out{};
                out.r = color.r;
                out.g = color.g;
                out.b = color.b;
                out.a = color.a;
                return out;
        }

        //按可见性批量设置句柄
        void visible_apply(SilverEngine::Ui_Context* ui, bool visible)
        {
                const SilverEngine::Ui_Handle fixed[] = { g_panel.mask, g_panel.panel,
                        g_panel.title, g_panel.subtitle, g_panel.hint };
                for (const SilverEngine::Ui_Handle handle : fixed)
                        ui->visible_set(handle, visible);
                for (const SilverEngine::Ui_Handle handle : g_panel.cards)
                        ui->visible_set(handle, visible);
                for (const SilverEngine::Ui_Handle handle : g_panel.names)
                        ui->visible_set(handle, visible);
                for (const SilverEngine::Ui_Handle handle : g_panel.descs)
                        ui->visible_set(handle, visible);
                for (const SilverEngine::Ui_Handle handle : g_panel.buttons)
                        ui->visible_set(handle, visible);
        }
}

//构建常驻控件（幂等）
void Upgrade_Panel::build(void)
{
        //已构建或上下文缺失则忽略
        if (g_panel.built)
                return;
        SilverEngine::Ui_Context* ui = render_ctx::ui_context();
        if (ui == nullptr)
                return;

        const SilverEngine::Ui_Handle root = ui->root_get();

        //整屏压暗与主面板
        g_panel.mask = ui->panel_create(root, SilverEngine::Ui_Rect{}, ui_color(palette::ui_dim));
        g_panel.panel = ui->panel_create(root, SilverEngine::Ui_Rect{}, ui_color(palette::ui_window));
        ui->corner_radius_set(g_panel.panel, 10.0f);

        //标题与副标题（水平居中）
        g_panel.title = ui->label_create(root, SilverEngine::Ui_Rect{}, text::upgrade_title,
                ui_color(palette::ui_title));
        ui->text_halign_set(g_panel.title, SilverEngine::Ui_Align::Center);
        g_panel.subtitle = ui->label_create(root, SilverEngine::Ui_Rect{}, text::upgrade_subtitle,
                ui_color(palette::ui_group));
        ui->text_halign_set(g_panel.subtitle, SilverEngine::Ui_Align::Center);

        //三张卡片
        for (int index = 0; index < card_count; ++index)
        {
                g_panel.cards[index] = ui->panel_create(root, SilverEngine::Ui_Rect{},
                        ui_color(palette::ui_card));
                g_panel.names[index] = ui->label_create(root, SilverEngine::Ui_Rect{}, "",
                        ui_color(palette::ui_text));
                ui->text_halign_set(g_panel.names[index], SilverEngine::Ui_Align::Center);
                g_panel.descs[index] = ui->label_create(root, SilverEngine::Ui_Rect{}, "",
                        ui_color(palette::ui_hint));
                //描述自动换行
                ui->text_layout_set(g_panel.descs[index], true, 0.0f, SilverEngine::Ui_Align::Start);
                //覆盖按钮只负责命中与悬停，底色透明
                g_panel.buttons[index] = ui->button_create(root, SilverEngine::Ui_Rect{}, "");
                ui->role_set(g_panel.buttons[index], SilverEngine::Ui_Role::Custom);
                ui->color_set(g_panel.buttons[index], SilverEngine::Ui_Color{ 0.0f, 0.0f, 0.0f, 0.0f });
        }

        //底部提示
        g_panel.hint = ui->label_create(root, SilverEngine::Ui_Rect{}, text::upgrade_hint,
                ui_color(palette::ui_hint));
        ui->text_halign_set(g_panel.hint, SilverEngine::Ui_Align::Center);

        //初始全部隐藏
        visible_apply(ui, false);
        g_panel.built = true;
}

//同步浮层显隐
void Upgrade_Panel::set_visible(bool visible)
{
        //未构建或上下文缺失则忽略
        if (!g_panel.built)
                return;
        SilverEngine::Ui_Context* ui = render_ctx::ui_context();
        if (ui == nullptr)
                return;
        visible_apply(ui, visible);
}

//绘制并处理交互
int Upgrade_Panel::draw(const Progression_System& prog)
{
        const float screen_w = static_cast<float>(render_ctx::width());
        const float screen_h = static_cast<float>(render_ctx::height());

        //若本帧窗口尺寸异常（启动 / 切换瞬间的零尺寸帧会产出 inf / NaN 布局与坐标）
        if (screen_w <= 0.0f || screen_h <= 0.0f)
                return -1;

        //确保控件已构建
        build();
        SilverEngine::Ui_Context* ui = render_ctx::ui_context();
        if (ui == nullptr || !g_panel.built)
                return -1;

        //缩放下限护栏
        const float scale = std::max(render_ctx::scale(), scale_floor);

        const float origin_x = (screen_w - panel_width * scale) * 0.5f;
        const float origin_y = (screen_h - panel_height * scale) * 0.5f;

        //设计单位矩形 → 像素矩形
        auto rect = [&](float x, float y, float width, float height) -> SilverEngine::Ui_Rect
        {
                return SilverEngine::Ui_Rect{ origin_x + x * scale, origin_y + y * scale,
                        width * scale, height * scale };
        };

        //整屏压暗
        ui->rect_set(g_panel.mask, SilverEngine::Ui_Rect{ 0.0f, 0.0f, screen_w, screen_h });
        //面板
        ui->rect_set(g_panel.panel, rect(0.0f, 0.0f, panel_width, panel_height));
        ui->corner_radius_set(g_panel.panel, 10.0f * scale);
        ui->border_set(g_panel.panel, 1.0f * scale, ui_color(palette::ui_border));

        //标题与副标题
        ui->rect_set(g_panel.title, rect(0.0f, 20.0f, panel_width, 40.0f));
        ui->text_font_set(g_panel.title, render_ctx::ui_font_pixel(title_size * scale));
        ui->rect_set(g_panel.subtitle, rect(0.0f, 60.0f, panel_width, 24.0f));
        ui->text_font_set(g_panel.subtitle, render_ctx::ui_font_pixel(subtitle_size * scale));
        //底部提示
        ui->rect_set(g_panel.hint, rect(0.0f, 430.0f, panel_width, 24.0f));
        ui->text_font_set(g_panel.hint, render_ctx::ui_font_pixel(hint_size * scale));

        //固定控件显示
        ui->visible_set(g_panel.mask, true);
        ui->visible_set(g_panel.panel, true);
        ui->visible_set(g_panel.title, true);
        ui->visible_set(g_panel.subtitle, true);
        ui->visible_set(g_panel.hint, true);

        //三张卡片横向居中排开
        const float total_w = static_cast<float>(card_count) * card_width
                + static_cast<float>(card_count - 1) * card_gap;
        const float start_x = (panel_width - total_w) * 0.5f;

        int chosen = -1;
        for (int index = 0; index < card_count; ++index)
        {
                const upgrade_card* card = prog.candidate_info(index);
                const float card_x = start_x + static_cast<float>(index) * (card_width + card_gap);

                //候选为空：隐藏该卡全部控件
                if (card == nullptr)
                {
                        ui->visible_set(g_panel.cards[index], false);
                        ui->visible_set(g_panel.names[index], false);
                        ui->visible_set(g_panel.descs[index], false);
                        ui->visible_set(g_panel.buttons[index], false);
                        continue;
                }

                //卡片底板与覆盖按钮
                ui->rect_set(g_panel.cards[index], rect(card_x, card_top, card_width, card_height));
                ui->rect_set(g_panel.buttons[index], rect(card_x, card_top, card_width, card_height));
                //覆盖按钮圆角与卡片一致
                ui->corner_radius_set(g_panel.cards[index], card_rounding * scale);
                ui->corner_radius_set(g_panel.buttons[index], card_rounding * scale);
                ui->visible_set(g_panel.cards[index], true);
                ui->visible_set(g_panel.buttons[index], true);

                //悬停态：提亮底色并加粗描边
                const bool hovered = ui->hovered_get(g_panel.buttons[index]);
                ui->color_set(g_panel.cards[index],
                        ui_color(hovered ? palette::ui_card_hover : palette::ui_card));
                ui->border_set(g_panel.cards[index], (hovered ? 3.0f : 1.5f) * scale,
                        ui_color(hovered ? palette::ui_card_line_hover : palette::ui_card_line));

                //卡名
                ui->rect_set(g_panel.names[index],
                        rect(card_x, card_top + 36.0f, card_width, 28.0f));
                ui->text_font_set(g_panel.names[index], render_ctx::ui_font_pixel(name_size * scale));
                ui->text_set(g_panel.names[index], card->name);
                ui->visible_set(g_panel.names[index], true);

                //卡描述（自动换行）
                ui->rect_set(g_panel.descs[index],
                        rect(card_x + 16.0f, card_top + 90.0f, card_width - 32.0f, 150.0f));
                ui->text_font_set(g_panel.descs[index], render_ctx::ui_font_pixel(desc_size * scale));
                ui->text_set(g_panel.descs[index], card->desc);
                ui->visible_set(g_panel.descs[index], true);

                //点击选择（点击标记由上一帧交互产生）
                if (ui->clicked_consume(g_panel.buttons[index]))
                        chosen = index;
        }

        //候选为空时由调用方隐藏浮层
        return chosen;
}
