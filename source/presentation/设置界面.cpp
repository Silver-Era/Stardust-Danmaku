#include "设置界面.h"
#include "界面文案.h"
#include "配色.h"
#include "../foundation/设置数据.h"
#include "../communication/配置装载.h"
#include "视口.h"
#include "渲染上下文.h"

//Dear ImGui（控件本体）
#include "imgui.h"

/*
设置界面实现（Dear ImGui，中性深灰蓝主题）

浮层语义不变：面板可在主菜单、游玩、结算三处任意呼出，呼出期间逻辑帧整体冻结。
实时生效：每帧取 config 副本交给控件改写，帧末比对，有差异才 replace + mark_dirty。
窗口类改动只登记待办，由调用方在帧末调用 view::apply_window()。

主题集中在 warm_style_push / warm_style_pop 一对辅助函数中：
窗口底色深灰蓝半透明，边框与标题淡蓝，强调色天蓝，文字近白，
悬停 / 激活档统一提亮，色板来源见 配色.h。
*/

using namespace Stardust_Barrage;

namespace
{
        //==================== 面板尺寸 ====================

        //面板设计尺寸
        constexpr float panel_width = 1240.0f;
        constexpr float panel_height = 580.0f;
        //缩放下限护栏
        constexpr float scale_floor = 0.32f;
        //控件宽度（设计单位）
        constexpr float widget_width = 220.0f;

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
        //分组标题（淡蓝）
        constexpr ImVec4 color_group = im(palette::ui_group);
        //正文（近白）
        constexpr ImVec4 color_text = im(palette::ui_text);
        //提示文字（灰蓝）
        constexpr ImVec4 color_hint = im(palette::ui_hint);
        //边框（淡蓝灰）
        constexpr ImVec4 color_border = im(palette::ui_border);
        //控件底（深灰）
        constexpr ImVec4 color_frame = im(palette::ui_frame);
        //控件悬停（灰蓝）
        constexpr ImVec4 color_frame_hover = im(palette::ui_frame_hover);
        //控件激活（亮灰蓝）
        constexpr ImVec4 color_frame_active = im(palette::ui_frame_active);
        //按钮（深灰蓝）
        constexpr ImVec4 color_button = im(palette::ui_button);
        //按钮悬停（天蓝）
        constexpr ImVec4 color_button_hover = im(palette::ui_button_hover);
        //按钮按下（蓝）
        constexpr ImVec4 color_button_active = im(palette::ui_button_active);
        //勾选 / 滑块强调（天蓝）
        constexpr ImVec4 color_accent = im(palette::ui_accent);

        //==================== 下拉框选项 ====================

        const char* resolution_items[] = {
                "自动（屏幕四分之三）", "1280x720", "1600x900", "1920x1080", "2560x1440" };
        const char* aim_items[] = { "自动索敌", "鼠标校准", "鼠标自由" };
        const char* detail_items[] = { "低", "中", "高" };

        //==================== 样式辅助 ====================

        //推入整套暖金样式（颜色 16 项 + 变量 4 项）
        void warm_style_push(float scale_factor)
        {
                //窗口与文字
                ImGui::PushStyleColor(ImGuiCol_WindowBg, color_window);
                ImGui::PushStyleColor(ImGuiCol_Text, color_text);
                ImGui::PushStyleColor(ImGuiCol_Border, color_border);
                //框架类控件（滑条槽 / 输入框 / 下拉框）
                ImGui::PushStyleColor(ImGuiCol_FrameBg, color_frame);
                ImGui::PushStyleColor(ImGuiCol_FrameBgHovered, color_frame_hover);
                ImGui::PushStyleColor(ImGuiCol_FrameBgActive, color_frame_active);
                //按钮
                ImGui::PushStyleColor(ImGuiCol_Button, color_button);
                ImGui::PushStyleColor(ImGuiCol_ButtonHovered, color_button_hover);
                ImGui::PushStyleColor(ImGuiCol_ButtonActive, color_button_active);
                //强调件（勾选框 / 滑块抓手 / 下拉选中项）
                ImGui::PushStyleColor(ImGuiCol_CheckMark, color_accent);
                ImGui::PushStyleColor(ImGuiCol_SliderGrab, color_accent);
                ImGui::PushStyleColor(ImGuiCol_SliderGrabActive, color_button_active);
                ImGui::PushStyleColor(ImGuiCol_Header, color_frame_hover);
                ImGui::PushStyleColor(ImGuiCol_HeaderHovered, color_button_hover);
                ImGui::PushStyleColor(ImGuiCol_HeaderActive, color_button_active);
                //分隔线
                ImGui::PushStyleColor(ImGuiCol_Separator, color_border);

                //控件内边距与间距随缩放同步，避免大字号下控件显得拥挤
                ImGui::PushStyleVar(ImGuiStyleVar_WindowPadding, ImVec2(12.0f * scale_factor, 10.0f * scale_factor));
                ImGui::PushStyleVar(ImGuiStyleVar_FramePadding, ImVec2(8.0f * scale_factor, 4.0f * scale_factor));
                ImGui::PushStyleVar(ImGuiStyleVar_ItemSpacing, ImVec2(8.0f * scale_factor, 5.0f * scale_factor));
                ImGui::PushStyleVar(ImGuiStyleVar_WindowBorderSize, 1.0f);
        }

