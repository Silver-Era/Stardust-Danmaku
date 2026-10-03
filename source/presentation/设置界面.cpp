#include "设置界面.h"
#include "raygui.h"
#include "界面文案.h"
#include "../foundation/设置数据.h"
#include "../communication/配置装载.h"
#include "字体.h"
#include "视口.h"

/*
设置界面实现

坐标系（务必与其余界面区分）：
本文件所有绘制都在"屏幕像素空间"完成，绝不套 BeginMode2D(view::ui_camera())。
原因是 raygui 用 GetMousePosition() 取鼠标位置，而该坐标不受相机矩阵影响——
若把控件画在相机内，控件与命中判定就会错位。
故本文件自带一份"设计单位 × view::scale() → 像素"的换算（rect 与各处 * s）。

字号的两条路径：
<1>raygui 控件文字走 TEXT_SIZE 样式，该值以字体原生像素为单位（内部按 TEXT_SIZE/baseSize 缩放）
<2>标题 / 分组名 / 底部提示走 ui_font::draw，其字号直接给"像素值"，
   因为 ui_font::draw 只做 DrawTextEx，不加任何缩放（见 字体.h 说明）

实时生效：
每帧取 config::get() 的副本交控件改写，帧末与原件比对，
有差异才 config::replace + config::mark_dirty，
故未改动时本面板不产生任何写操作，改动后下一帧即生效、约 0.4 秒后落盘。
*/

using namespace Stardust_Barrage;

namespace
{
        //面板设计尺寸（五组 24 项，三列布局；高度按最长列取）
        constexpr float panel_width = 1240.0f;
        constexpr float panel_height = 580.0f;

        //三列横向位置与列宽（相对面板左上角；滑条行总宽 = slider_offset + slider_width
        //= 370，故最右列起点须 ≤ panel_width - 370，否则滑条会越出面板右缘）
        constexpr float column_left = 32.0f;
        constexpr float column_mid = 448.0f;
        constexpr float column_right = 862.0f;

        //两个分组的纵向位置（上下两段）
        constexpr float group_first_y = 56.0f;
        constexpr float group_second_y = 300.0f;
        //分组标题占的高度：标题下方紧接首行
        constexpr float group_header_height = 30.0f;

        //行高与行间距
        constexpr float row_height = 30.0f;
        constexpr float row_step = 40.0f;

        //滑条：标签占左侧，滑条居中，数值留在最右
        constexpr float slider_offset = 170.0f;
        constexpr float slider_width = 200.0f;
        //下拉框（分辨率 / 瞄准模式 / 建模精度）宽度，与滑条等宽以保证不越出面板右缘
        constexpr float combo_width = 200.0f;

        //底部按钮与提示
        constexpr float button_y = 500.0f;
        constexpr float button_height = 38.0f;
        constexpr float button_margin = 32.0f;
        constexpr float button_gap = 16.0f;
        constexpr float hint_y = 552.0f;

        //文字设计字号
        constexpr float title_text_size = 26.0f;
        constexpr float group_text_size = 22.0f;
        constexpr float row_text_size = 20.0f;
        constexpr float hint_text_size = 17.0f;

        //配色
        constexpr Color color_dim{ 0, 0, 0, 150 };
        constexpr Color color_title{ 120, 225, 255, 255 };
        constexpr Color color_group{ 180, 205, 235, 255 };
        constexpr Color color_hint{ 140, 152, 178, 255 };

        //两份设置是否完全一致（逐项比对，任一项不同即视为有改动）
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
                        && left.progression.boss_wave_interval
                                == right.progression.boss_wave_interval;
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
        //---------- 尺寸换算：设计单位 → 屏幕像素 ----------
        /*
        面板缩放取三者最小值：界面缩放、按宽度装得下的缩放、按高度装得下的缩放
        <1>只取界面缩放时，窄窗口（layout_width < panel_width）会把第三列推到屏幕之外，
           "第三列不可见"正是由此而来（B4 修复项）
        <2>取最小值后无论窗口多窄，面板整体始终完整落在屏幕内，只是整体略小
        */
        float s = view::scale();
        const float screen_w = static_cast<float>(view::width());
        const float screen_h = static_cast<float>(view::height());

