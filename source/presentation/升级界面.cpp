#include "升级界面.h"
#include "界面文案.h"
#include "配色.h"
#include "视口.h"
#include "渲染上下文.h"

//Dear ImGui（卡片与文字）
#include "imgui.h"

/*
升级界面实现（Dear ImGui，中性深灰蓝主题）

浮层语义不变：只在"游玩中且存在候选"时覆盖一层，期间逻辑帧整体冻结。
只读纪律：本界面只读取候选，不修改玩法状态；被点中的下标回传给调用方。

主题：面板深灰蓝半透明，标题近白，卡片描边淡蓝、悬停时提亮加粗，
卡名近白，描述灰蓝，提示淡蓝。
*/

using namespace Stardust_Barrage;

namespace
{
        //==================== 面板与卡片尺寸 ====================

        //面板设计尺寸
        constexpr float panel_width = 1040.0f;
        constexpr float panel_height = 480.0f;
        //缩放下限护栏
        constexpr float scale_floor = 0.32f;

        //卡片尺寸与间距
        constexpr int card_count = 3;
        constexpr float card_width = 270.0f;
        constexpr float card_height = 270.0f;
        constexpr float card_gap = 30.0f;
        constexpr float card_top = 104.0f;
        //卡片圆角
        constexpr float card_rounding = 8.0f;

        //==================== 主题色板（中性深灰蓝）====================

        //调色板浮点色转 ImGui 颜色
        constexpr ImVec4 im(const palette::rgba& c)
        {
                return ImVec4(c.r, c.g, c.b, c.a);
        }

        //整屏压暗（深灰蓝）
        constexpr ImVec4 color_dim = im(palette::ui_dim);
        //窗口底色（深灰蓝半透明）
        constexpr ImVec4 color_window = im(palette::ui_window);
        //标题（近白）
        constexpr ImVec4 color_title = im(palette::ui_title);
        //副标题（淡蓝）
        constexpr ImVec4 color_subtitle = im(palette::ui_group);
        //卡名（近白）
        constexpr ImVec4 color_name = im(palette::ui_text);
        //卡描述（灰蓝）
        constexpr ImVec4 color_desc = im(palette::ui_hint);
        //底部提示（灰蓝偏暗）
        constexpr ImVec4 color_hint{ 0.56f, 0.62f, 0.70f, 1.00f };
        //卡片底（深灰蓝）
        constexpr ImVec4 color_card = im(palette::ui_card);
        //卡片底（悬停，提亮）
        constexpr ImVec4 color_card_hover = im(palette::ui_card_hover);
        //卡片描边（淡蓝灰）
        constexpr ImVec4 color_card_line = im(palette::ui_card_line);
        //卡片描边（悬停，天蓝）
        constexpr ImVec4 color_card_line_hover = im(palette::ui_card_line_hover);

        //==================== 绘制辅助 ====================

        //在指定宽度内水平居中绘制一行文字
        void centered_text_draw(const char* content, float line_width)
        {
                ImGui::SetCursorPosX((line_width - ImGui::CalcTextSize(content).x) * 0.5f);
                ImGui::TextUnformatted(content);
        }

        //绘制卡片底色与描边（悬停时底色转暖、描边提亮加粗）
        void card_frame_draw(float width, float height, bool hovered)
        {
                ImDrawList* draw_list = ImGui::GetWindowDrawList();
                const ImVec2 card_min = ImGui::GetWindowPos();
                const ImVec2 card_max{ card_min.x + width, card_min.y + height };

                //卡片底
                draw_list->AddRectFilled(card_min, card_max,
                        ImGui::GetColorU32(hovered ? color_card_hover : color_card),
                        card_rounding);
                //卡片描边
                draw_list->AddRect(card_min, card_max,
                        ImGui::GetColorU32(hovered ? color_card_line_hover : color_card_line),
                        card_rounding, 0, hovered ? 3.0f : 1.5f);
        }
}

