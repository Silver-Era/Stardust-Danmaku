#include "升级界面.h"
#include "界面文案.h"
#include "视口.h"
#include "渲染上下文.h"

//Dear ImGui（卡片与文字）
#include "imgui.h"

/*
升级界面实现（Dear ImGui）

浮层语义不变：只在"游玩中且存在候选"时覆盖一层，期间逻辑帧整体冻结。
只读纪律：本界面只读取候选，不修改玩法状态；被点中的下标回传给调用方。
*/

using namespace Stardust_Barrage;

namespace
{
        //面板设计尺寸
        constexpr float panel_width = 1040.0f;
        constexpr float panel_height = 480.0f;

        //卡片尺寸与间距
        constexpr int card_count = 3;
        constexpr float card_width = 270.0f;
        constexpr float card_height = 270.0f;
        constexpr float card_gap = 30.0f;
        constexpr float card_top = 104.0f;

        //配色
        const ImVec4 color_dim{ 0.0f, 0.0f, 0.0f, 0.70f };
        const ImVec4 color_title{ 1.00f, 0.91f, 0.59f, 1.00f };
        const ImVec4 color_subtitle{ 0.71f, 0.80f, 0.92f, 1.00f };
        const ImVec4 color_name{ 0.89f, 0.95f, 1.00f, 1.00f };
        const ImVec4 color_desc{ 0.64f, 0.73f, 0.85f, 1.00f };
        const ImVec4 color_hint{ 0.55f, 0.60f, 0.70f, 1.00f };
}

//绘制并处理交互
int Upgrade_Panel::draw(const Progression_System& prog) const
{
        const float scale_factor = render_ctx::scale();
        const float screen_w = static_cast<float>(render_ctx::width());
        const float screen_h = static_cast<float>(render_ctx::height());

        //缩放下限护栏
        const float effective_scale = std::max(scale_factor, 0.32f);

        const float origin_x = (screen_w - panel_width * effective_scale) * 0.5f;
        const float origin_y = (screen_h - panel_height * effective_scale) * 0.5f;

        //整屏压暗
        ImGui::GetBackgroundDrawList()->AddRectFilled(
                ImVec2(0.0f, 0.0f), ImVec2(screen_w, screen_h),
                ImGui::GetColorU32(color_dim));

        //面板
        ImGui::SetNextWindowPos(ImVec2(origin_x, origin_y));
        ImGui::SetNextWindowSize(ImVec2(panel_width * effective_scale, panel_height * effective_scale));
        ImGui::PushStyleColor(ImGuiCol_WindowBg, ImVec4(0.04f, 0.06f, 0.11f, 0.98f));
        ImGui::Begin("##升级面板", nullptr,
                ImGuiWindowFlags_NoDecoration | ImGuiWindowFlags_NoMove | ImGuiWindowFlags_NoSavedSettings
                | ImGuiWindowFlags_NoFocusOnAppearing);
        ImGui::SetWindowFontScale(effective_scale);

        //标题与副标题
        ImGui::PushStyleColor(ImGuiCol_Text, color_title);
        ImGui::SetCursorPosX((panel_width * effective_scale
                - ImGui::CalcTextSize(text::upgrade_title).x) * 0.5f);
        ImGui::TextUnformatted(text::upgrade_title);
        ImGui::PopStyleColor();

        ImGui::PushStyleColor(ImGuiCol_Text, color_subtitle);
        ImGui::SetCursorPosX((panel_width * effective_scale
                - ImGui::CalcTextSize(text::upgrade_subtitle).x) * 0.5f);
        ImGui::TextUnformatted(text::upgrade_subtitle);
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

                //卡片边框（悬停时提亮加粗）
                const bool hovered = ImGui::IsWindowHovered();
                ImDrawList* draw_list = ImGui::GetWindowDrawList();
                const ImVec2 card_min = ImGui::GetWindowPos();
                const ImVec2 card_max{ card_min.x + card_width * effective_scale,
                        card_min.y + card_height * effective_scale };
                draw_list->AddRect(card_min, card_max,
                        hovered ? ImGui::GetColorU32(ImVec4(0.59f, 0.90f, 1.00f, 1.00f))
                                : ImGui::GetColorU32(ImVec4(0.35f, 0.59f, 0.78f, 1.00f)),
                        8.0f * effective_scale, 0, (hovered ? 3.0f : 1.5f) * effective_scale);

                ImGui::PushStyleColor(ImGuiCol_Text, color_name);
                ImGui::SetCursorPosY(40.0f * effective_scale);
                ImGui::SetCursorPosX((card_width * effective_scale
                        - ImGui::CalcTextSize(card->name).x) * 0.5f);
                ImGui::TextUnformatted(card->name);
                ImGui::PopStyleColor();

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
        ImGui::SetCursorPosX((panel_width * effective_scale
                - ImGui::CalcTextSize(text::upgrade_hint).x) * 0.5f);
        ImGui::TextUnformatted(text::upgrade_hint);
        ImGui::PopStyleColor();

        ImGui::End();
        ImGui::PopStyleColor();

        return chosen;
}

