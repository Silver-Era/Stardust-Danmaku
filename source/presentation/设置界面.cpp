#include "设置界面.h"
#include "界面文案.h"
#include "配色.h"
#include "../foundation/设置数据.h"
#include "../communication/配置装载.h"
#include "视口.h"
#include "渲染上下文.h"

/*
设置界面实现（引擎原生 UI）

浮层语义不变：面板可在主菜单、游玩、结算三处任意呼出，呼出期间逻辑帧整体冻结。
实时生效：每帧读取控件状态并与 config::get() 比对，有差异才 replace + mark_dirty。
窗口类改动只登记待办，由调用方在帧末调用 view::apply_window()。

控件生命周期：
所有控件只在首帧构建一次（由界面分层预留后调用 build），此后每帧只更新矩形、
字号与文本，故悬停 / 按下 / 焦点等交互状态可跨帧保持。
*/

using namespace Stardust_Barrage;

namespace
{
        //==================== 面板尺寸（设计单位） ====================

        //面板设计尺寸
        constexpr float panel_width = 1240.0f;
        constexpr float panel_height = 580.0f;
        //缩放下限护栏
        constexpr float scale_floor = 0.32f;
        //控件宽度（设计单位）
        constexpr float widget_width = 220.0f;
        //三列起点
        constexpr float column_x[3] = { 16.0f, 430.0f, 844.0f };
        //行距与控件高度
        constexpr float row_step = 44.0f;
        constexpr float control_height = 20.0f;
        //标签字号
        constexpr float label_size = 14.0f;
        //分组标题字号
        constexpr float group_size = 16.0f;
        //标题字号
        constexpr float title_size = 24.0f;
        //底部按钮尺寸
        constexpr float button_width = 250.0f;
        constexpr float button_height = 38.0f;

        //==================== 控件编号 ====================

        //滑动条编号
        enum slider_slot
        {
                slider_spawn_rate,
                slider_spawn_growth,
                slider_elite_chance,
                slider_enemy_cap,
                slider_view_zoom,
                slider_fps_limit,
                slider_player_speed,
                slider_player_hp,
                slider_fire_interval,
                slider_weapon_damage,
                slider_xp_gain,
                slider_xp_need_scale,
                slider_pickup_radius,
                slider_boss_interval,
                slider_count
        };

        //复选框编号
        enum check_slot
        {
                check_fullscreen,
                check_screen_shake,
                check_bullet_trail,
                check_hit_particle,
                check_show_fps,
                check_terrain_detail,
                check_damage_number,
                check_minimap,
                check_count
        };

        //下拉框编号
        enum combo_slot
        {
                combo_resolution,
                combo_aim_mode,
                combo_model_detail,
                combo_count
        };

        //底部按钮编号
        enum button_slot
        {
                button_default,
                button_resume,
                button_menu,
                button_quit,
                button_count
        };

        //滑动条元数据（名称、取值范围与小数位）
        struct slider_meta
        {
                //名称
                const char* name;
                //最小值
                float min_value;
                //最大值
                float max_value;
                //显示小数位
                int decimals;
        };

        //滑动条元数据表（与 slider_slot 一一对应）
        const slider_meta slider_metas[slider_count] = {
                { text::settings_spawn_rate, config::spawn_rate_base_min, config::spawn_rate_base_max, 1 },
                { text::settings_spawn_growth, config::spawn_rate_growth_min, config::spawn_rate_growth_max, 2 },
                { text::settings_elite_chance, config::elite_chance_min, config::elite_chance_max, 2 },
                { text::settings_enemy_cap, static_cast<float>(config::enemy_cap_min),
                        static_cast<float>(config::enemy_cap_max), 0 },
                { text::settings_view_zoom, config::view_zoom_min, config::view_zoom_max, 2 },
                { text::settings_fps_limit, static_cast<float>(config::fps_limit_min),
                        static_cast<float>(config::fps_limit_max), 0 },
                { text::settings_player_speed, config::player_speed_min, config::player_speed_max, 0 },
                { text::settings_player_hp, static_cast<float>(config::player_hp_min),
                        static_cast<float>(config::player_hp_max), 0 },
                { text::settings_fire_interval, config::weapon_cooldown_min,
                        config::weapon_cooldown_max, 2 },
                { text::settings_weapon_damage, static_cast<float>(config::weapon_damage_min),
                        static_cast<float>(config::weapon_damage_max), 0 },
                { text::settings_xp_gain_mul, config::xp_gain_mul_min, config::xp_gain_mul_max, 2 },
                { text::settings_xp_need_scale, config::xp_need_scale_min,
                        config::xp_need_scale_max, 2 },
                { text::settings_pickup_radius_mul, config::pickup_radius_mul_min,
                        config::pickup_radius_mul_max, 2 },
                { text::settings_boss_interval, static_cast<float>(config::boss_wave_interval_min),
                        static_cast<float>(config::boss_wave_interval_max), 0 }
        };