//绘制并处理交互
int Upgrade_Panel::draw(const Progression_System& prog) const
{
        const float screen_w = static_cast<float>(render_ctx::width());
        const float screen_h = static_cast<float>(render_ctx::height());

        //若本帧窗口尺寸异常（启动 / 切换瞬间的零尺寸帧会产出 inf / NaN 布局与坐标）
        if (screen_w <= 0.0f || screen_h <= 0.0f)
                return -1;

        //缩放下限护栏
        const float effective_scale = std::max(render_ctx::scale(), scale_floor);

        const float origin_x = (screen_w - panel_width * effective_scale) * 0.5f;
        const float origin_y = (screen_h - panel_height * effective_scale) * 0.5f;

        //整屏暖棕压暗
        ImGui::GetBackgroundDrawList()->AddRectFilled(
                ImVec2(0.0f, 0.0f), ImVec2(screen_w, screen_h),
                ImGui::GetColorU32(color_dim));

        //面板
        ImGui::SetNextWindowPos(ImVec2(origin_x, origin_y));
        ImGui::SetNextWindowSize(ImVec2(panel_width * effective_scale, panel_height * effective_scale));
        ImGui::PushStyleColor(ImGuiCol_WindowBg, color_window);
        ImGui::Begin("##升级面板", nullptr,
                ImGuiWindowFlags_NoDecoration | ImGuiWindowFlags_NoMove | ImGuiWindowFlags_NoSavedSettings
                | ImGuiWindowFlags_NoFocusOnAppearing);
        ImGui::SetWindowFontScale(effective_scale);

        //标题与副标题
        ImGui::PushStyleColor(ImGuiCol_Text, color_title);
        centered_text_draw(text::upgrade_title, panel_width * effective_scale);
        ImGui::PopStyleColor();

        ImGui::PushStyleColor(ImGuiCol_Text, color_subtitle);
        centered_text_draw(text::upgrade_subtitle, panel_width * effective_scale);
        ImGui::PopStyleColor();

        //三张卡片横向居中排开
        const float total_w = static_cast<float>(card_count) * card_width
                + static_cast<float>(card_count - 1) * card_gap;
        const float start_x = (panel_width - total_w) * 0.5f;

        //卡片纵向定位（相对窗口内容起点）
        ImGui::SetCursorPosY(card_top * effective_scale);

        int chosen = -1;

        for (int i = 0; i < card_count; ++i)
        {
                const upgrade_card* card = prog.candidate_info(i);
                if (card == nullptr)
                        continue;

                const float card_x = start_x + static_cast<float>(i) * (card_width + card_gap);

                ImGui::SetCursorPosX(card_x * effective_scale);
                ImGui::PushID(i);
                ImGui::BeginChild("##卡片", ImVec2(card_width * effective_scale,
                        card_height * effective_scale), false,
                        ImGuiWindowFlags_NoScrollbar | ImGuiWindowFlags_NoSavedSettings);

                //卡片底与描边（悬停时提亮）
                const bool hovered = ImGui::IsWindowHovered();
                card_frame_draw(card_width * effective_scale,
                        card_height * effective_scale, hovered);

                //卡名
                ImGui::PushStyleColor(ImGuiCol_Text, color_name);
                ImGui::SetCursorPosY(40.0f * effective_scale);
                centered_text_draw(card->name, card_width * effective_scale);
                ImGui::PopStyleColor();

                //卡描述（自动换行）
                ImGui::PushStyleColor(ImGuiCol_Text, color_desc);
                ImGui::SetCursorPosY(94.0f * effective_scale);
                ImGui::PushTextWrapPos(card_width * effective_scale - 16.0f);
                ImGui::TextWrapped("%s", card->desc);
                ImGui::PopTextWrapPos();
                ImGui::PopStyleColor();

                //点击选择
                if (hovered && ImGui::IsMouseClicked(0))
                        chosen = i;

                ImGui::EndChild();
                ImGui::PopID();

                if (i < card_count - 1)
                        ImGui::SameLine(0.0f, card_gap * effective_scale);
        }

        //底部提示
        ImGui::PushStyleColor(ImGuiCol_Text, color_hint);
        ImGui::SetCursorPosY((card_top + card_height + 56.0f) * effective_scale);
        centered_text_draw(text::upgrade_hint, panel_width * effective_scale);
        ImGui::PopStyleColor();

        ImGui::End();
        ImGui::PopStyleColor();

        return chosen;
}