        //弹出暖金样式
        void warm_style_pop(void)
        {
                ImGui::PopStyleVar(4);
                ImGui::PopStyleColor(16);
        }

        //==================== 逻辑辅助 ====================

        //两份设置是否完全一致
        bool same_settings(const config::settings& left, const config::settings& right)
        {
                return left.difficulty.spawn_rate_base == right.difficulty.spawn_rate_base
                        && left.difficulty.spawn_rate_growth == right.difficulty.spawn_rate_growth
                        && left.difficulty.elite_chance == right.difficulty.elite_chance
                        && left.difficulty.enemy_cap == right.difficulty.enemy_cap
                        && left.combat.player_speed == right.combat.player_speed
                        && left.combat.player_hp == right.combat.player_hp
                        && left.combat.weapon_cooldown == right.combat.weapon_cooldown
                        && left.combat.weapon_damage == right.combat.weapon_damage
                        && left.combat.aim_mode == right.combat.aim_mode
                        && left.render.screen_shake == right.render.screen_shake
                        && left.render.bullet_trail == right.render.bullet_trail
                        && left.render.hit_particle == right.render.hit_particle
                        && left.render.show_fps == right.render.show_fps
                        && left.render.terrain_detail == right.render.terrain_detail
                        && left.render.damage_number == right.render.damage_number
                        && left.render.fps_limit == right.render.fps_limit
                        && left.render.minimap == right.render.minimap
                        && left.render.model_detail == right.render.model_detail
                        && left.window.fullscreen == right.window.fullscreen
                        && left.window.resolution_index == right.window.resolution_index
                        && left.window.view_zoom == right.window.view_zoom
                        && left.progression.xp_gain_mul == right.progression.xp_gain_mul
                        && left.progression.xp_need_scale == right.progression.xp_need_scale
                        && left.progression.pickup_radius_mul == right.progression.pickup_radius_mul
                        && left.progression.boss_wave_interval == right.progression.boss_wave_interval;
        }

        //绘制分组标题（亮金字 + 暖金分隔线）
        void group_header_draw(const char* label)
        {
                ImGui::PushStyleColor(ImGuiCol_Text, color_group);
                ImGui::TextUnformatted(label);
                ImGui::PopStyleColor();
                ImGui::Separator();
        }
}

//构造
Settings_Panel::Settings_Panel(void) = default;

//打开
void Settings_Panel::open(void)
{
        shown = true;
}

//关闭
void Settings_Panel::close(void)
{
        shown = false;
}

//是否处于打开状态
bool Settings_Panel::visible(void) const
{
        return shown;
}

//本次交互是否改动了窗口类设置
bool Settings_Panel::window_pending(void) const
{
        return window_dirty;
}

//清空窗口待办标记
void Settings_Panel::clear_window_pending(void)
{
        window_dirty = false;
}

