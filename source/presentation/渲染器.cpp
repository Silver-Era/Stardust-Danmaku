﻿#include "渲染器.h"
#include "地形.h"
#include "特效.h"
#include "配色.h"
#include "常量表.h"
#include "界面文案.h"
#include "设置数据.h"
#include "视口.h"
#include "渲染上下文.h"

/*
渲染器实现

本次重写把表现层组织为"总装 + 分桶实例化"结构：
<1>draw_play 只做总装：相机震动 -> 背景 -> 地形 -> 贴地暗盘 -> 掉落物 -> 投射物
   -> 投射物泛光 -> 敌人 -> 玩家 -> 世界特效
<2>敌人 / 投射物 / 掉落物 / 贴地暗盘按"部件 x 常色或闪白"分桶收集变换矩阵，
   帧末统一实例化提交，替代逐实体逐部件散绘，压住同屏压力目标下的绘制调用数
<3>玩家与首领为单实体，保留逐层叠绘的华丽造型
   （玩家：地面光晕 -> 主体 -> 发光内核 -> 公转翼片 -> 瞄准尾迹 -> 顶部核心；
     首领：熔核三层 -> 晶棱 -> 双层光环 -> 双角 -> 浮游炮）
<4>HUD 保持原有信息布局（得分 / 波次 / 击杀 / 等级 / 连击 / 生命 / 经验 /
   首领血条 / 小地图 / 提示 / 伤害数字 / 帧率 / 边界告警）

主题：自然色调（天空蓝 / 草地绿 / 水色蓝；卡通暗部偏冷灰，自发光克制在 1.4 以内防过曝）
*/

using namespace Stardust_Barrage;

//========================================================================
// 一、主题配色与 HUD 尺寸
//========================================================================
namespace
{
        //圆周率
        constexpr float pi = numbers::pi_v<float>;

        //---------- 通用 ----------
        //受击闪白色（全兵种共用）
        constexpr Color color_flash = palette::enemy_flash;

        //---------- 敌族配色（按色相区分兵种，不做统一暖色处理） ----------
        constexpr Color color_normal = palette::enemy_normal;
        constexpr Color color_normal_core = palette::enemy_normal_core;
        constexpr Color color_normal_band = palette::enemy_normal_band;
        constexpr Color color_elite = palette::enemy_elite;
        constexpr Color color_elite_core = palette::enemy_elite_core;
        constexpr Color color_elite_claw = palette::enemy_elite_claw;
        constexpr Color color_ranged = palette::enemy_ranged;
        constexpr Color color_ranged_core = palette::enemy_ranged_core;
        constexpr Color color_bomber = palette::enemy_bomber;
        constexpr Color color_bomber_core = palette::enemy_bomber_core;
        constexpr Color color_boss = palette::enemy_boss;
        constexpr Color color_boss_core = palette::enemy_boss_core;
        constexpr Color color_boss_edge = palette::enemy_boss_edge;
        constexpr Color color_boss_horn = palette::enemy_boss_horn;
        //精英词缀环：迅捷（黄）/ 护盾（蓝）/ 狂暴（红）
        constexpr Color color_affix_swift = palette::affix_swift;
        constexpr Color color_affix_shield = palette::affix_shield;
        constexpr Color color_affix_rage = palette::affix_rage;

        //---------- 掉落物（经验碎片 / 中经验 / 大经验） ----------
        constexpr Color color_drop_small = palette::drop_small;
        constexpr Color color_drop_medium = palette::drop_medium;
        constexpr Color color_drop_large = palette::drop_large;

        //---------- 投射物 ----------
        constexpr Color color_shot_player = palette::shot_player;
        constexpr Color color_shot_enemy = palette::shot_enemy;

        //---------- 玩家 ----------
        constexpr Color color_hero_body = palette::hero_body;
        constexpr Color color_hero_core = palette::hero_core;
        constexpr Color color_hero_aim = palette::hero_aim;

        //---------- HUD（深灰蓝底 + 淡蓝描边 + 近白文字） ----------
        constexpr Color color_panel = palette::hud_panel;
        constexpr Color color_panel_line = palette::hud_panel_line;
        constexpr Color color_accent = palette::hud_accent;
        constexpr Color color_text = palette::hud_text;
        constexpr Color color_text_dim = palette::hud_text_dim;
        constexpr Color color_bar_back = palette::hud_bar_back;
        constexpr Color color_bar_line = palette::hud_bar_line;
        constexpr Color color_hp_low = palette::hp_low;
        constexpr Color color_hp_high = palette::hp_high;
        constexpr Color color_xp = palette::xp;
        constexpr Color color_boss_hp_back = palette::boss_bar_back;
        constexpr Color color_boss_hp = palette::boss_hp;
        constexpr Color color_boss_hud_edge = palette::boss_edge;
        constexpr Color color_combo = palette::combo;
        constexpr Color color_edge_alert = palette::edge_alert;

        //---------- 小地图 ----------
        constexpr Color color_minimap_back = palette::minimap_back;
        constexpr Color color_minimap_edge = palette::minimap_edge;
        constexpr Color color_minimap_foe = palette::minimap_foe;
        constexpr Color color_minimap_elite = palette::minimap_elite;
        constexpr Color color_minimap_ranged = palette::minimap_ranged;
        constexpr Color color_minimap_bomber = palette::minimap_bomber;
        constexpr Color color_minimap_boss = palette::minimap_boss;
        constexpr Color color_minimap_drop = palette::minimap_drop;
        constexpr Color color_minimap_hero = palette::minimap_hero;

        //---------- 卡通暗部色调（material_get 的 tint 为 0~1 浮点三元组） ----------
        constexpr float tint_body[3] = { palette::tint_body[0], palette::tint_body[1], palette::tint_body[2] };
        constexpr float tint_core[3] = { palette::tint_core[0], palette::tint_core[1], palette::tint_core[2] };
        constexpr float tint_elite[3] = { palette::tint_elite[0], palette::tint_elite[1], palette::tint_elite[2] };

        //---------- HUD 尺寸（设计单位 1280x720） ----------
        constexpr float hud_margin = 12.0f;
        constexpr float hud_score_size = 22.0f;
        constexpr float hud_small_size = 16.0f;
        constexpr float hud_hp_size = 18.0f;
        constexpr float hud_combo_size = 22.0f;
        constexpr float hud_notice_gap = 24.0f;
        constexpr float hud_notice_fade = 0.6f;
        constexpr float hud_notice_size = 15.0f;
        constexpr float hud_top = 12.0f;
        constexpr float aim_segment_length = 30.0f;
}

//========================================================================
// 二、三维小件绘制辅助（匿名命名空间；全部被各绘制成员依赖）
//========================================================================
namespace
{
        //把一组（位置 / 偏航 / 俯仰 / 缩放）写入实例变换数组
        void push_transform(std::vector<float>& batch, const float position[3],
                float yaw, float pitch, const float scale[3])
        {
                float transform[16];
                render_ctx::transform_build(transform, position, yaw, pitch, 0.0f, scale);
                batch.insert(batch.end(), transform, transform + 16);
        }

        //画八面体（elongation 为竖直拉伸比；mesh 本体单位半径 1）
        void draw_octahedron(const vec2& pos, float y, float radius, float elongation,
                float spin, Color color, float emissive = 0.0f, bool additive = false)
        {
                float transform[16];
                const float position[3] = { pos.x, y, pos.y };
                const float scale[3] = { radius, radius * elongation, radius };
                render_ctx::transform_build(transform, position, spin, 0.0f, 0.0f, scale);
                render_ctx::draw(render_ctx::mesh_octahedron(),
                        render_ctx::material_get(color, additive, !additive, emissive), transform);
        }

        //画球体
        void draw_sphere(const vec2& pos, float y, float radius, Color color,
                float emissive = 0.0f, bool additive = false)
        {
                float transform[16];
                const float position[3] = { pos.x, y, pos.y };
                const float scale[3] = { radius, radius, radius };
                render_ctx::transform_build(transform, position, 0.0f, 0.0f, 0.0f, scale);
                render_ctx::draw(render_ctx::mesh_sphere(),
                        render_ctx::material_get(color, additive, !additive, emissive), transform);
        }

        //画发光球（加性、不写深度、alpha 由 strength 决定）
        void draw_glow_sphere(const vec2& pos, float y, float radius, Color color, float strength)
        {
                Color tone = color;
                tone.a = static_cast<unsigned char>(std::clamp(strength, 0.0f, 1.0f) * 255.0f);
                draw_sphere(pos, y, radius, tone, 0.0f, true);
        }