        //可用区域留 4% / 6% 的边距，避免面板紧贴屏幕边缘
        float fit_w = screen_w * 0.94f / panel_width;
        float fit_h = screen_h * 0.92f / panel_height;
        if (fit_w < s)
                s = fit_w;
        if (fit_h < s)
                s = fit_h;

        //缩放下限护栏：面板再小也要保证文字可读（低于该值基本无法操作）
        constexpr float scale_floor = 0.32f;
        if (s < scale_floor)
                s = scale_floor;

        //面板在屏幕内居中
        const float origin_x = (screen_w - panel_width * s) * 0.5f;
        const float origin_y = (screen_h - panel_height * s) * 0.5f;

        //设计单位矩形转屏幕像素矩形
        auto rect = [&](float x, float y, float w, float h) -> Rectangle
        {
                return Rectangle{ origin_x + x * s, origin_y + y * s, w * s, h * s };
        };

        //---------- raygui 字体与样式 ----------
        //字体只需设置一次；GuiSetFont 内部会先加载默认样式表，
        //故必须"先字体、后样式"，否则样式表会把字体回退成内置字体
        if (!styled)
        {
                Font handle = ui_font::font();
                if (handle.texture.id > 0)
                {
                        GuiSetFont(handle);
                        //复选框默认文字在框的左侧，改为框右侧（与其余行标签方向一致）
                        GuiSetStyle(CHECKBOX, TEXT_ALIGNMENT, TEXT_ALIGN_RIGHT);
                        styled = true;
                }
        }

        //字号随窗口缩放逐帧更新（TEXT_SIZE 以字体原生像素为单位）
        GuiSetStyle(DEFAULT, TEXT_SIZE, static_cast<int>(row_text_size * s + 0.5f));

        //---------- 底板 ----------
        //整屏压暗，突出浮层
        DrawRectangle(0, 0, static_cast<int>(screen_w), static_cast<int>(screen_h), color_dim);
        GuiPanel(rect(0.0f, 0.0f, panel_width, panel_height), "");

        //标题
        ui_font::draw(text::settings_title, origin_x + 32.0f * s, origin_y + 14.0f * s,
                title_text_size * s, color_title);

        //分组标题
        auto group_header = [&](float x, float y, const char* label)
        {
                ui_font::draw(label, origin_x + x * s, origin_y + y * s, group_text_size * s,
                        color_group);
        };

        //行纵向位置：分组标题之下依次排开
        auto row_y = [](float group_y, int index)
        {
                return group_y + group_header_height + static_cast<float>(index) * row_step;
        };

        //滑条行：标签作 textLeft（右对齐于滑条左侧），数值作 textRight
        auto slider_row = [&](float x, float y, const char* label, float* value, float lo, float hi,
                const string& shown_text)
        {
                GuiSlider(rect(x + slider_offset, y, slider_width, row_height), label,
                        shown_text.c_str(), value, lo, hi);
        };

        //开关行：复选框
        auto switch_row = [&](float x, float y, const char* label, bool* value)
        {
                GuiCheckBox(rect(x, y, 30.0f, row_height), label, value);
        };

        //---------- 取副本交给控件改写 ----------
        const config::settings before = config::get();
        config::settings draft = before;
        settings_action action = settings_action::none;

        //----- 第一列上：难度 -----
        group_header(column_left, group_first_y, text::settings_group_difficulty);

        slider_row(column_left, row_y(group_first_y, 0), text::settings_spawn_rate,
                &draft.difficulty.spawn_rate_base, config::spawn_rate_base_min,
                config::spawn_rate_base_max, format("{:.1f}", draft.difficulty.spawn_rate_base));

        slider_row(column_left, row_y(group_first_y, 1), text::settings_spawn_growth,
                &draft.difficulty.spawn_rate_growth, config::spawn_rate_growth_min,
                config::spawn_rate_growth_max,
                format("{:.2f}", draft.difficulty.spawn_rate_growth));

        slider_row(column_left, row_y(group_first_y, 2), text::settings_elite_chance,
                &draft.difficulty.elite_chance, config::elite_chance_min,
                config::elite_chance_max, format("{:.2f}", draft.difficulty.elite_chance));