        //复选框名称表
        const char* const check_names[check_count] = {
                text::settings_fullscreen,
                text::settings_screen_shake,
                text::settings_bullet_trail,
                text::settings_hit_particle,
                text::settings_show_fps,
                text::settings_terrain_detail,
                text::settings_damage_number,
                text::settings_minimap
        };

        //下拉框名称表
        const char* const combo_names[combo_count] = {
                text::settings_resolution,
                text::settings_aim_mode,
                text::settings_model_detail
        };

        //常驻控件句柄
        struct panel_state
        {
                //是否已构建
                bool built = false;
                //整屏压暗 / 面板 / 标题 / 底部提示
                SilverEngine::Ui_Handle mask = 0;
                SilverEngine::Ui_Handle panel = 0;
                SilverEngine::Ui_Handle title = 0;
                SilverEngine::Ui_Handle hint = 0;
                //分组标题
                SilverEngine::Ui_Handle groups[5]{};
                //滑动条标签与控件
                SilverEngine::Ui_Handle slider_labels[slider_count]{};
                SilverEngine::Ui_Handle sliders[slider_count]{};
                //复选框
                SilverEngine::Ui_Handle checks[check_count]{};
                //下拉项改用循环按钮（原生下拉的展开列表会被控件自身矩形裁剪）
                SilverEngine::Ui_Handle combo_buttons[combo_count]{};
                //底部按钮
                SilverEngine::Ui_Handle buttons[button_count]{};
        };

        //常驻控件集合（单实例）
        panel_state g_panel;

        //循环按钮当前选项下标（resolution / aim_mode / model_detail）
        int g_combo_state[combo_count] = { 0, 0, 0 };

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

        //按分隔符拆分选项串（供下拉框使用）
        std::vector<std::string> split_items(const char* joined)
        {
                std::vector<std::string> items;
                //空串返回空表
                if (joined == nullptr)
                        return items;
                std::string current;
                for (const char* cursor = joined; *cursor != '\0'; ++cursor)
                {
                        //分号即分隔
                        if (*cursor == ';')
                        {
                                items.push_back(current);
                                current.clear();
                        }
                        else
                                current.push_back(*cursor);
                }
                //最后一段
                if (!current.empty())
                        items.push_back(current);
                return items;
        }

        //取下拉项名称表
        const std::vector<std::string>& combo_items_get(int slot)
        {
                static const std::vector<std::string> resolution_items =
                        split_items(text::resolution_join);
                static const std::vector<std::string> aim_items =
                        split_items(text::aim_mode_join);
                static const std::vector<std::string> detail_items =
                        split_items(text::model_detail_join);
                if (slot == combo_resolution)
                        return resolution_items;
                if (slot == combo_aim_mode)
                        return aim_items;
                return detail_items;
        }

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

        //滑动条取值（0..1）
        float slider_value_get(SilverEngine::Ui_Context* ui, int slot)
        {
                float value = 0.0f;
                //读取失败按 0 处理
                if (!ui->value_get(g_panel.sliders[slot], value))
                        return 0.0f;
                return value;
        }

        //滑动条取值换算为设置值
        float slider_scaled_get(SilverEngine::Ui_Context* ui, int slot)
        {
                const slider_meta& meta = slider_metas[slot];
                const float raw = meta.min_value + (meta.max_value - meta.min_value)
                        * slider_value_get(ui, slot);
                //量化到万分之一，避免"设置→控件→设置"往返的浮点误差反复触发落盘
                return std::round(raw * 10000.0f) / 10000.0f;
        }

        //滑动条取值换算为整数设置值
        int slider_int_get(SilverEngine::Ui_Context* ui, int slot)
        {
                return static_cast<int>(slider_scaled_get(ui, slot) + 0.5f);
        }