        //画圆环（torus 网格本地位于 XZ 平面，主半径 1）
        void draw_ring_at(const vec2& pos, float y, float radius, float spin, Color color,
                bool additive = true)
        {
                float transform[16];
                const float position[3] = { pos.x, y, pos.y };
                const float scale[3] = { radius, radius, radius };
                render_ctx::transform_build(transform, position, spin, 0.0f, 0.0f, scale);
                render_ctx::draw(render_ctx::mesh_torus(),
                        render_ctx::material_get(color, additive, !additive), transform);
        }

        //画地面环
        void draw_ground_ring(const vec2& pos, float radius, float spin, Color color)
        {
                draw_ring_at(pos, setting::ground_ring_height, radius, spin, color);
        }

        //画地面光斑（加性圆盘，不写深度；disc 网格本地位于 XY 平面，需俯仰 -90 度压平）
        void draw_ground_pool(const vec2& pos, float radius, Color color, float alpha)
        {
                float transform[16];
                const float position[3] = { pos.x, setting::ground_ring_height, pos.y };
                const float scale[3] = { radius, radius, 1.0f };
                render_ctx::transform_build(transform, position, 0.0f, -pi * 0.5f, 0.0f, scale);
                render_ctx::draw(render_ctx::mesh_disc(), render_ctx::material_get(
                        Color{ color.r, color.g, color.b, static_cast<unsigned char>(alpha) },
                        true, false), transform);
        }

        //画方向线段（细长立方体；起点、朝向、长度给定，用于触肢 / 瞄准线）
        void draw_segment_dir(const vec2& pos, float y, float dx, float dz,
                float length, float width, Color color, bool additive = false)
        {
                float transform[16];
                const float position[3] = { pos.x + dx * length * 0.5f, y,
                        pos.y + dz * length * 0.5f };
                const float scale[3] = { width, width, length };
                render_ctx::transform_build(transform, position, std::atan2(dx, dz), 0.0f, 0.0f, scale);
                render_ctx::draw(render_ctx::mesh_cube(),
                        render_ctx::material_get(color, additive, !additive), transform);
        }

        //画方向圆锥（cone 网格尖朝 +Y，经俯仰 90 度转为水平指向）
        void draw_cone_dir(const vec2& origin, float y, float dir_x, float dir_z,
                float length, float base_radius, Color color, float emissive = 0.0f,
                bool additive = false)
        {
                const float center_x = origin.x + dir_x * length * 0.5f;
                const float center_z = origin.y + dir_z * length * 0.5f;

                float transform[16];
                const float position[3] = { center_x, y, center_z };
                const float scale[3] = { base_radius, length, base_radius };
                render_ctx::transform_build(transform, position,
                        std::atan2(dir_x, dir_z), pi * 0.5f, 0.0f, scale);
                render_ctx::draw(render_ctx::mesh_cone(),
                        render_ctx::material_get(color, additive, !additive, emissive), transform);
        }

        //往实例批次追加一个方向圆锥（与 draw_cone_dir 同款几何，供精英护甲锥等批量收集）
        void push_cone_dir(std::vector<float>& batch, const vec2& origin, float y,
                float dir_x, float dir_z, float length, float base_radius)
        {
                const float position[3] = { origin.x + dir_x * length * 0.5f, y,
                        origin.y + dir_z * length * 0.5f };
                const float scale[3] = { base_radius, length, base_radius };
                push_transform(batch, position, std::atan2(dir_x, dir_z), pi * 0.5f, scale);
        }

        //敌族本色（按类型）
        Color enemy_body_tone(const enemy& foe)
        {
                if (foe.kind == enemy_kind::elite)
                        return color_elite;
                if (foe.kind == enemy_kind::boss)
                        return color_boss;
                if (foe.kind == enemy_kind::ranged)
                        return color_ranged;
                if (foe.kind == enemy_kind::bomber)
                        return color_bomber;
                return color_normal;
        }

        //敌族核色（按类型）
        Color enemy_core_tone(const enemy& foe)
        {
                if (foe.kind == enemy_kind::elite)
                        return color_elite_core;
                if (foe.kind == enemy_kind::boss)
                        return color_boss_core;
                if (foe.kind == enemy_kind::ranged)
                        return color_ranged_core;
                if (foe.kind == enemy_kind::bomber)
                        return color_bomber_core;
                return color_normal_core;
        }

        //敌族绘制中心高度（按类型取常量表）
        float enemy_height_of(const enemy& foe)
        {
                if (foe.kind == enemy_kind::elite)
                        return setting::elite_render_height;
                if (foe.kind == enemy_kind::boss)
                        return setting::boss_render_height;
                if (foe.kind == enemy_kind::ranged)
                        return setting::ranged_render_height;
                if (foe.kind == enemy_kind::bomber)
                        return setting::bomber_render_height;
                return setting::enemy_render_height;
        }
}

//========================================================================
// 三、生命周期
//========================================================================

//构造：注入事件总线（特效节点在成员 effects 内完成订阅）
Renderer::Renderer(engine::Event_Broker& broker)
        : effects(broker)
{
}

//推进动画与特效
void Renderer::advance(float dt)
{
        effects.advance(dt);
}

//重置运行态
void Renderer::reset(void)
{
        effects.reset();
        terrain.regenerate();
}

//========================================================================
// 四、掉落物（按三类分桶实例化：八面体本体 + 贴地光斑）
//========================================================================

//绘制掉落物
void Renderer::draw_drops(std::span<drop> list) const
{
        const float now = effects.time();
        const vec2& focus = view::focus();
        const float vis_x = view::visible_half_width() + 30.0f;
        const float vis_y = view::visible_half_height() + 30.0f;

        //小 / 中 / 大三类各一桶本体 + 一桶光斑
        std::array<std::vector<float>, 3> body_batches;
        std::array<std::vector<float>, 3> pool_batches;
        for (int slot = 0; slot < 3; ++slot)
        {
                body_batches[slot].reserve(list.size() * 16u / 3u + 16u);
                pool_batches[slot].reserve(list.size() * 16u / 3u + 16u);
        }

        for (drop& item : list)
        {
                //视野外掉落物跳过
                if (item.pos.x < focus.x - vis_x || item.pos.x > focus.x + vis_x
                        || item.pos.y < focus.y - vis_y || item.pos.y > focus.y + vis_y)
                        continue;

                //类别槽位（小 0 / 中 1 / 大 2）
                const int slot = (item.kind == drop_kind::medium) ? 1
                        : ((item.kind == drop_kind::large) ? 2 : 0);

                //本体：悬浮缓转的竖长八面体，高度带呼吸浮动
                const float bob = std::sin(now * setting::drop_float_speed
                        + item.pos.x * 0.05f + item.pos.y * 0.03f) * setting::drop_float_amp;
                const float radius = item.radius * setting::drop_octa_radius_scale;
                const float body_position[3] = {
                        item.pos.x, setting::drop_render_height + bob + radius, item.pos.y };
                const float body_scale[3] = { radius, radius * setting::drop_octa_height_scale, radius };
                push_transform(body_batches[slot], body_position, item.spin + now * 0.9f,
                        0.0f, body_scale);

                //贴地光斑
                const float pool_position[3] = { item.pos.x, setting::ground_ring_height, item.pos.y };
                const float pool_scale[3] = { item.radius * 1.8f, item.radius * 1.8f, 1.0f };
                push_transform(pool_batches[slot], pool_position, 0.0f, -pi * 0.5f, pool_scale);
        }

        //本体三批（微发光 0.7，卡通暗部暖棕）
        const Color body_tone[3] = { color_drop_small, color_drop_medium, color_drop_large };
        const engine::Mesh_Handle octahedron_mesh = render_ctx::mesh_octahedron();
        for (int slot = 0; slot < 3; ++slot)
        {
                const uint32_t count = static_cast<uint32_t>(body_batches[slot].size() / 16u);
                if (count == 0)
                        continue;
                render_ctx::draw_instanced(octahedron_mesh, render_ctx::material_get(
                        body_tone[slot], false, true, 0.7f, false, true, 3.0f, 0.4f, 0.0f,
                        tint_core), body_batches[slot].data(), count);
        }

        //光斑三批（加性、不写深度）
        const engine::Mesh_Handle disc_mesh = render_ctx::mesh_disc();
        for (int slot = 0; slot < 3; ++slot)
        {
                const uint32_t count = static_cast<uint32_t>(pool_batches[slot].size() / 16u);
                if (count == 0)
                        continue;
                render_ctx::draw_instanced(disc_mesh, render_ctx::material_get(
                        Color{ body_tone[slot].r, body_tone[slot].g, body_tone[slot].b, 60 },
                        true, false), pool_batches[slot].data(), count);
        }
}

//========================================================================
// 五、投射物（本体按"归属"两桶实例化；加法光晕与拖尾由特效层负责）
//========================================================================

