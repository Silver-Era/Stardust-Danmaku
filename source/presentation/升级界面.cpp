#include "升级界面.h"
#include "界面文案.h"
#include "字体.h"
#include "视口.h"

/*
升级界面实现

全部绘制都在屏幕像素空间完成，故"设计单位 x view::scale()"的换算在本文件内完成一次，
卡片命中判定直接用鼠标的屏幕像素坐标与同一批矩形比较，二者天然对齐。
*/

using namespace Stardust_Barrage;

namespace
{
        //面板设计尺寸
        constexpr float panel_width = 1040.0f;
        constexpr float panel_height = 480.0f;

        //卡片排布（横向等距；数量固定为候选数）
        constexpr int card_count = 3;
        constexpr float card_width = 280.0f;
        constexpr float card_height = 300.0f;
        constexpr float card_gap = 30.0f;
        constexpr float card_top = 116.0f;

        //标题与提示的纵向位置（相对面板左上角）
        constexpr float title_y = 24.0f;
        constexpr float subtitle_y = 76.0f;
        constexpr float hint_y = 436.0f;

        //卡片内文字的纵向位置
        constexpr float card_name_y = 40.0f;
        constexpr float card_desc_y = 104.0f;

        //字号（设计单位）
        constexpr float title_size = 40.0f;
        constexpr float subtitle_size = 20.0f;
        constexpr float card_name_size = 26.0f;
        constexpr float card_desc_size = 17.0f;
        constexpr float hint_size = 17.0f;

        //配色
        constexpr Color color_dim{ 0, 0, 0, 180 };
        constexpr Color color_title{ 255, 232, 150, 255 };
        constexpr Color color_subtitle{ 180, 205, 235, 255 };
        constexpr Color color_card{ 24, 32, 48, 235 };
        constexpr Color color_card_hover{ 46, 70, 100, 245 };
        constexpr Color color_card_line{ 90, 150, 200, 255 };
        constexpr Color color_card_hover_line{ 150, 230, 255, 255 };
        constexpr Color color_name{ 228, 242, 255, 255 };
        constexpr Color color_desc{ 162, 186, 216, 255 };
        constexpr Color color_hint{ 140, 152, 178, 255 };
}

//绘制并处理交互
int Upgrade_Panel::draw(const Progression_System& prog) const
{
        //---------- 尺寸换算：设计单位 → 屏幕像素 ----------
        const float s = view::scale();
        const float screen_w = static_cast<float>(view::width());
        const float screen_h = static_cast<float>(view::height());
        const float origin_x = (screen_w - panel_width * s) * 0.5f;
        const float origin_y = (screen_h - panel_height * s) * 0.5f;

        //设计单位矩形转屏幕像素矩形
        auto rect = [&](float x, float y, float w, float h) -> Rectangle
        {
                return Rectangle{ origin_x + x * s, origin_y + y * s, w * s, h * s };
        };

        //整屏压暗，突出浮层
        DrawRectangle(0, 0, static_cast<int>(screen_w), static_cast<int>(screen_h), color_dim);

        //标题与副标题（居中于面板）
        const float panel_center_x = origin_x + panel_width * 0.5f * s;
        ui_font::draw_center(text::upgrade_title, panel_center_x, origin_y + title_y * s,
                title_size * s, color_title);
        ui_font::draw_center(text::upgrade_subtitle, panel_center_x, origin_y + subtitle_y * s,
                subtitle_size * s, color_subtitle);

        //三张卡片横向居中排开
        const float total_w = static_cast<float>(card_count) * card_width
                + static_cast<float>(card_count - 1) * card_gap;
        const float start_x = (panel_width - total_w) * 0.5f;

        //鼠标位置（屏幕像素；raygui/raylib 均为同一坐标系）
        const Vector2 mouse = GetMousePosition();

        //本次被点中的候选下标（-1 表示未选择）
        int chosen = -1;

        for (int i = 0; i < card_count; i++)
        {
                //候选不足（如卡池见底）时不画该格
                const upgrade_card* card = prog.candidate_info(i);
                if (card == nullptr)
                        continue;

                const float x = start_x + static_cast<float>(i) * (card_width + card_gap);
                const Rectangle box = rect(x, card_top, card_width, card_height);

                //悬停高亮（命中判定与绘制共用同一矩形，故二者不会错位）
                const bool hover = CheckCollisionPointRec(mouse, box);

                DrawRectangleRec(box, hover ? color_card_hover : color_card);
                DrawRectangleLinesEx(box, (hover ? 3.0f : 2.0f) * s,
                        hover ? color_card_hover_line : color_card_line);

                //卡片内文字统一水平居中
                const float card_center_x = box.x + box.width * 0.5f;
                ui_font::draw_center(card->name, card_center_x, box.y + card_name_y * s,
                        card_name_size * s, color_name);
                ui_font::draw_center(card->desc, card_center_x, box.y + card_desc_y * s,
                        card_desc_size * s, color_desc);

                //点击选择：本界面只回传下标，落地由调用方完成
                if (hover && IsMouseButtonPressed(MOUSE_BUTTON_LEFT))
                        chosen = i;
        }

        //底部提示
        ui_font::draw_center(text::upgrade_hint, panel_center_x, origin_y + hint_y * s,
                hint_size * s, color_hint);

        return chosen;
}