        //设置值换算为滑动条 0..1
        float slider_value_of(int slot, float value)
        {
                const slider_meta& meta = slider_metas[slot];
                const float span = meta.max_value - meta.min_value;
                //跨度非法按 0 处理
                if (!(span > 0.0f))
                        return 0.0f;
                const float ratio = (value - meta.min_value) / span;
                return std::clamp(ratio, 0.0f, 1.0f);
        }

        //读取全部控件为一份设置
        config::settings read_widgets(SilverEngine::Ui_Context* ui)
        {
                config::settings value = config::make_default();

                //难度
                value.difficulty.spawn_rate_base = slider_scaled_get(ui, slider_spawn_rate);
                value.difficulty.spawn_rate_growth = slider_scaled_get(ui, slider_spawn_growth);
                value.difficulty.elite_chance = slider_scaled_get(ui, slider_elite_chance);
                value.difficulty.enemy_cap = slider_int_get(ui, slider_enemy_cap);

                //战斗
                value.combat.player_speed = slider_scaled_get(ui, slider_player_speed);
                value.combat.player_hp = slider_int_get(ui, slider_player_hp);
                value.combat.weapon_cooldown = slider_scaled_get(ui, slider_fire_interval);
                value.combat.weapon_damage = slider_int_get(ui, slider_weapon_damage);
                value.combat.aim_mode = g_combo_state[combo_aim_mode];

                //渲染
                value.render.screen_shake = ui->checked_get(g_panel.checks[check_screen_shake]);
                value.render.bullet_trail = ui->checked_get(g_panel.checks[check_bullet_trail]);
                value.render.hit_particle = ui->checked_get(g_panel.checks[check_hit_particle]);
                value.render.show_fps = ui->checked_get(g_panel.checks[check_show_fps]);
                value.render.terrain_detail = ui->checked_get(g_panel.checks[check_terrain_detail]);
                value.render.damage_number = ui->checked_get(g_panel.checks[check_damage_number]);
                value.render.minimap = ui->checked_get(g_panel.checks[check_minimap]);
                value.render.fps_limit = slider_int_get(ui, slider_fps_limit);
                value.render.model_detail = g_combo_state[combo_model_detail];

                //窗口
                value.window.fullscreen = ui->checked_get(g_panel.checks[check_fullscreen]);
                value.window.resolution_index = g_combo_state[combo_resolution];
                value.window.view_zoom = slider_scaled_get(ui, slider_view_zoom);

                //成长
                value.progression.xp_gain_mul = slider_scaled_get(ui, slider_xp_gain);
                value.progression.xp_need_scale = slider_scaled_get(ui, slider_xp_need_scale);
                value.progression.pickup_radius_mul = slider_scaled_get(ui, slider_pickup_radius);
                value.progression.boss_wave_interval = slider_int_get(ui, slider_boss_interval);

                return value;
        }