//绘制投射物
void Renderer::draw_projectiles(std::span<projectile> list) const
{
        const float now = effects.time();
        const vec2& focus = view::focus();
        const float vis_x = view::visible_half_width() + 40.0f;
        const float vis_y = view::visible_half_height() + 40.0f;

        //玩家 / 敌方各一桶
        std::array<std::vector<float>, 2> body_batches;
        for (auto& batch : body_batches)
                batch.reserve(list.size() * 16u / 2u + 16u);

        for (projectile& shot : list)
        {
                //视野外投射物跳过
                if (shot.pos.x < focus.x - vis_x || shot.pos.x > focus.x + vis_x
                        || shot.pos.y < focus.y - vis_y || shot.pos.y > focus.y + vis_y)
                        continue;

                //归属槽位（0 玩家 / 1 敌方）
                const int slot = (shot.owner == bullet_owner::player) ? 0 : 1;

                //发光八面体本体（缓慢自转，竖长比例）
                const float position[3] = {
                        shot.pos.x, setting::projectile_render_height, shot.pos.y };
                const float scale[3] = { shot.radius, shot.radius * 1.35f, shot.radius };
                push_transform(body_batches[slot], position, now * 3.0f, 0.0f, scale);
        }

        //两批本体（玩家弹更亮，自发光克制在 1.5 以内防过曝）
        const Color tone[2] = { color_shot_player, color_shot_enemy };
        constexpr float emissive[2] = { 1.4f, 1.2f };
        const engine::Mesh_Handle octahedron_mesh = render_ctx::mesh_octahedron();
        for (int slot = 0; slot < 2; ++slot)
        {
                const uint32_t count = static_cast<uint32_t>(body_batches[slot].size() / 16u);
                if (count == 0)
                        continue;
                render_ctx::draw_instanced(octahedron_mesh,
                        render_ctx::material_get(tone[slot], false, true, emissive[slot]),
                        body_batches[slot].data(), count);
        }
}

//========================================================================
// 六、首领（熔核 + 晶棱 + 双层光环 + 双角 + 浮游炮；单实体叠绘）
//========================================================================

//绘制首领敌人
void Renderer::draw_boss_foe(const enemy& boss, float now) const
{
        const float radius = boss.radius;
        const float body_y = setting::boss_render_height;
        const vec2 pos = boss.pos;
        const float spin = now * 0.8f;
        //受击闪白
        const bool flash = boss.flash > 0.0f;
        const Color body = flash ? color_flash : color_boss;
        const Color core = flash ? color_flash : color_boss_core;

        //---------- 地面光晕与大环 ----------
        draw_ground_pool(pos, radius * 2.0f, body, 26.0f);
        draw_ground_pool(pos, radius * 1.3f, core, 40.0f);
        draw_ground_ring(pos, radius * 1.35f, spin * 0.9f,
                Color{ body.r, body.g, body.b, 110 });

        //---------- 熔核三层：外 -> 内逐层缩小、反向自转、亮度递增 ----------
        const float core_r = radius * setting::boss_core_radius_scale;
        draw_octahedron(pos, body_y, core_r, setting::boss_core_elongation,
                spin * 0.8f, body, 0.45f, false);
        draw_octahedron(pos, body_y + radius * 0.02f, core_r * setting::boss_core_layer_scale,
                setting::boss_core_elongation, -spin * 1.1f, core, 0.50f, false);
        draw_octahedron(pos, body_y + radius * 0.05f,
                core_r * setting::boss_core_layer_scale * setting::boss_core_layer_scale,
                setting::boss_core_elongation, spin * 1.2f, color_boss_edge, 0.55f, false);

        //熔核发光体（加性小球，只做柔和高光，避免整团过曝）
        draw_glow_sphere(pos, body_y + radius * 0.05f, radius * 1.1f, color_boss_core, 0.12f);

        //---------- 晶棱：绕核均布的外指圆锥 ----------
        for (int i = 0; i < setting::boss_lattice_count; i++)
        {
                const float angle = spin * 0.45f + static_cast<float>(i) * pi * 2.0f
                        / static_cast<float>(setting::boss_lattice_count);
                const float dir_x = std::cos(angle);
                const float dir_z = std::sin(angle);
                const vec2 start{ pos.x + dir_x * radius * 0.6f, pos.y + dir_z * radius * 0.6f };
                draw_cone_dir(start, body_y + radius * 0.35f, dir_x, dir_z,
                        radius * 0.9f, radius * 0.18f, color_boss_edge, 0.45f, false);
        }

        //---------- 双层光环（三层圆环：内 / 中 / 外，高度与转速交错） ----------
        for (int i = 0; i < setting::boss_halo_count; i++)
        {
                const float tier = static_cast<float>(i);
                const float ring_radius = radius * setting::boss_halo_radius_scale
                        * (1.0f + tier * 0.36f);
                const unsigned char alpha = static_cast<unsigned char>(130 - i * 30);
                const float ring_spin = ((i % 2) == 0) ? spin * (0.9f + tier * 0.4f)
                        : -spin * (0.9f + tier * 0.4f);
                draw_ring_at(pos, body_y + radius * (0.55f + tier * 0.40f), ring_radius,
                        ring_spin, Color{ body.r, body.g, body.b, alpha });
        }

        //---------- 双角 ----------
        for (int i = 0; i < setting::boss_horn_count; i++)
        {
                const float sign = (i == 0) ? 1.0f : -1.0f;
                draw_cone_dir(pos, body_y + radius * 0.98f, sign, 0.0f,
                        radius * 0.55f, radius * 0.16f, color_boss_horn, 0.45f, false);
        }

        //---------- 浮游炮四门：绕体公转 + 自旋的小八面体炮座 ----------
        for (int i = 0; i < 4; i++)
        {
                const float orbit = now * 1.3f + static_cast<float>(i) * pi * 0.5f;
                const vec2 drone{ pos.x + std::cos(orbit) * radius * 1.7f,
                        pos.y + std::sin(orbit) * radius * 1.7f };
                const float drone_y = body_y * 0.92f;

                draw_ground_pool(drone, radius * 0.3f, body, 24.0f);
                draw_octahedron(drone, drone_y, radius * 0.16f, 1.35f, -now * 2.4f,
                        color_boss_edge, 0.55f, false);
        }
}

//========================================================================
// 七、敌人（普通 / 射手 / 自爆 / 精英分部件实例化；首领转独立叠绘）
//========================================================================