//绘制并处理交互
settings_action Settings_Panel::draw(void)
{
        //若本帧窗口尺寸异常（启动 / 切换瞬间的零尺寸帧会产出 inf / NaN 布局与坐标）
        if (render_ctx::width() <= 0 || render_ctx::height() <= 0)
                return settings_action::none;

        //---------- 尺寸换算：设计单位 → 屏幕像素 ----------
        float scale_factor = render_ctx::scale();

        //可用区域留边距，保证窄窗口下面板完整落在屏幕内
        const float fit_w = static_cast<float>(render_ctx::width()) * 0.94f / panel_width;
        const float fit_h = static_cast<float>(render_ctx::height()) * 0.92f / panel_height;
        scale_factor = std::min(scale_factor, std::min(fit_w, fit_h));
        scale_factor = std::max(scale_factor, scale_floor);

        //整屏暖棕压暗
        ImGui::GetBackgroundDrawList()->AddRectFilled(
                ImVec2(0.0f, 0.0f),
                ImVec2(static_cast<float>(render_ctx::width()), static_cast<float>(render_ctx::height())),
                ImGui::GetColorU32(color_dim));

        //面板居中
        ImGui::SetNextWindowPos(ImVec2(
                (static_cast<float>(render_ctx::width()) - panel_width * scale_factor) * 0.5f,
                (static_cast<float>(render_ctx::height()) - panel_height * scale_factor) * 0.5f));
        ImGui::SetNextWindowSize(ImVec2(panel_width * scale_factor, panel_height * scale_factor));

        warm_style_push(scale_factor);
        ImGui::Begin("##设置面板", nullptr,
                ImGuiWindowFlags_NoDecoration | ImGuiWindowFlags_NoMove | ImGuiWindowFlags_NoSavedSettings
                | ImGuiWindowFlags_NoFocusOnAppearing);
        ImGui::SetWindowFontScale(scale_factor);

        //标题
        ImGui::PushStyleColor(ImGuiCol_Text, color_title);
        ImGui::TextUnformatted(text::settings_title);
        ImGui::PopStyleColor();

        //---------- 取副本交给控件改写 ----------
        const config::settings before = config::get();
        config::settings draft = before;
        settings_action action = settings_action::none;

        //三列表格（表格式布局让三列都从顶部开始排列，而不是像 Columns 那样逐列向下续排）
        //若表格被完全裁剪（BeginTable 返回 false），TableNextColumn 等一律不可调用，
        //本帧直接收尾：End 与样式弹出必须与前面的 Begin / Push 严格配对
        if (!ImGui::BeginTable("##设置列", 3,
                ImGuiTableFlags_SizingStretchSame | ImGuiTableFlags_NoSavedSettings))
        {
                ImGui::End();
                warm_style_pop();
                return settings_action::none;
        }
        ImGui::TableNextColumn();

        //----- 第一列：难度 / 窗口 -----
        group_header_draw(text::settings_group_difficulty);

        ImGui::SetNextItemWidth(widget_width * scale_factor);
        ImGui::SliderFloat(text::settings_spawn_rate, &draft.difficulty.spawn_rate_base,
                config::spawn_rate_base_min, config::spawn_rate_base_max, "%.1f");
        ImGui::SetNextItemWidth(widget_width * scale_factor);
        ImGui::SliderFloat(text::settings_spawn_growth, &draft.difficulty.spawn_rate_growth,
                config::spawn_rate_growth_min, config::spawn_rate_growth_max, "%.2f");
        ImGui::SetNextItemWidth(widget_width * scale_factor);
        ImGui::SliderFloat(text::settings_elite_chance, &draft.difficulty.elite_chance,
                config::elite_chance_min, config::elite_chance_max, "%.2f");

        //敌人上限是整数，滑条以浮点承载
        float enemy_cap_value = static_cast<float>(draft.difficulty.enemy_cap);
        ImGui::SetNextItemWidth(widget_width * scale_factor);
        ImGui::SliderFloat(text::settings_enemy_cap, &enemy_cap_value,
                static_cast<float>(config::enemy_cap_min), static_cast<float>(config::enemy_cap_max), "%.0f");
        draft.difficulty.enemy_cap = static_cast<int>(enemy_cap_value + 0.5f);

        ImGui::Spacing();
        group_header_draw(text::settings_group_window);

        ImGui::Checkbox(text::settings_fullscreen, &draft.window.fullscreen);

        ImGui::SetNextItemWidth(widget_width * scale_factor);
        ImGui::Combo(text::settings_resolution, &draft.window.resolution_index,
                resolution_items, IM_ARRAYSIZE(resolution_items));

        ImGui::SetNextItemWidth(widget_width * scale_factor);
        ImGui::SliderFloat(text::settings_view_zoom, &draft.window.view_zoom,
                config::view_zoom_min, config::view_zoom_max, "%.2f");

        float fps_value = static_cast<float>(draft.render.fps_limit);
        ImGui::SetNextItemWidth(widget_width * scale_factor);
        ImGui::SliderFloat(text::settings_fps_limit, &fps_value,
                static_cast<float>(config::fps_limit_min),
                static_cast<float>(config::fps_limit_max), "%.0f");
        draft.render.fps_limit = static_cast<int>(fps_value + 0.5f);

        ImGui::TableNextColumn();

        //----- 第二列：战斗 / 成长 -----
        group_header_draw(text::settings_group_combat);

        ImGui::SetNextItemWidth(widget_width * scale_factor);
        ImGui::SliderFloat(text::settings_player_speed, &draft.combat.player_speed,
                config::player_speed_min, config::player_speed_max, "%.0f");

        float player_hp_value = static_cast<float>(draft.combat.player_hp);
        ImGui::SetNextItemWidth(widget_width * scale_factor);
        ImGui::SliderFloat(text::settings_player_hp, &player_hp_value,
                static_cast<float>(config::player_hp_min), static_cast<float>(config::player_hp_max), "%.0f");
        draft.combat.player_hp = static_cast<int>(player_hp_value + 0.5f);

        ImGui::SetNextItemWidth(widget_width * scale_factor);
        ImGui::SliderFloat(text::settings_fire_interval, &draft.combat.weapon_cooldown,
                config::weapon_cooldown_min, config::weapon_cooldown_max, "%.2f");

        float damage_value = static_cast<float>(draft.combat.weapon_damage);
        ImGui::SetNextItemWidth(widget_width * scale_factor);
        ImGui::SliderFloat(text::settings_weapon_damage, &damage_value,
                static_cast<float>(config::weapon_damage_min),
                static_cast<float>(config::weapon_damage_max), "%.0f");
        draft.combat.weapon_damage = static_cast<int>(damage_value + 0.5f);

        ImGui::SetNextItemWidth(widget_width * scale_factor);
        ImGui::Combo(text::settings_aim_mode, &draft.combat.aim_mode,
                aim_items, IM_ARRAYSIZE(aim_items));

        ImGui::Spacing();
        group_header_draw(text::settings_group_growth);

        ImGui::SetNextItemWidth(widget_width * scale_factor);
        ImGui::SliderFloat(text::settings_xp_gain_mul, &draft.progression.xp_gain_mul,
                config::xp_gain_mul_min, config::xp_gain_mul_max, "%.2f");
        ImGui::SetNextItemWidth(widget_width * scale_factor);
        ImGui::SliderFloat(text::settings_xp_need_scale, &draft.progression.xp_need_scale,
                config::xp_need_scale_min, config::xp_need_scale_max, "%.2f");
        ImGui::SetNextItemWidth(widget_width * scale_factor);
        ImGui::SliderFloat(text::settings_pickup_radius_mul, &draft.progression.pickup_radius_mul,
                config::pickup_radius_mul_min, config::pickup_radius_mul_max, "%.2f");

        float boss_interval_value = static_cast<float>(draft.progression.boss_wave_interval);
        ImGui::SetNextItemWidth(widget_width * scale_factor);
        ImGui::SliderFloat(text::settings_boss_interval, &boss_interval_value,
                static_cast<float>(config::boss_wave_interval_min),
                static_cast<float>(config::boss_wave_interval_max), "%.0f");
        draft.progression.boss_wave_interval = static_cast<int>(boss_interval_value + 0.5f);

        ImGui::TableNextColumn();

        //----- 第三列：渲染 -----
        group_header_draw(text::settings_group_render);

        ImGui::Checkbox(text::settings_screen_shake, &draft.render.screen_shake);
        ImGui::Checkbox(text::settings_bullet_trail, &draft.render.bullet_trail);
        ImGui::Checkbox(text::settings_hit_particle, &draft.render.hit_particle);
        ImGui::Checkbox(text::settings_show_fps, &draft.render.show_fps);
        ImGui::Checkbox(text::settings_terrain_detail, &draft.render.terrain_detail);
        ImGui::Checkbox(text::settings_damage_number, &draft.render.damage_number);
        ImGui::Checkbox(text::settings_minimap, &draft.render.minimap);

        ImGui::SetNextItemWidth(widget_width * scale_factor);
        ImGui::Combo(text::settings_model_detail, &draft.render.model_detail,
                detail_items, IM_ARRAYSIZE(detail_items));

        ImGui::EndTable();

        ImGui::Spacing();
        ImGui::Separator();

        //---------- 底部按钮 ----------
        const float button_width = 250.0f * scale_factor;
        const float button_height = 38.0f * scale_factor;

        //恢复默认
        if (ImGui::Button(text::settings_btn_default, ImVec2(button_width, button_height)))
                draft = config::make_default();
        ImGui::SameLine();
        if (ImGui::Button(text::settings_btn_resume, ImVec2(button_width, button_height)))
                action = settings_action::resume;
        ImGui::SameLine();
        if (ImGui::Button(text::settings_btn_menu, ImVec2(button_width, button_height)))
                action = settings_action::menu;
        ImGui::SameLine();
        if (ImGui::Button(text::settings_btn_quit, ImVec2(button_width, button_height)))
                action = settings_action::quit;

        //底部提示
        ImGui::PushStyleColor(ImGuiCol_Text, color_hint);
        ImGui::TextUnformatted(text::settings_hint);
        ImGui::PopStyleColor();

        ImGui::End();
        warm_style_pop();

        //---------- 差异落库 ----------
        if (!same_settings(draft, before))
        {
                //窗口类改动登记待办，由调用方在帧末应用
                if ((draft.window.fullscreen != before.window.fullscreen)
                        || (draft.window.resolution_index != before.window.resolution_index))
                        window_dirty = true;

                config::replace(draft);
                config::mark_dirty();
        }

        return action;
}