        //把设置写回控件（用于恢复默认）
        void write_widgets(SilverEngine::Ui_Context* ui, const config::settings& value)
        {
                //难度
                ui->value_set(g_panel.sliders[slider_spawn_rate],
                        slider_value_of(slider_spawn_rate, value.difficulty.spawn_rate_base));
                ui->value_set(g_panel.sliders[slider_spawn_growth],
                        slider_value_of(slider_spawn_growth, value.difficulty.spawn_rate_growth));
                ui->value_set(g_panel.sliders[slider_elite_chance],
                        slider_value_of(slider_elite_chance, value.difficulty.elite_chance));
                ui->value_set(g_panel.sliders[slider_enemy_cap],
                        slider_value_of(slider_enemy_cap, static_cast<float>(value.difficulty.enemy_cap)));

                //战斗
                ui->value_set(g_panel.sliders[slider_player_speed],
                        slider_value_of(slider_player_speed, value.combat.player_speed));
                ui->value_set(g_panel.sliders[slider_player_hp],
                        slider_value_of(slider_player_hp, static_cast<float>(value.combat.player_hp)));
                ui->value_set(g_panel.sliders[slider_fire_interval],
                        slider_value_of(slider_fire_interval, value.combat.weapon_cooldown));
                ui->value_set(g_panel.sliders[slider_weapon_damage],
                        slider_value_of(slider_weapon_damage, static_cast<float>(value.combat.weapon_damage)));
                g_combo_state[combo_aim_mode] = std::clamp(value.combat.aim_mode,
                        config::aim_mode_min, config::aim_mode_max);

                //渲染
                ui->checked_set(g_panel.checks[check_screen_shake], value.render.screen_shake);
                ui->checked_set(g_panel.checks[check_bullet_trail], value.render.bullet_trail);
                ui->checked_set(g_panel.checks[check_hit_particle], value.render.hit_particle);
                ui->checked_set(g_panel.checks[check_show_fps], value.render.show_fps);
                ui->checked_set(g_panel.checks[check_terrain_detail], value.render.terrain_detail);
                ui->checked_set(g_panel.checks[check_damage_number], value.render.damage_number);
                ui->checked_set(g_panel.checks[check_minimap], value.render.minimap);
                ui->value_set(g_panel.sliders[slider_fps_limit],
                        slider_value_of(slider_fps_limit, static_cast<float>(value.render.fps_limit)));
                g_combo_state[combo_model_detail] = std::clamp(value.render.model_detail,
                        config::model_detail_min, config::model_detail_max);

                //窗口
                ui->checked_set(g_panel.checks[check_fullscreen], value.window.fullscreen);
                g_combo_state[combo_resolution] = std::clamp(value.window.resolution_index,
                        0, config::resolution_count - 1);
                ui->value_set(g_panel.sliders[slider_view_zoom],
                        slider_value_of(slider_view_zoom, value.window.view_zoom));

                //成长
                ui->value_set(g_panel.sliders[slider_xp_gain],
                        slider_value_of(slider_xp_gain, value.progression.xp_gain_mul));
                ui->value_set(g_panel.sliders[slider_xp_need_scale],
                        slider_value_of(slider_xp_need_scale, value.progression.xp_need_scale));
                ui->value_set(g_panel.sliders[slider_pickup_radius],
                        slider_value_of(slider_pickup_radius, value.progression.pickup_radius_mul));
                ui->value_set(g_panel.sliders[slider_boss_interval],
                        slider_value_of(slider_boss_interval,
                                static_cast<float>(value.progression.boss_wave_interval)));
        }

        //更新滑动条标签文本（名称 + 当前值）
        void update_labels(SilverEngine::Ui_Context* ui)
        {
                const config::settings current = config::get();
                const float values[slider_count] = {
                        current.difficulty.spawn_rate_base,
                        current.difficulty.spawn_rate_growth,
                        current.difficulty.elite_chance,
                        static_cast<float>(current.difficulty.enemy_cap),
                        current.window.view_zoom,
                        static_cast<float>(current.render.fps_limit),
                        current.combat.player_speed,
                        static_cast<float>(current.combat.player_hp),
                        current.combat.weapon_cooldown,
                        static_cast<float>(current.combat.weapon_damage),
                        current.progression.xp_gain_mul,
                        current.progression.xp_need_scale,
                        current.progression.pickup_radius_mul,
                        static_cast<float>(current.progression.boss_wave_interval)
                };

                char line[96];
                for (int slot = 0; slot < slider_count; ++slot)
                {
                        const slider_meta& meta = slider_metas[slot];
                        std::snprintf(line, sizeof(line), "%s  %.*f", meta.name, meta.decimals,
                                static_cast<double>(values[slot]));
                        ui->text_set(g_panel.slider_labels[slot], line);
                }

                //循环按钮文本：名称 + 当前选项
                for (int slot = 0; slot < combo_count; ++slot)
                {
                        const std::vector<std::string>& items = combo_items_get(slot);
                        const std::size_t index = static_cast<std::size_t>(g_combo_state[slot]);
                        std::string content = std::string(combo_names[slot]) + "：";
                        if (index < items.size())
                                content += items[index];
                        ui->label_set(g_panel.combo_buttons[slot], content);
                }
        }