//绘制敌人
void Renderer::draw_enemies(const frame_view& view) const
{
        const float now = effects.time();
        const vec2& focus = view::focus();
        const int detail = std::clamp(config::get().render.model_detail, 0,
                setting::model_detail_levels - 1);
        const float spin = now;

        //---------- 批次容器（常色 / 闪白成对；索引 0 常色、1 闪白） ----------
        using batch_pair = std::array<std::vector<float>, 2>;

        //普通小兵：本体球 / 大眼核 / 内层八面体 / 环带 / 触角 / 地面环
        batch_pair normal_body, normal_eye, normal_core, normal_antenna, normal_ring;
        std::vector<float> normal_band;
        //射手：柱体 / 外炮管 / 内炮管 / 扫描环 / 核心球 / 地面环
        batch_pair ranged_body, ranged_barrel_out, ranged_scan, ranged_core, ranged_ring;
        std::vector<float> ranged_barrel_in;
        //自爆兵：本体八面体 / 脉动核心 / 稳定翼 / 警示环 / 地面环
        batch_pair bomber_body, bomber_core, bomber_fin, bomber_ring;
        std::vector<float> bomber_warn;
        //精英：核心八面体 / 护甲锥群（角 + 冠刺 + 爪 + 裙刺）/ 核心环带 / 词缀环（三类各一批）
        batch_pair elite_core, elite_band;
        std::vector<float> elite_claw;
        std::array<std::vector<float>, 3> elite_affix;

        //预留容量（按同屏压力目标估算）
        const size_t total = view.enemies.size();
        for (auto* pair : { &normal_body, &normal_eye, &normal_core, &normal_ring,
                &ranged_body, &ranged_core, &bomber_body, &bomber_core, &elite_core })
        {
                (*pair)[0].reserve(total * 16u / 2u + 16u);
                (*pair)[1].reserve(64u * 16u);
        }

        for (enemy& foe : view.enemies)
        {
                //剔除视野外敌人
                const float vis_x = view::visible_half_width() + foe.radius + 40.0f;
                const float vis_y = view::visible_half_height() + foe.radius + 40.0f;
                if (foe.pos.x < focus.x - vis_x || foe.pos.x > focus.x + vis_x
                        || foe.pos.y < focus.y - vis_y || foe.pos.y > focus.y + vis_y)
                        continue;

                //首领：点光源 1 号跟随 + 独立叠绘
                if (foe.kind == enemy_kind::boss)
                {
                        render_ctx::point_light_update(1, foe.pos.x,
                                setting::boss_render_height * 1.2f, foe.pos.y);
                        draw_ground_pool(foe.pos, foe.radius * 2.4f, color_boss, 24.0f);
                        draw_boss_foe(foe, now);
                        continue;
                }

                //常色 / 闪白槽位
                const int state = (foe.flash > 0.0f) ? 1 : 0;
                const float radius = foe.radius;
                const float body_y = enemy_height_of(foe);
                const vec2 pos = foe.pos;

                //地面环（各兵种通用）
                auto push_ground_ring = [&pos, spin](batch_pair& batch, int state, float ring_radius)
                {
                        const float position[3] = { pos.x, setting::ground_ring_height, pos.y };
                        const float scale[3] = { ring_radius, ring_radius, ring_radius };
                        push_transform(batch[state], position, spin, 0.0f, scale);
                };

                if (foe.kind == enemy_kind::ranged)
                {
                        //---------- 射手：柱体 + 双炮管 + 扫描环 + 核心 ----------
                        const float body_position[3] = { pos.x, body_y, pos.y };
                        const float body_scale[3] = { radius, radius * 0.9f, radius };
                        push_transform(ranged_body[state], body_position, 0.0f, 0.0f, body_scale);

                        //双炮管：沿瞄准方向左右排布的方向圆锥
                        float aim = 0.0f;
                        if (view.hero != nullptr)
                        {
                                const vec2 to_hero = view.hero->pos - pos;
                                if (to_hero.length() > 1e-3f)
                                        aim = std::atan2(to_hero.y, to_hero.x);
                        }
                        const float dir_x = std::cos(aim);
                        const float dir_z = std::sin(aim);
                        const float perp_x = -dir_z;
                        const float perp_z = dir_x;
                        for (int side = 0; side < 2; side++)
                        {
                                const float side_sign = (side == 0) ? -1.0f : 1.0f;
                                const vec2 base{ pos.x + perp_x * side_sign * radius * 0.35f,
                                        pos.y + perp_z * side_sign * radius * 0.35f };
                                //外炮管（本色）
                                push_cone_dir(ranged_barrel_out[state], base,
                                        body_y + radius * 0.35f, dir_x, dir_z,
                                        radius * 1.4f, radius * 0.28f);
                                //内炮管（核色）
                                push_cone_dir(ranged_barrel_in, base,
                                        body_y + radius * 0.35f, dir_x, dir_z,
                                        radius * 0.85f, radius * 0.16f);
                        }

                        //扫描环（本体高度处缓转小环）
                        {
                                const float position[3] = { pos.x, body_y + radius * 0.15f, pos.y };
                                const float scale[3] = { radius * 0.85f, radius * 0.85f, radius * 0.85f };
                                push_transform(ranged_scan[state], position, spin * 2.6f, 0.0f, scale);
                        }

                        //核心球
                        {
                                const float position[3] = { pos.x, body_y, pos.y };
                                const float scale[3] = { radius * 0.5f, radius * 0.5f, radius * 0.5f };
                                push_transform(ranged_core[state], position, 0.0f, 0.0f, scale);
                        }

                        push_ground_ring(ranged_ring, state, radius * 1.2f);
                }
                else if (foe.kind == enemy_kind::bomber)
                {
                        //---------- 自爆兵：本体 + 脉动核心 + 三片稳定翼 + 警示环 ----------
                        //全批同步脉动（实例化共享材质，脉动相位统一）
                        const float pulse = 0.72f + 0.28f * std::sin(spin * 7.0f);

                        //本体八面体（缓转，竖长比例）
                        {
                                const float position[3] = { pos.x, body_y, pos.y };
                                const float scale[3] = { radius * 0.95f,
                                        radius * 0.95f * setting::bomber_body_elongation,
                                        radius * 0.95f };
                                push_transform(bomber_body[state], position, spin * 0.8f, 0.0f, scale);
                        }

                        //脉动核心（随脉动涨缩）
                        {
                                const float core_radius = radius * 0.42f * (0.85f + 0.3f * pulse);
                                const float position[3] = { pos.x, body_y, pos.y };
                                const float scale[3] = { core_radius, core_radius, core_radius };
                                push_transform(bomber_core[state], position, 0.0f, 0.0f, scale);
                        }

                        //三片稳定翼（120 度分布，绕体缓转的外指圆锥）
                        for (int i = 0; i < 3; i++)
                        {
                                const float yaw = spin * 1.2f + static_cast<float>(i) * pi * 2.0f / 3.0f;
                                const float dir_x = std::cos(yaw);
                                const float dir_z = std::sin(yaw);
                                push_cone_dir(bomber_fin[state],
                                        vec2{ pos.x + dir_x * radius * 0.9f,
                                                pos.y + dir_z * radius * 0.9f },
                                        body_y, dir_x, dir_z, radius * 0.6f, radius * 0.20f);
                        }

                        //警示环（随脉动涨缩的本体高度环）
                        {
                                const float ring_radius = radius * (1.05f + 0.15f * pulse);
                                const float position[3] = { pos.x, body_y + radius * 0.1f, pos.y };
                                const float scale[3] = { ring_radius, ring_radius, ring_radius };
                                push_transform(bomber_warn, position, spin * 3.1f, 0.0f, scale);
                        }

                        push_ground_ring(bomber_ring, state, radius * 1.3f);
                }
                else if (foe.kind == enemy_kind::elite)
                {
                        //---------- 精英：竖长核心 + 护甲锥群 + 核心环带 + 词缀光环 ----------
                        const float core_radius = radius * setting::elite_core_radius_scale;
                        const float core_tip = core_radius * setting::elite_core_elongation;

                        //核心八面体（缓转，竖长比例）
                        {
                                const float position[3] = { pos.x, body_y, pos.y };
                                const float scale[3] = { core_radius, core_tip, core_radius };
                                push_transform(elite_core[state], position, spin * 0.6f, 0.0f, scale);
                        }

                        //护甲锥群：双角 / 三冠刺 / 三爪 / 七裙刺（同 mesh 同材质，并入一批）
                        const float base_spin = spin * 0.5f;
                        //双角（顶部水平外指）
                        for (int i = 0; i < setting::elite_horn_count; i++)
                        {
                                const float yaw = base_spin + static_cast<float>(i) * pi;
                                const float dir_x = std::cos(yaw);
                                const float dir_z = std::sin(yaw);
                                push_cone_dir(elite_claw,
                                        vec2{ pos.x + dir_x * radius * 0.55f,
                                                pos.y + dir_z * radius * 0.55f },
                                        body_y + core_tip * 0.9f, dir_x, dir_z,
                                        radius * 0.38f, radius * 0.16f);
                        }
                        //三冠刺（顶部稍低，120 度分布）
                        for (int i = 0; i < setting::elite_crown_spike_count; i++)
                        {
                                const float yaw = base_spin + static_cast<float>(i) * pi * 2.0f
                                        / static_cast<float>(setting::elite_crown_spike_count);
                                const float dir_x = std::cos(yaw);
                                const float dir_z = std::sin(yaw);
                                push_cone_dir(elite_claw,
                                        vec2{ pos.x + dir_x * radius * 0.35f,
                                                pos.y + dir_z * radius * 0.35f },
                                        body_y + core_tip * 0.7f, dir_x, dir_z,
                                        radius * 0.30f, radius * 0.12f);
                        }
                        //三爪（腰部外指长锥）
                        for (int i = 0; i < setting::elite_claw_count; i++)
                        {
                                const float yaw = base_spin + static_cast<float>(i) * pi * 2.0f
                                        / static_cast<float>(setting::elite_claw_count);
                                const float dir_x = std::cos(yaw);
                                const float dir_z = std::sin(yaw);
                                push_cone_dir(elite_claw,
                                        vec2{ pos.x + dir_x * radius * 0.95f,
                                                pos.y + dir_z * radius * 0.95f },
                                        body_y + radius * 0.05f, dir_x, dir_z,
                                        radius * 0.45f, radius * 0.22f);
                        }
                        //七裙刺（下摆均布短锥）
                        for (int i = 0; i < setting::elite_skirt_spike_count; i++)
                        {
                                const float yaw = -base_spin + static_cast<float>(i) * pi * 2.0f
                                        / static_cast<float>(setting::elite_skirt_spike_count);
                                const float dir_x = std::cos(yaw);
                                const float dir_z = std::sin(yaw);
                                push_cone_dir(elite_claw,
                                        vec2{ pos.x + dir_x * radius * 0.7f,
                                                pos.y + dir_z * radius * 0.7f },
                                        body_y - core_tip * 0.55f, dir_x, dir_z,
                                        radius * 0.26f, radius * 0.10f);
                        }

                        //核心环带（细节档足够时，双环反向缓转）
                        if (detail >= 1)
                        {
                                for (int i = 0; i < setting::elite_core_band_count; i++)
                                {
                                        const float tier = static_cast<float>(i);
                                        const float position[3] = { pos.x,
                                                body_y + core_tip * (i == 0 ? -0.35f : 0.35f), pos.y };
                                        const float band_radius = core_radius * (1.05f + tier * 0.2f);
                                        const float scale[3] = { band_radius, band_radius, band_radius };
                                        push_transform(elite_band[state], position,
                                                ((i % 2) == 0 ? spin : -spin) * 1.1f, 0.0f, scale);
                                }
                        }

                        //词缀光环（地面环 + 头顶环，并入对应词缀批次）
                        if (foe.affix != elite_affix::none)
                        {
                                //词缀槽位（迅捷 0 / 护盾 1 / 狂暴 2）
                                const int slot = (foe.affix == elite_affix::shield) ? 1
                                        : ((foe.affix == elite_affix::rage) ? 2 : 0);
                                {
                                        const float position[3] = { pos.x,
                                                setting::ground_ring_height, pos.y };
                                        const float scale[3] = { radius * 1.35f, radius * 1.35f,
                                                radius * 1.35f };
                                        push_transform(elite_affix[slot], position,
                                                spin * 2.4f, 0.0f, scale);
                                }
                                {
                                        const float position[3] = { pos.x,
                                                body_y + core_tip * 0.55f, pos.y };
                                        const float scale[3] = { radius * 0.85f, radius * 0.85f,
                                                radius * 0.85f };
                                        push_transform(elite_affix[slot], position,
                                                -spin * 1.7f, 0.0f, scale);
                                }
                        }
                }
                else
                {
                        //---------- 小兵：本体球 + 大眼核 + 内层八面体 + 环带 + 触角 ----------
                        //本体球
                        {
                                const float position[3] = { pos.x, body_y, pos.y };
                                const float scale[3] = { radius, radius * 1.05f, radius };
                                push_transform(normal_body[state], position, 0.0f, 0.0f, scale);
                        }

                        //大眼核（本体前上方的大眼球）
                        {
                                const float position[3] = { pos.x, body_y + radius * 0.2f, pos.y };
                                const float eye_radius = radius * 0.55f;
                                const float scale[3] = { eye_radius, eye_radius, eye_radius };
                                push_transform(normal_eye[state], position, 0.0f, 0.0f, scale);
                        }

                        //内层八面体（缓转核芯）
                        {
                                const float core_radius = radius * setting::mob_core_radius_scale;
                                const float position[3] = { pos.x, body_y, pos.y };
                                const float scale[3] = { core_radius, core_radius * 1.3f, core_radius };
                                push_transform(normal_core[state], position,
                                        spin * setting::mob_core_spin_speed, 0.0f, scale);
                        }

                        //环带（细节档 1 起）
                        if (detail >= 1)
                        {
                                const float position[3] = { pos.x, body_y - radius * 0.2f, pos.y };
                                const float scale[3] = { radius * 0.95f, radius * 0.95f,
                                        radius * 0.95f };
                                push_transform(normal_band, position, spin * 0.9f, 0.0f, scale);
                        }

                        //触角（细节档 2 起，头顶缓转小八面体）
                        if (detail >= 2)
                        {
                                const float position[3] = { pos.x, body_y + radius * 1.0f, pos.y };
                                const float scale[3] = { radius * 0.36f, radius * 0.55f,
                                        radius * 0.36f };
                                push_transform(normal_antenna[state], position, spin * 2.0f,
                                        0.0f, scale);
                        }

                        push_ground_ring(normal_ring, state, radius * 1.15f);
                }
        }

        //---------- 统一提交实例化批次 ----------
        const engine::Mesh_Handle sphere_mesh = render_ctx::mesh_sphere();
        const engine::Mesh_Handle octahedron_mesh = render_ctx::mesh_octahedron();
        const engine::Mesh_Handle torus_mesh = render_ctx::mesh_torus();
        const engine::Mesh_Handle cone_mesh = render_ctx::mesh_cone();
        const engine::Mesh_Handle cylinder_mesh = render_ctx::mesh_cylinder();

        //提交一对"常色 / 闪白"批次（同网格同材质族）
        auto submit_pair = [](engine::Mesh_Handle mesh, const batch_pair& batch,
                engine::Material_Handle normal_material, engine::Material_Handle flash_material)
        {
                const uint32_t normal_count = static_cast<uint32_t>(batch[0].size() / 16u);
                if (normal_count > 0)
                        render_ctx::draw_instanced(mesh, normal_material, batch[0].data(),
                                normal_count);
                const uint32_t flash_count = static_cast<uint32_t>(batch[1].size() / 16u);
                if (flash_count > 0)
                        render_ctx::draw_instanced(mesh, flash_material, batch[1].data(),
                                flash_count);
        };

        //闪白材质（普通 / 核心 / 精英三档卡通暗部）
        engine::Material_Handle flash_body = render_ctx::material_get(
                color_flash, false, true, 0.0f, false, true, 2.0f, 0.35f, 0.0f, tint_body);
        engine::Material_Handle flash_core = render_ctx::material_get(
                color_flash, false, true, 0.8f, false, true, 2.0f, 0.35f, 0.0f, tint_core);
        engine::Material_Handle flash_elite = render_ctx::material_get(
                color_flash, false, true, 0.0f, false, true, 3.0f, 0.4f, 0.0f, tint_elite);

        //普通小兵
        submit_pair(sphere_mesh, normal_body,
                render_ctx::material_get(color_normal, false, true, 0.0f, false, true,
                        3.0f, 0.35f, 0.0f, tint_body), flash_body);
        submit_pair(sphere_mesh, normal_eye,
                render_ctx::material_get(color_normal_core, false, true, 0.8f, false, true,
                        2.0f, 0.3f, 0.0f, tint_core), flash_core);
        submit_pair(octahedron_mesh, normal_core,
                render_ctx::material_get(color_normal_core, false, true, 0.55f, false, true,
                        2.0f, 0.3f, 0.0f, tint_core), flash_core);
        {
                const uint32_t count = static_cast<uint32_t>(normal_band.size() / 16u);
                if (count > 0)
                        render_ctx::draw_instanced(torus_mesh,
                                render_ctx::material_get(color_normal_band), normal_band.data(),
                                count);
        }
        submit_pair(octahedron_mesh, normal_antenna,
                render_ctx::material_get(color_normal_core, false, true, 0.8f), flash_core);
        submit_pair(torus_mesh, normal_ring,
                render_ctx::material_get(Color{ color_normal_core.r, color_normal_core.g,
                        color_normal_core.b, 70 }, true, false),
                render_ctx::material_get(Color{ color_flash.r, color_flash.g, color_flash.b, 70 },
                        true, false));

        //射手
        submit_pair(cylinder_mesh, ranged_body,
                render_ctx::material_get(color_ranged, false, true, 0.0f, false, true,
                        3.0f, 0.35f, 0.0f, tint_body), flash_body);
        submit_pair(cone_mesh, ranged_barrel_out,
                render_ctx::material_get(color_ranged), flash_body);
        {
                const uint32_t count = static_cast<uint32_t>(ranged_barrel_in.size() / 16u);
                if (count > 0)
                        render_ctx::draw_instanced(cone_mesh,
                                render_ctx::material_get(color_ranged_core),
                                ranged_barrel_in.data(), count);
        }
        submit_pair(torus_mesh, ranged_scan,
                render_ctx::material_get(Color{ color_ranged_core.r, color_ranged_core.g,
                        color_ranged_core.b, 160 }, true, false),
                render_ctx::material_get(Color{ color_flash.r, color_flash.g, color_flash.b, 160 },
                        true, false));
        submit_pair(sphere_mesh, ranged_core,
                render_ctx::material_get(color_ranged_core, false, true, 0.7f), flash_core);
        submit_pair(torus_mesh, ranged_ring,
                render_ctx::material_get(Color{ color_ranged_core.r, color_ranged_core.g,
                        color_ranged_core.b, 70 }, true, false),
                render_ctx::material_get(Color{ color_flash.r, color_flash.g, color_flash.b, 70 },
                        true, false));

        //自爆兵（脉动相位全批同步）
        const float pulse = 0.72f + 0.28f * std::sin(spin * 7.0f);
        submit_pair(octahedron_mesh, bomber_body,
                render_ctx::material_get(color_bomber, false, true, 0.35f, false, true,
                        3.0f, 0.4f, 0.0f, tint_body), flash_body);
        submit_pair(sphere_mesh, bomber_core,
                render_ctx::material_get(color_bomber_core, false, true, 0.9f + 0.5f * pulse),
                flash_core);
        submit_pair(cone_mesh, bomber_fin,
                render_ctx::material_get(color_bomber), flash_body);
        {
                const uint32_t count = static_cast<uint32_t>(bomber_warn.size() / 16u);
                if (count > 0)
                        render_ctx::draw_instanced(torus_mesh, render_ctx::material_get(
                                Color{ color_bomber_core.r, color_bomber_core.g, color_bomber_core.b,
                                        static_cast<unsigned char>(60 + 90 * pulse) },
                                true, false), bomber_warn.data(), count);
        }
        submit_pair(torus_mesh, bomber_ring,
                render_ctx::material_get(Color{ color_bomber_core.r, color_bomber_core.g,
                        color_bomber_core.b, 70 }, true, false),
                render_ctx::material_get(Color{ color_flash.r, color_flash.g, color_flash.b, 70 },
                        true, false));

        //精英
        submit_pair(octahedron_mesh, elite_core,
                render_ctx::material_get(color_elite, false, true, 0.0f, false, true,
                        3.0f, 0.4f, 0.0f, tint_elite), flash_elite);
        submit_pair(torus_mesh, elite_band,
                render_ctx::material_get(color_elite_core, false, true, 0.6f), flash_core);
        {
                const uint32_t count = static_cast<uint32_t>(elite_claw.size() / 16u);
                if (count > 0)
                        render_ctx::draw_instanced(cone_mesh,
                                render_ctx::material_get(color_elite_claw), elite_claw.data(),
                                count);
        }
        //词缀环三批（迅捷 / 护盾 / 狂暴）
        const Color affix_tone[3] = { color_affix_swift, color_affix_shield, color_affix_rage };
        for (int slot = 0; slot < 3; ++slot)
        {
                const uint32_t count = static_cast<uint32_t>(elite_affix[slot].size() / 16u);
                if (count == 0)
                        continue;
                render_ctx::draw_instanced(torus_mesh, render_ctx::material_get(
                        Color{ affix_tone[slot].r, affix_tone[slot].g, affix_tone[slot].b, 170 },
                        true, false), elite_affix[slot].data(), count);
        }

        //无首领时把 1 号点光源移到场景外
        if (view.boss == nullptr || view.boss->hp <= 0)
                render_ctx::point_light_update(1, 0.0f, -1000.0f, 0.0f);
}