        //敌人上限是整数，滑条以浮点承载，改动后取整
        float enemy_cap_value = static_cast<float>(draft.difficulty.enemy_cap);
        slider_row(column_left, row_y(group_first_y, 3), text::settings_enemy_cap, &enemy_cap_value,
                static_cast<float>(config::enemy_cap_min), static_cast<float>(config::enemy_cap_max),
                format("{}", draft.difficulty.enemy_cap));
        draft.difficulty.enemy_cap = static_cast<int>(enemy_cap_value + 0.5f);

        //----- 第一列下：窗口 -----
        group_header(column_left, group_second_y, text::settings_group_window);

        switch_row(column_left, row_y(group_second_y, 0), text::settings_fullscreen,
                &draft.window.fullscreen);

        //分辨率：下拉框无 textLeft 参数，故标签另行绘制
        ui_font::draw(text::settings_resolution, origin_x + column_left * s,
                origin_y + (row_y(group_second_y, 1) + 6.0f) * s, row_text_size * s, color_group);
        GuiComboBox(rect(column_left + slider_offset, row_y(group_second_y, 1), combo_width,
                row_height), text::resolution_join, &draft.window.resolution_index);

        slider_row(column_left, row_y(group_second_y, 2), text::settings_view_zoom,
                &draft.window.view_zoom, config::view_zoom_min, config::view_zoom_max,
                format("{:.2f}", draft.window.view_zoom));

        //帧率上限是整数（每帧现取并交给 SetTargetFPS，改动下一帧即生效）
        float fps_value = static_cast<float>(draft.render.fps_limit);
        slider_row(column_left, row_y(group_second_y, 3), text::settings_fps_limit, &fps_value,
                static_cast<float>(config::fps_limit_min),
                static_cast<float>(config::fps_limit_max),
                format("{}", draft.render.fps_limit));
        draft.render.fps_limit = static_cast<int>(fps_value + 0.5f);

        //----- 第二列上：战斗 -----
        group_header(column_mid, group_first_y, text::settings_group_combat);

        slider_row(column_mid, row_y(group_first_y, 0), text::settings_player_speed,
                &draft.combat.player_speed, config::player_speed_min, config::player_speed_max,
                format("{:.0f}", draft.combat.player_speed));

        //玩家生命是整数
        float player_hp_value = static_cast<float>(draft.combat.player_hp);
        slider_row(column_mid, row_y(group_first_y, 1), text::settings_player_hp, &player_hp_value,
                static_cast<float>(config::player_hp_min), static_cast<float>(config::player_hp_max),
                format("{}", draft.combat.player_hp));
        draft.combat.player_hp = static_cast<int>(player_hp_value + 0.5f);

        slider_row(column_mid, row_y(group_first_y, 2), text::settings_fire_interval,
                &draft.combat.weapon_cooldown, config::weapon_cooldown_min,
                config::weapon_cooldown_max,
                format("{:.2f}", draft.combat.weapon_cooldown));

        //单发伤害是整数
        float damage_value = static_cast<float>(draft.combat.weapon_damage);
        slider_row(column_mid, row_y(group_first_y, 3), text::settings_weapon_damage,
                &damage_value, static_cast<float>(config::weapon_damage_min),
                static_cast<float>(config::weapon_damage_max),
                format("{}", draft.combat.weapon_damage));
        draft.combat.weapon_damage = static_cast<int>(damage_value + 0.5f);

        //瞄准模式（第 5 行）：下拉框三档，标签另行绘制（与分辨率同一做法）
        ui_font::draw(text::settings_aim_mode, origin_x + column_mid * s,
                origin_y + (row_y(group_first_y, 4) + 6.0f) * s, row_text_size * s, color_group);
        GuiComboBox(rect(column_mid + slider_offset, row_y(group_first_y, 4), combo_width,
                row_height), text::aim_mode_join, &draft.combat.aim_mode);

        //----- 第二列下：成长 -----
        group_header(column_mid, group_second_y, text::settings_group_growth);

        slider_row(column_mid, row_y(group_second_y, 0), text::settings_xp_gain_mul,
                &draft.progression.xp_gain_mul, config::xp_gain_mul_min, config::xp_gain_mul_max,
                format("{:.2f}", draft.progression.xp_gain_mul));