        //按面板原点与缩放更新全部控件矩形与字号
        void layout_apply(SilverEngine::Ui_Context* ui, float origin_x, float origin_y, float scale)
        {
                //设计单位矩形 → 像素矩形
                auto rect = [&](float x, float y, float width, float height) -> SilverEngine::Ui_Rect
                {
                        return SilverEngine::Ui_Rect{ origin_x + x * scale, origin_y + y * scale,
                                width * scale, height * scale };
                };

                //整屏压暗铺满窗口
                ui->rect_set(g_panel.mask, SilverEngine::Ui_Rect{ 0.0f, 0.0f,
                        static_cast<float>(render_ctx::width()),
                        static_cast<float>(render_ctx::height()) });
                //面板
                ui->rect_set(g_panel.panel, rect(0.0f, 0.0f, panel_width, panel_height));
                ui->corner_radius_set(g_panel.panel, 10.0f * scale);
                ui->border_set(g_panel.panel, 1.0f * scale, ui_color(palette::ui_border));
                //标题
                ui->rect_set(g_panel.title, rect(16.0f, 10.0f, 300.0f, 30.0f));
                ui->text_font_set(g_panel.title, render_ctx::ui_font_pixel(title_size * scale));

                //分组标题与标签字号
                const uint64_t group_font = render_ctx::ui_font_pixel(group_size * scale);
                const uint64_t label_font = render_ctx::ui_font_pixel(label_size * scale);

                //----- 第一列：难度 / 窗口 -----
                const float col0 = column_x[0];
                //分组标题
                const float group_y[5] = { 44.0f, 242.0f, 44.0f, 286.0f, 44.0f };
                for (int index = 0; index < 5; ++index)
                {
                        const float x = (index < 2) ? column_x[0] : (index < 4 ? column_x[1] : column_x[2]);
                        ui->rect_set(g_panel.groups[index], rect(x, group_y[index], 200.0f, 22.0f));
                        ui->text_font_set(g_panel.groups[index], group_font);
                }

                //滑动条布局：标签在上、控件在下
                auto place_slider = [&](int slot, float x, float y)
                {
                        ui->rect_set(g_panel.slider_labels[slot], rect(x, y, widget_width, 18.0f));
                        ui->text_font_set(g_panel.slider_labels[slot], label_font);
                        ui->rect_set(g_panel.sliders[slot],
                                rect(x, y + 18.0f, widget_width, control_height));
                };

                //难度四项
                for (int index = 0; index < 4; ++index)
                        place_slider(slider_spawn_rate + index, col0, 66.0f + row_step * static_cast<float>(index));

                //窗口：全屏 / 分辨率 / 视野缩放 / 帧率上限
                ui->rect_set(g_panel.checks[check_fullscreen], rect(col0, 266.0f, widget_width, 24.0f));
                ui->text_font_set(g_panel.checks[check_fullscreen], label_font);
                ui->rect_set(g_panel.combo_buttons[combo_resolution],
                        rect(col0, 302.0f, widget_width, 24.0f));
                ui->text_font_set(g_panel.combo_buttons[combo_resolution], label_font);
                ui->corner_radius_set(g_panel.combo_buttons[combo_resolution], 4.0f * scale);
                place_slider(slider_view_zoom, col0, 352.0f);
                place_slider(slider_fps_limit, col0, 396.0f);

                //----- 第二列：战斗 / 成长 -----
                const float col1 = column_x[1];
                for (int index = 0; index < 4; ++index)
                        place_slider(slider_player_speed + index, col1, 66.0f + row_step * static_cast<float>(index));
                //瞄准模式
                ui->rect_set(g_panel.combo_buttons[combo_aim_mode],
                        rect(col1, 242.0f, widget_width, 24.0f));
                ui->text_font_set(g_panel.combo_buttons[combo_aim_mode], label_font);
                ui->corner_radius_set(g_panel.combo_buttons[combo_aim_mode], 4.0f * scale);
                //成长四项
                for (int index = 0; index < 4; ++index)
                        place_slider(slider_xp_gain + index, col1, 308.0f + row_step * static_cast<float>(index));

                //----- 第三列：渲染 -----
                const float col2 = column_x[2];
                for (int index = 0; index < 7; ++index)
                {
                        ui->rect_set(g_panel.checks[check_screen_shake + index],
                                rect(col2, 66.0f + 40.0f * static_cast<float>(index), widget_width, 24.0f));
                        ui->text_font_set(g_panel.checks[check_screen_shake + index], label_font);
                }
                //模型细节
                ui->rect_set(g_panel.combo_buttons[combo_model_detail],
                        rect(col2, 346.0f, widget_width, 24.0f));
                ui->text_font_set(g_panel.combo_buttons[combo_model_detail], label_font);
                ui->corner_radius_set(g_panel.combo_buttons[combo_model_detail], 4.0f * scale);

                //----- 底部按钮与提示 -----
                const float button_font_size = 15.0f;
                for (int index = 0; index < button_count; ++index)
                {
                        ui->rect_set(g_panel.buttons[index],
                                rect(16.0f + 258.0f * static_cast<float>(index), 500.0f,
                                        button_width, button_height));
                        ui->text_font_set(g_panel.buttons[index],
                                render_ctx::ui_font_pixel(button_font_size * scale));
                        ui->corner_radius_set(g_panel.buttons[index], 6.0f * scale);
                        ui->border_set(g_panel.buttons[index], 1.0f * scale, ui_color(palette::ui_border));
                }
                ui->rect_set(g_panel.hint, rect(16.0f, 548.0f, 900.0f, 20.0f));
                ui->text_font_set(g_panel.hint, render_ctx::ui_font_pixel(13.0f * scale));

                //标题与提示的矩形同样按缩放
                ui->rect_set(g_panel.title, rect(16.0f, 10.0f, 300.0f, 30.0f));
                ui->rect_set(g_panel.hint, rect(16.0f, 548.0f, 900.0f, 20.0f));
        }