//========================================================================
// 八、玩家（主体 + 发光内核 + 公转翼片 + 顶部核心 + 瞄准尾迹；单实体叠绘）
//========================================================================

//绘制玩家
void Renderer::draw_player(const player& hero) const
{
        const float now = effects.time();
        const float radius = hero.radius;
        const vec2 pos = hero.pos;
        const float spin = now * setting::hero_octa_spin_speed;

        //呼吸脉动
        const float breathe = 1.0f + std::sin(now * 2.2f) * setting::hero_octa_breathe;
        const float body_y = setting::hero_render_height
                * (1.0f + std::sin(now * 1.3f) * 0.03f);

        //玩家点光源（0 号）跟随
        render_ctx::point_light_update(0, pos.x, body_y + radius * 0.8f, pos.y);

        //---------- 地面光晕与环（克制：过强的加性光会把本体糊成白团） ----------
        draw_ground_pool(pos, radius * 1.8f, color_hero_core, 24.0f);
        draw_ground_pool(pos, radius * 1.05f, color_hero_body, 34.0f);
        draw_ground_ring(pos, radius * 1.35f, spin,
                Color{ color_hero_core.r, color_hero_core.g, color_hero_core.b, 110 });
        draw_ground_ring(pos, radius * 1.65f, -spin * 1.4f,
                Color{ color_hero_core.r, color_hero_core.g, color_hero_core.b, 70 });

        //---------- 瞄准方向标识（短亮线 + 锥形方向标） ----------
        const vec2 aim = hero.aim;
        if (aim.length() > 1e-3f)
        {
                draw_segment_dir(
                        vec2{ pos.x + aim.x * radius * 1.2f, pos.y + aim.y * radius * 1.2f },
                        setting::projectile_render_height, aim.x, aim.y,
                        aim_segment_length, 1.0f, color_hero_aim, true);
                draw_cone_dir(
                        vec2{ pos.x + aim.x * (radius * 1.2f + aim_segment_length * 0.6f),
                                pos.y + aim.y * (radius * 1.2f + aim_segment_length * 0.6f) },
                        setting::projectile_render_height, aim.x, aim.y,
                        radius * 0.9f, radius * 0.28f, color_hero_aim, 0.9f, true);
        }

        //---------- 主体与内核（无敌期闪烁：按 18Hz 占空比跳过主体绘制） ----------
        const bool blink = (hero.invuln > 0.0f)
                && (static_cast<int>(now * 18.0f) % 2 == 0);
        if (!blink)
        {
                draw_octahedron(pos, body_y, radius * setting::hero_octa_radius_scale * breathe,
                        setting::hero_octa_height_scale, spin, color_hero_body, 0.0f, false);
                draw_octahedron(pos, body_y + 0.02f * radius, radius * 0.6f, 1.4f,
                        -spin * 1.7f, color_hero_core, 0.30f, false);
        }

        //---------- 四片公转翼片 ----------
        for (int i = 0; i < 4; i++)
        {
                const float orbit = spin + static_cast<float>(i) * pi * 0.5f;
                const vec2 wing{ pos.x + std::cos(orbit) * radius * 1.18f,
                        pos.y + std::sin(orbit) * radius * 1.18f };
                draw_octahedron(wing, body_y + 0.12f * radius, radius * 0.34f, 1.2f,
                        -spin * 2.6f, color_hero_core, 0.45f, false);
        }

        //---------- 瞄准尾迹（沿瞄准方向三层渐亮尾迹球） ----------
        if (aim.length() > 1e-3f)
        {
                for (int i = 1; i <= 3; i++)
                {
                        const float trail = static_cast<float>(i) / 3.0f;
                        draw_glow_sphere(
                                vec2{ pos.x + aim.x * aim_segment_length * trail * 0.5f,
                                        pos.y + aim.y * aim_segment_length * trail * 0.5f },
                                setting::projectile_render_height,
                                radius * (0.34f + 0.08f * trail), color_hero_core, 0.14f * trail);
                }
        }

        //---------- 顶部悬浮核心（太阳核心 + 光晕） ----------
        const float top_bob = std::sin(now * 2.4f) * 0.10f * radius;
        draw_octahedron(pos, body_y + radius * 1.75f + top_bob, radius * 0.44f, 1.5f,
                spin * 1.6f, color_hero_core, 0.55f, false);
        draw_glow_sphere(pos, body_y + radius * 1.75f + top_bob, radius * 0.85f,
                color_hero_core, 0.18f);
}