        slider_row(column_mid, row_y(group_second_y, 1), text::settings_xp_need_scale,
                &draft.progression.xp_need_scale, config::xp_need_scale_min,
                config::xp_need_scale_max, format("{:.2f}", draft.progression.xp_need_scale));

        slider_row(column_mid, row_y(group_second_y, 2), text::settings_pickup_radius_mul,
                &draft.progression.pickup_radius_mul, config::pickup_radius_mul_min,
                config::pickup_radius_mul_max,
                format("{:.2f}", draft.progression.pickup_radius_mul));

        //首领间隔是整数（单位是难度档位）
        float boss_interval_value = static_cast<float>(draft.progression.boss_wave_interval);
        slider_row(column_mid, row_y(group_second_y, 3), text::settings_boss_interval,
                &boss_interval_value, static_cast<float>(config::boss_wave_interval_min),
                static_cast<float>(config::boss_wave_interval_max),
                format("{}", draft.progression.boss_wave_interval));
        draft.progression.boss_wave_interval = static_cast<int>(boss_interval_value + 0.5f);

        //----- 第三列：渲染（开关 7 项 + 建模精度下拉）-----
        group_header(column_right, group_first_y, text::settings_group_render);

        switch_row(column_right, row_y(group_first_y, 0), text::settings_screen_shake,
                &draft.render.screen_shake);
        switch_row(column_right, row_y(group_first_y, 1), text::settings_bullet_trail,
                &draft.render.bullet_trail);
        switch_row(column_right, row_y(group_first_y, 2), text::settings_hit_particle,
                &draft.render.hit_particle);
        switch_row(column_right, row_y(group_first_y, 3), text::settings_show_fps,
                &draft.render.show_fps);
        switch_row(column_right, row_y(group_first_y, 4), text::settings_terrain_detail,
                &draft.render.terrain_detail);
        switch_row(column_right, row_y(group_first_y, 5), text::settings_damage_number,
                &draft.render.damage_number);
        switch_row(column_right, row_y(group_first_y, 6), text::settings_minimap,
                &draft.render.minimap);

        //建模精度（第 8 行）：低 / 中 / 高
        ui_font::draw(text::settings_model_detail, origin_x + column_right * s,
                origin_y + (row_y(group_first_y, 7) + 6.0f) * s, row_text_size * s, color_group);
        GuiComboBox(rect(column_right + slider_offset, row_y(group_first_y, 7), combo_width,
                row_height), text::model_detail_join, &draft.render.model_detail);

        //---------- 底部按钮（等宽平分）----------
        const float usable_width = panel_width - button_margin * 2.0f;
        const float button_width = (usable_width - button_gap * 3.0f) / 4.0f;

        //第 index 枚按钮的横向位置
        auto button_x = [&](int index)
        {
                return button_margin + static_cast<float>(index) * (button_width + button_gap);
        };

        //恢复默认：整份替换为默认值，面板保持打开以便继续查看
        if (GuiButton(rect(button_x(0), button_y, button_width, button_height),
                text::settings_btn_default) != 0)
                draft = config::make_default();
        //返回游戏：仅关闭浮层，原阶段不变
        else if (GuiButton(rect(button_x(1), button_y, button_width, button_height),
                text::settings_btn_resume) != 0)
                action = settings_action::resume;
        //返回主菜单
        else if (GuiButton(rect(button_x(2), button_y, button_width, button_height),
                text::settings_btn_menu) != 0)
                action = settings_action::menu;
        //退出游戏
        else if (GuiButton(rect(button_x(3), button_y, button_width, button_height),
                text::settings_btn_quit) != 0)
                action = settings_action::quit;

        //底部提示
        ui_font::draw(text::settings_hint, origin_x + button_margin * s, origin_y + hint_y * s,
                hint_text_size * s, color_hint);

        //---------- 差异落库 ----------
        if (!same_settings(draft, before))
        {
                //窗口类改动要作用于操作系统窗口，但绘制中途重建窗口有风险，
                //故只登记待办，由调用方在帧末统一应用
                if ((draft.window.fullscreen != before.window.fullscreen)
                        || (draft.window.resolution_index != before.window.resolution_index))
                        window_dirty = true;

                config::replace(draft);
                config::mark_dirty();
        }

        return action;
}