        //按可见性批量设置句柄
        void visible_apply(SilverEngine::Ui_Context* ui, bool visible)
        {
                const SilverEngine::Ui_Handle fixed[] = { g_panel.mask, g_panel.panel, g_panel.title,
                        g_panel.hint };
                for (const SilverEngine::Ui_Handle handle : fixed)
                        ui->visible_set(handle, visible);
                for (const SilverEngine::Ui_Handle handle : g_panel.groups)
                        ui->visible_set(handle, visible);
                for (const SilverEngine::Ui_Handle handle : g_panel.slider_labels)
                        ui->visible_set(handle, visible);
                for (const SilverEngine::Ui_Handle handle : g_panel.sliders)
                        ui->visible_set(handle, visible);
                for (const SilverEngine::Ui_Handle handle : g_panel.checks)
                        ui->visible_set(handle, visible);
                for (const SilverEngine::Ui_Handle handle : g_panel.combo_buttons)
                        ui->visible_set(handle, visible);
                for (const SilverEngine::Ui_Handle handle : g_panel.buttons)
                        ui->visible_set(handle, visible);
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

//构建常驻控件（幂等）
void Settings_Panel::build(void)
{
        //已构建或上下文缺失则忽略
        if (g_panel.built)
                return;
        SilverEngine::Ui_Context* ui = render_ctx::ui_context();
        if (ui == nullptr)
                return;

        const SilverEngine::Ui_Handle root = ui->root_get();

        //整屏压暗
        g_panel.mask = ui->panel_create(root, SilverEngine::Ui_Rect{}, ui_color(palette::ui_dim));
        //主面板
        g_panel.panel = ui->panel_create(root, SilverEngine::Ui_Rect{}, ui_color(palette::ui_window));
        //面板标题
        g_panel.title = ui->label_create(root, SilverEngine::Ui_Rect{}, text::settings_title,
                ui_color(palette::ui_title));

        //分组标题（难度 / 窗口 / 战斗 / 成长 / 渲染）
        const char* const group_names[5] = { text::settings_group_difficulty,
                text::settings_group_window, text::settings_group_combat,
                text::settings_group_growth, text::settings_group_render };
        for (int index = 0; index < 5; ++index)
                g_panel.groups[index] = ui->label_create(root, SilverEngine::Ui_Rect{},
                        group_names[index], ui_color(palette::ui_group));

        //滑动条与其标签
        for (int slot = 0; slot < slider_count; ++slot)
        {
                g_panel.slider_labels[slot] = ui->label_create(root, SilverEngine::Ui_Rect{},
                        slider_metas[slot].name, ui_color(palette::ui_text));
                g_panel.sliders[slot] = ui->slider_create(root, SilverEngine::Ui_Rect{}, 0.0f);
                ui->corner_radius_set(g_panel.sliders[slot], 4.0f);
        }

        //复选框
        for (int slot = 0; slot < check_count; ++slot)
        {
                g_panel.checks[slot] = ui->checkbox_create(root, SilverEngine::Ui_Rect{},
                        check_names[slot], false);
        }

        //循环按钮（原生下拉的展开列表会被控件自身矩形裁剪）
        for (int slot = 0; slot < combo_count; ++slot)
        {
                g_panel.combo_buttons[slot] = ui->button_create(root,
                        SilverEngine::Ui_Rect{}, combo_names[slot]);
                ui->role_set(g_panel.combo_buttons[slot], SilverEngine::Ui_Role::Custom);
                ui->color_set(g_panel.combo_buttons[slot], ui_color(palette::ui_button));
        }

        //底部按钮
        const char* const button_names[button_count] = { text::settings_btn_default,
                text::settings_btn_resume, text::settings_btn_menu, text::settings_btn_quit };
        for (int index = 0; index < button_count; ++index)
        {
                g_panel.buttons[index] = ui->button_create(root, SilverEngine::Ui_Rect{},
                        button_names[index]);
                //自定义角色：由节点颜色决定底色，悬停提亮 / 按下加深
                ui->role_set(g_panel.buttons[index], SilverEngine::Ui_Role::Custom);
                ui->color_set(g_panel.buttons[index], ui_color(palette::ui_button));
        }

        //底部提示
        g_panel.hint = ui->label_create(root, SilverEngine::Ui_Rect{}, text::settings_hint,
                ui_color(palette::ui_hint));

        //按当前设置初始化控件状态
        write_widgets(ui, config::get());
        update_labels(ui);

        //初始全部隐藏
        visible_apply(ui, false);
        g_panel.built = true;
}

//同步浮层显隐
void Settings_Panel::set_visible(bool visible)
{
        //未构建或上下文缺失则忽略
        if (!g_panel.built)
                return;
        SilverEngine::Ui_Context* ui = render_ctx::ui_context();
        if (ui == nullptr)
                return;
        visible_apply(ui, visible);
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

        //确保控件已构建
        build();
        SilverEngine::Ui_Context* ui = render_ctx::ui_context();
        if (ui == nullptr || !g_panel.built)
                return settings_action::none;

        //---------- 尺寸换算：设计单位 → 屏幕像素 ----------
        float scale_factor = render_ctx::scale();
        //可用区域留边距，保证窄窗口下面板完整落在屏幕内
        const float fit_w = static_cast<float>(render_ctx::width()) * 0.94f / panel_width;
        const float fit_h = static_cast<float>(render_ctx::height()) * 0.92f / panel_height;
        scale_factor = std::min(scale_factor, std::min(fit_w, fit_h));
        scale_factor = std::max(scale_factor, scale_floor);

        //面板居中
        const float origin_x = (static_cast<float>(render_ctx::width())
                - panel_width * scale_factor) * 0.5f;
        const float origin_y = (static_cast<float>(render_ctx::height())
                - panel_height * scale_factor) * 0.5f;

        //更新矩形与字号并显示
        layout_apply(ui, origin_x, origin_y, scale_factor);
        visible_apply(ui, true);

        //---------- 循环按钮：点击切到下一个选项 ----------
        for (int slot = 0; slot < combo_count; ++slot)
        {
                if (!ui->clicked_consume(g_panel.combo_buttons[slot]))
                        continue;
                const int count = static_cast<int>(combo_items_get(slot).size());
                if (count > 0)
                        g_combo_state[slot] = (g_combo_state[slot] + 1) % count;
        }

        //---------- 恢复默认 ----------
        if (ui->clicked_consume(g_panel.buttons[button_default]))
        {
                const config::settings before = config::get();
                const config::settings defaults = config::make_default();
                write_widgets(ui, defaults);
                //窗口类改动登记待办
                if (defaults.window.fullscreen != before.window.fullscreen
                        || defaults.window.resolution_index != before.window.resolution_index)
                        window_dirty = true;
                config::replace(defaults);
                config::mark_dirty();
        }
        else
        {
                //---------- 取控件状态并与当前设置比对 ----------
                const config::settings before = config::get();
                const config::settings draft = read_widgets(ui);
                if (!same_settings(draft, before))
                {
                        //窗口类改动登记待办，由调用方在帧末应用
                        if (draft.window.fullscreen != before.window.fullscreen
                                || draft.window.resolution_index != before.window.resolution_index)
                                window_dirty = true;
                        config::replace(draft);
                        config::mark_dirty();
                }
        }

        //刷新标签文本
        update_labels(ui);

        //---------- 底部按钮 ----------
        settings_action action = settings_action::none;
        if (ui->clicked_consume(g_panel.buttons[button_resume]))
                action = settings_action::resume;
        else if (ui->clicked_consume(g_panel.buttons[button_menu]))
                action = settings_action::menu;
        else if (ui->clicked_consume(g_panel.buttons[button_quit]))
                action = settings_action::quit;

        return action;
}