//========================================================================
// 九、贴地暗盘（实体脚下的软阴影；按透明度分桶实例化）
//========================================================================

//绘制实体贴地暗盘
void Renderer::draw_contact_shadows(const frame_view& view) const
{
        //三档明暗（玩家最深 / 精英与首领次之 / 普通最浅）
        std::array<std::vector<float>, 3> batches;
        batches[0].reserve(16u);
        batches[1].reserve(view.enemies.size() * 16u / 4u + 16u);
        batches[2].reserve(view.enemies.size() * 16u + 16u);

        const vec2& focus = view::focus();
        const float vis_x = view::visible_half_width() + 40.0f;
        const float vis_y = view::visible_half_height() + 40.0f;

        //玩家
        if (view.hero != nullptr)
        {
                const float position[3] = { view.hero->pos.x, setting::ground_ring_height - 0.2f,
                        view.hero->pos.y };
                const float scale[3] = { view.hero->radius * 1.1f, view.hero->radius * 1.1f, 1.0f };
                push_transform(batches[0], position, 0.0f, -pi * 0.5f, scale);
        }

        //敌人
        for (enemy& foe : view.enemies)
        {
                if (foe.pos.x < focus.x - vis_x || foe.pos.x > focus.x + vis_x
                        || foe.pos.y < focus.y - vis_y || foe.pos.y > focus.y + vis_y)
                        continue;

                const float position[3] = { foe.pos.x, setting::ground_ring_height - 0.2f,
                        foe.pos.y };
                const float scale[3] = { foe.radius * 1.1f, foe.radius * 1.1f, 1.0f };
                const int slot = (foe.kind == enemy_kind::boss || foe.kind == enemy_kind::elite)
                        ? 1 : 2;
                push_transform(batches[slot], position, 0.0f, -pi * 0.5f, scale);
        }

        const engine::Mesh_Handle disc_mesh = render_ctx::mesh_disc();
        constexpr unsigned char alpha[3] = { 120, 72, 52 };
        for (int slot = 0; slot < 3; ++slot)
        {
                const uint32_t count = static_cast<uint32_t>(batches[slot].size() / 16u);
                if (count == 0)
                        continue;
                render_ctx::draw_instanced(disc_mesh, render_ctx::material_get(
                        Color{ 14, 18, 24, alpha[slot] }, false, false),
                        batches[slot].data(), count);
        }
}

//========================================================================
// 十、总装
//========================================================================

//绘制整帧三维场景
void Renderer::draw_play(const frame_view& view)
{
        //记住本帧视图（HUD 分组绘制时取用）
        current_view = view;

        //相机震动（屏幕像素 -> 世界位移后平移相机位姿）
        const vec2 shake = effects.shake_offset();
        const float world_scale = view::world_scale();
        const float inv = (world_scale > 0.0f) ? (1.0f / world_scale) : 0.0f;
        const float shift_x = shake.x * inv;
        const float shift_z = shake.y * inv;

        //背景 -> 地形 -> 贴地暗盘 -> 掉落物 -> 投射物 -> 泛光 -> 敌人 -> 玩家 -> 世界特效
        effects.draw_background();
        terrain.draw();
        draw_contact_shadows(view);
        draw_drops(view.drops);
        draw_projectiles(view.projectiles);
        effects.draw_glow(view.projectiles);
        draw_enemies(view);
        if (view.hero != nullptr)
                draw_player(*view.hero);
        effects.draw_world();

        /*
        相机位姿必须最后下发：
        point_light_update 内部会整包回灌场景数据（scene_apply 会把相机一并写回），
        用的是启动时那份初始相机，若在绘制前设相机，会被它覆写成原点视角，
        表现就是玩家能跑、镜头不动。故所有可能更新点光源的绘制完成后再定位相机，
        并叠加震动偏移（view::follow 已在逻辑帧推进时更新焦点）。
        */
        engine::Renderer* renderer = render_ctx::renderer();
        if (renderer != nullptr)
        {
                const vec2& focus = view::focus();
                renderer->scene().camera_position_set(focus.x + shift_x, view::camera_height(),
                        focus.y + view::camera_back() + shift_z);
                renderer->scene().camera_target_set(focus.x + shift_x, 0.0f, focus.y + shift_z);
        }
}

//========================================================================
// 十一、HUD
//========================================================================

//绘制边缘告警
void Renderer::draw_edge_alert(void) const
{
        const frame_view& view = current_view;
        if (view.hero == nullptr || !view.hero->alive)
                return;

        //玩家距地图四边的剩余量比例（<=0 表示已贴边）
        const float half_w = setting::map_half_width;
        const float half_h = setting::map_half_height;
        const float margin = setting::edge_alert_margin;
        if (margin <= 1.0f)
                return;

        const vec2 pos = view.hero->pos;
        const float lv_left = 1.0f - (pos.x + half_w) / margin;
        const float lv_right = 1.0f - (half_w - pos.x) / margin;
        const float lv_top = 1.0f - (pos.y + half_h) / margin;
        const float lv_bottom = 1.0f - (half_h - pos.y) / margin;

        const float w = view::layout_width();
        const float h = view::layout_height();
        const float thickness = setting::edge_alert_thickness;

        //告警色调（强度 -> 透明度）
        auto tone_of = [](float lv)
        {
                const float clamped = std::clamp(lv, 0.0f, 1.0f);
                return Color{ color_edge_alert.r, color_edge_alert.g, color_edge_alert.b,
                        static_cast<unsigned char>(clamped * 70.0f) };
        };

        //四边各画一条向内侧渐隐的警示带（强度由玩家距边界的余量决定）
        const Color clear{ color_edge_alert.r, color_edge_alert.g, color_edge_alert.b, 0 };

        if (lv_left > 0.02f)
                render_ctx::ui_rect_gradient_h(0.0f, 0.0f, thickness * lv_left, h,
                        tone_of(lv_left), clear);
        if (lv_right > 0.02f)
                render_ctx::ui_rect_gradient_h(w - thickness * lv_right, 0.0f,
                        thickness * lv_right, h, clear, tone_of(lv_right));
        if (lv_top > 0.02f)
                render_ctx::ui_rect_gradient_v(0.0f, 0.0f, w, thickness * lv_top,
                        tone_of(lv_top), clear);
        if (lv_bottom > 0.02f)
                render_ctx::ui_rect_gradient_v(0.0f, h - thickness * lv_bottom, w,
                        thickness * lv_bottom, clear, tone_of(lv_bottom));
}

//绘制右下小地图
void Renderer::draw_minimap(void) const
{
        const frame_view& view = current_view;
        if (view.hero == nullptr || view.enemies.empty())
                return;

        const float w = setting::minimap_width;
        const float h = setting::minimap_height;
        const float x = view::layout_width() - w - setting::minimap_margin;
        const float y = view::layout_height() - h - setting::minimap_margin;

        //底板与边框（圆角）
        render_ctx::ui_rect_round(x, y, w, h, 8.0f, color_minimap_back);
        render_ctx::ui_rect_round_line(x, y, w, h, 8.0f, 1.2f, color_minimap_edge);

        //内区（留 5 单位内边距）
        constexpr float inset = 5.0f;
        const float inner_w = w - inset * 2.0f;
        const float inner_h = h - inset * 2.0f;
        const float sx = inner_w / (setting::map_half_width * 2.0f);
        const float sy = inner_h / (setting::map_half_height * 2.0f);

        //世界坐标 -> 小地图坐标
        auto to_map = [&](const vec2& point) -> vec2
        {
                return vec2{ x + inset + (point.x + setting::map_half_width) * sx,
                        y + inset + (point.y + setting::map_half_height) * sy };
        };

        //掉落物标记（小而亮的点）
        for (drop& item : view.drops)
        {
                const vec2 point = to_map(item.pos);
                render_ctx::ui_rect(point.x - 1.0f, point.y - 1.0f, 2.0f, 2.0f,
                        color_minimap_drop);
        }

        //敌人标记：圆点，首领与精英更大
        for (enemy& foe : view.enemies)
        {
                const vec2 point = to_map(foe.pos);

                float blip_radius = setting::minimap_blip_size;
                Color tone = color_minimap_foe;

                if (foe.kind == enemy_kind::boss)
                {
                        tone = color_minimap_boss;
                        blip_radius = setting::minimap_blip_size * 2.6f;
                }
                else if (foe.kind == enemy_kind::elite)
                {
                        tone = color_minimap_elite;
                        blip_radius = setting::minimap_blip_size * 1.6f;
                }
                else if (foe.kind == enemy_kind::ranged)
                {
                        tone = color_minimap_ranged;
                        blip_radius = setting::minimap_blip_size * 1.2f;
                }
                else if (foe.kind == enemy_kind::bomber)
                {
                        tone = color_minimap_bomber;
                        blip_radius = setting::minimap_blip_size * 1.2f;
                }

                render_ctx::ui_circle(point.x, point.y, blip_radius, tone);
        }

        //玩家标记（中心亮点）
        {
                const vec2 point = to_map(view.hero->pos);
                render_ctx::ui_circle(point.x, point.y, setting::minimap_blip_size * 1.2f,
                        color_minimap_hero);
        }
}

//绘制 HUD 面板（计分 / 状态 / 首领血条 / 小地图）
void Renderer::draw_hud_panels(void) const
{
        const frame_view& view = current_view;
        const float layout_w = view::layout_width();
        const float layout_h = view::layout_height();

        //---------- 左上信息面板（得分 / 波次 / 击杀 / 等级） ----------
        constexpr float panel_w = 236.0f;
        constexpr float panel_h = 96.0f;
        const float panel_x = hud_margin;
        const float panel_y = hud_top;

        render_ctx::ui_rect_round(panel_x, panel_y, panel_w, panel_h, 8.0f, color_panel);
        render_ctx::ui_rect_round_line(panel_x, panel_y, panel_w, panel_h, 8.0f, 1.0f,
                color_panel_line);
        render_ctx::ui_rect_round(panel_x, panel_y, 3.5f, panel_h, 2.0f, color_accent);

        char text[64];

        std::snprintf(text, sizeof(text), text::hud_score, view.score);
        render_ctx::ui_text(text, panel_x + 16.0f, panel_y + 12.0f, hud_score_size, color_text);

        std::snprintf(text, sizeof(text), text::hud_wave, view.wave);
        render_ctx::ui_text(text, panel_x + 16.0f, panel_y + 44.0f, hud_small_size,
                color_text_dim);
        std::snprintf(text, sizeof(text), text::hud_kills, view.kills);
        render_ctx::ui_text(text, panel_x + 126.0f, panel_y + 44.0f, hud_small_size,
                color_text_dim);

        std::snprintf(text, sizeof(text), text::hud_level, view.level);
        render_ctx::ui_text(text, panel_x + 16.0f, panel_y + 66.0f, hud_small_size,
                color_text_dim);

        //连击（面板下方独立一行，字号随连击数微增）
        if (view.combo >= 2)
        {
                float combo_size = hud_combo_size + static_cast<float>(view.combo) * 0.30f;
                if (combo_size > hud_combo_size * 1.7f)
                        combo_size = hud_combo_size * 1.7f;

                std::snprintf(text, sizeof(text), text::hud_combo, view.combo);
                render_ctx::ui_text(text, panel_x + 4.0f, panel_y + panel_h + 8.0f,
                        combo_size, color_combo);
        }

        //---------- 左下状态面板（生命 + 经验） ----------
        if (view.hero != nullptr)
        {
                constexpr float status_w = 300.0f;
                constexpr float status_h = 92.0f;
                const float status_x = hud_margin;
                const float status_y = layout_h - status_h - hud_margin;

                render_ctx::ui_rect_round(status_x, status_y, status_w, status_h, 8.0f,
                        color_panel);
                render_ctx::ui_rect_round_line(status_x, status_y, status_w, status_h, 8.0f,
                        1.0f, color_panel_line);

                //生命标签
                std::snprintf(text, sizeof(text), text::hud_hp, view.hero->hp,
                        view.hero->max_hp);
                render_ctx::ui_text(text, status_x + 14.0f, status_y + 10.0f, hud_hp_size,
                        color_text);

                //生命条
                constexpr float bar_x = 14.0f;
                constexpr float bar_y = 30.0f;
                constexpr float bar_width = 272.0f;
                constexpr float bar_height = 14.0f;
                const float ratio = (view.hero->max_hp > 0)
                        ? static_cast<float>(view.hero->hp)
                                / static_cast<float>(view.hero->max_hp)
                        : 0.0f;
                const float clamped = std::clamp(ratio, 0.0f, 1.0f);

                render_ctx::ui_rect_round(status_x + bar_x, status_y + bar_y,
                        bar_width, bar_height, 7.0f, color_bar_back);

                //血量越低越偏红，越高越偏暖金
                const Color front{
                        static_cast<unsigned char>(color_hp_low.r
                                + (color_hp_high.r - color_hp_low.r) * clamped),
                        static_cast<unsigned char>(color_hp_low.g
                                + (color_hp_high.g - color_hp_low.g) * clamped),
                        static_cast<unsigned char>(color_hp_low.b
                                + (color_hp_high.b - color_hp_low.b) * clamped),
                        255 };
                if (clamped > 0.0f)
                        render_ctx::ui_rect_round(status_x + bar_x, status_y + bar_y,
                                bar_width * clamped, bar_height, 7.0f, front);

                //刻度
                for (int i = 1; i <= 3; ++i)
                        render_ctx::ui_rect(status_x + bar_x
                                + bar_width * (0.25f * static_cast<float>(i)) - 1.0f,
                                status_y + bar_y + 2.0f, 2.0f, bar_height - 4.0f,
                                Color{ 0, 0, 0, 110 });

                render_ctx::ui_rect_round_line(status_x + bar_x, status_y + bar_y,
                        bar_width, bar_height, 7.0f, 1.0f, color_bar_line);

                //经验标签与细条
                std::snprintf(text, sizeof(text), text::hud_xp, view.xp, view.xp_need);
                render_ctx::ui_text(text, status_x + 14.0f, status_y + 54.0f, hud_hp_size,
                        color_text_dim);

                const float xp_ratio = (view.xp_need > 0)
                        ? static_cast<float>(view.xp) / static_cast<float>(view.xp_need)
                        : 0.0f;
                const float xp_clamped = std::clamp(xp_ratio, 0.0f, 1.0f);

                render_ctx::ui_rect_round(status_x + bar_x, status_y + 74.0f,
                        bar_width, 7.0f, 3.5f, color_bar_back);
                if (xp_clamped > 0.0f)
                        render_ctx::ui_rect_round(status_x + bar_x, status_y + 74.0f,
                                bar_width * xp_clamped, 7.0f, 3.5f, color_xp);
                render_ctx::ui_rect_round_line(status_x + bar_x, status_y + 74.0f,
                        bar_width, 7.0f, 3.5f, 1.0f, color_bar_line);
        }

        //---------- 顶部首领血条（含阶段刻度与阶段标签） ----------
        if (view.boss != nullptr && view.boss->hp > 0)
        {
                const enemy& boss = *view.boss;

                constexpr float boss_bar_w = 520.0f;
                constexpr float boss_bar_h = 16.0f;
                const float bar_x = (layout_w - boss_bar_w) * 0.5f;
                const float bar_y = 42.0f;

                const float ratio = (boss.max_hp > 0)
                        ? static_cast<float>(boss.hp) / static_cast<float>(boss.max_hp)
                        : 0.0f;
                const float clamped = std::clamp(ratio, 0.0f, 1.0f);

                render_ctx::ui_rect_round(bar_x, bar_y, boss_bar_w, boss_bar_h, 8.0f,
                        color_boss_hp_back);
                if (clamped > 0.0f)
                        render_ctx::ui_rect_round(bar_x, bar_y, boss_bar_w * clamped,
                                boss_bar_h, 8.0f, color_boss_hp);

                //阶段刻度线（按阶段总数均分）
                for (int i = 1; i < setting::boss_phase_count; ++i)
                        render_ctx::ui_rect(bar_x + boss_bar_w * (static_cast<float>(i)
                                / static_cast<float>(setting::boss_phase_count)) - 1.0f,
                                bar_y + 2.0f, 2.0f, boss_bar_h - 4.0f, Color{ 0, 0, 0, 130 });

                render_ctx::ui_rect_round_line(bar_x, bar_y, boss_bar_w, boss_bar_h, 8.0f,
                        1.5f, color_boss_hud_edge);

                //阶段标签（血条上方居中）与名字（血条下方居中）
                const float center_x = layout_w * 0.5f;
                std::snprintf(text, sizeof(text), text::hud_boss_phase, boss.phase + 1);
                render_ctx::ui_text(text, center_x, bar_y - 22.0f, hud_hp_size,
                        color_boss_hud_edge, 1);
                render_ctx::ui_text(text::hud_boss, center_x, bar_y + boss_bar_h + 6.0f,
                        hud_small_size, color_text, 1);
        }

        //---------- 右下小地图 ----------
        if (config::get().render.minimap)
                draw_minimap();
}

//绘制提示条目
void Renderer::draw_notices(void) const
{
        const frame_view& view = current_view;
        if (view.notices == nullptr)
                return;

        //右上竖排，最新的在最下方；整体在寿命末尾淡出
        float y = hud_top + 72.0f;
        int count = 0;
        for (const Hud_Notice::notice& item : *view.notices)
        {
                //life 为剩余时间；末段淡出
                const float alpha = std::clamp(item.life / hud_notice_fade, 0.0f, 1.0f);
                const Color tone{ color_text.r, color_text.g, color_text.b,
                        static_cast<unsigned char>(alpha * 235.0f) };

                //右对齐排版
                const float text_w = render_ctx::ui_text_width(item.text.c_str(),
                        hud_notice_size);
                const float text_x = view::layout_width() - hud_margin - text_w;

                render_ctx::ui_text(item.text.c_str(), text_x, y, hud_notice_size, tone);

                y += hud_notice_gap;
                if (++count >= setting::notice_cap)
                        break;
        }
}

//绘制 HUD
void Renderer::draw_hud(void)
{
        //分组：边界告警 -> 信息 / 状态 / 首领血条 / 小地图 -> 提示 -> 伤害数字 -> 红闪
        draw_edge_alert();
        draw_hud_panels();
        draw_notices();
        effects.draw_damage_text();
        effects.draw_flash();

        //帧率（右上角；设置开关控制，一阶平滑避免单帧抖动）
        if (config::get().render.show_fps)
        {
                const float frame_dt = render_ctx::dt();
                if (frame_dt > 1e-5f)
                {
                        const float fps = 1.0f / frame_dt;
                        fps_estimate = fps_estimate * 0.92f + fps * 0.08f;
                }
                std::string fps_text = "FPS " + std::to_string(static_cast<int>(fps_estimate));
                render_ctx::ui_text(fps_text.c_str(),
                        view::layout_width() - hud_margin, hud_top, hud_small_size,
                        color_text_dim, 2);
        }
}
