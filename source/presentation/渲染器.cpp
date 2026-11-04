#include "渲染器.h"
#include "常量表.h"
#include "设置数据.h"
#include "视口.h"
#include "界面文案.h"
#include "渲染上下文.h"

/*
渲染器实现

三维段（draw_play）：
<1>先按特效模块给出的震动偏移平移相机位姿（量纲由屏幕像素换算为世界单位）
<2>背景 → 地表 → 掉落物 → 投射物 → 光晕 → 敌人 → 玩家 → 粒子与冲击环
界面段（draw_hud）：
边缘警示 → 左上信息面板 → 生命 / 经验条 → 首领血条 → 小地图 → 滚动提示 → 伤害数字 → 红闪 → 帧率
*/

using namespace Stardust_Barrage;

//配色与几何辅助
namespace
{
        //背景
        constexpr Color color_back{ 12, 14, 24, 255 };
        //玩家
        constexpr Color color_hero{ 232, 238, 246, 255 };
        constexpr Color color_hero_core{ 252, 254, 255, 255 };
        //瞄准线
        constexpr Color color_aim{ 150, 164, 190, 255 };
        //小兵
        constexpr Color color_normal{ 46, 92, 224, 255 };
        constexpr Color color_normal_core{ 120, 186, 255, 255 };
        constexpr Color color_normal_band{ 236, 244, 255, 255 };
        //精英
        constexpr Color color_elite{ 28, 28, 38, 255 };
        constexpr Color color_elite_core{ 255, 74, 52, 255 };
        constexpr Color color_elite_claw{ 255, 108, 76, 255 };
        //射手
        constexpr Color color_ranged{ 62, 176, 148, 255 };
        constexpr Color color_ranged_core{ 168, 250, 220, 255 };
        //自爆兵
        constexpr Color color_bomber{ 208, 96, 34, 255 };
        constexpr Color color_bomber_core{ 255, 206, 96, 255 };
        //精英词缀描边
        constexpr Color color_affix_swift{ 96, 240, 220, 255 };
        constexpr Color color_affix_shield{ 150, 196, 255, 255 };
        constexpr Color color_affix_rage{ 255, 126, 72, 255 };
        //受击闪白
        constexpr Color color_flash{ 255, 255, 255, 255 };
        //弹体
        constexpr Color color_shot_player{ 255, 232, 120, 255 };
        constexpr Color color_shot_enemy{ 255, 110, 190, 255 };
        //HUD
        constexpr Color color_hp_back{ 40, 20, 28, 220 };
        constexpr Color color_hp_high{ 120, 230, 140, 255 };
        constexpr Color color_hp_low{ 235, 90, 90, 255 };
        constexpr Color color_text{ 226, 232, 245, 255 };
        constexpr Color color_text_dim{ 140, 152, 178, 255 };
        constexpr Color color_panel{ 10, 14, 26, 160 };
        constexpr Color color_accent{ 90, 200, 255, 220 };
        constexpr Color color_combo{ 255, 206, 110, 255 };
        constexpr Color color_minimap_back{ 8, 12, 22, 190 };
        constexpr Color color_minimap_edge{ 90, 200, 255, 170 };
        constexpr Color color_minimap_foe{ 214, 124, 124, 255 };
        //首领
        constexpr Color color_boss{ 40, 28, 62, 255 };
        constexpr Color color_boss_core{ 168, 110, 255, 255 };
        constexpr Color color_boss_edge{ 120, 220, 255, 255 };
        constexpr Color color_boss_horn{ 255, 120, 220, 255 };
        //掉落物
        constexpr Color color_drop_small{ 120, 240, 200, 255 };
        constexpr Color color_drop_medium{ 255, 214, 110, 255 };
        constexpr Color color_drop_large{ 255, 130, 230, 255 };
        //首领血条
        constexpr Color color_boss_hp_back{ 42, 24, 48, 230 };
        constexpr Color color_boss_hp{ 206, 96, 255, 255 };
        //经验条
        constexpr Color color_xp{ 96, 224, 210, 255 };
        //边缘警示
        constexpr Color color_edge_alert{ 255, 96, 72, 255 };

        //HUD 尺寸（设计单位）
        constexpr float hud_margin = 18.0f;
        constexpr float hud_score_size = 20.0f;
        constexpr float hud_small_size = 13.0f;
        constexpr float hud_hp_size = 12.0f;
        constexpr float hud_combo_size = 18.0f;
        constexpr float notice_size = 15.0f;
        //HUD 面板边框与底槽
        constexpr Color color_panel_line{ 90, 200, 255, 70 };
        constexpr Color color_bar_back{ 34, 18, 26, 210 };
        constexpr Color color_bar_line{ 150, 170, 190, 110 };

        //圆周率
        constexpr float pi = numbers::pi_v<float>;

        //绘制竖直八面体（赤道半径 radius、纵长比 elongation）
        void draw_octahedron(const vec2& pos, float center_y, float radius, float elongation,
                float spin, const Color& color, float emissive = 0.0f)
        {
                const float position[3] = { pos.x, center_y, pos.y };
                const float scale_factor[3] = {
                        radius, radius * elongation, radius };

                float transform[16];
                render_ctx::transform_build(transform, position, spin, 0.0f, 0.0f, scale_factor);
                render_ctx::draw(render_ctx::mesh_octahedron(),
                        render_ctx::material_get(color, false, true, emissive), transform);
        }

        //绘制球体
        void draw_sphere(const vec2& pos, float center_y, float radius, const Color& color,
                float emissive = 0.0f)
        {
                const float position[3] = { pos.x, center_y, pos.y };
                const float scale_factor[3] = { radius, radius, radius };

                float transform[16];
                render_ctx::transform_build(transform, position, 0.0f, 0.0f, 0.0f, scale_factor);
                render_ctx::draw(render_ctx::mesh_sphere(),
                        render_ctx::material_get(color, false, true, emissive), transform);
        }

        //绘制水平圆环（指定高度）
        void draw_ring_at(const vec2& pos, float center_y, float radius, const Color& color)
        {
                const float position[3] = { pos.x, center_y, pos.y };
                const float scale_factor[3] = { radius, radius, radius };

                float transform[16];
                render_ctx::transform_build(transform, position, 0.0f, 0.0f, 0.0f, scale_factor);
                render_ctx::draw(render_ctx::mesh_torus(),
                        render_ctx::material_get(color, true, false), transform);
        }

        //绘制贴地圆环（水平圆环）
        void draw_ground_ring(const vec2& pos, float radius, const Color& color)
        {
                draw_ring_at(pos, setting::ground_ring_height, radius, color);
        }

        //绘制贴地光池（圆盘，压平到 XZ 平面）
        void draw_ground_pool(const vec2& pos, float radius, const Color& color)
        {
                const float position[3] = { pos.x, setting::ground_ring_height, pos.y };
                const float scale_factor[3] = { radius, radius, 1.0f };

                float transform[16];
                render_ctx::transform_build(transform, position, 0.0f, -pi * 0.5f, 0.0f, scale_factor);
                render_ctx::draw(render_ctx::mesh_disc(),
                        render_ctx::material_get(color, true, false), transform);
        }

        //绘制一段细长方块（用作线段：从起点沿 (dx, dz) 延伸 length）
        void draw_segment(const vec2& from, float from_y, float dx, float dz, float length,
                float width, const Color& color)
        {
                const float dir_length = std::sqrt(dx * dx + dz * dz);
                if (dir_length < 1e-5f)
                        return;

                const float nx = dx / dir_length;
                const float nz = dz / dir_length;
                const float position[3] = {
                        from.x + nx * length * 0.5f,
                        from_y,
                        from.y + nz * length * 0.5f };
                const float scale_factor[3] = { width, width, length };
                const float yaw = std::atan2(nx, nz);

                float transform[16];
                render_ctx::transform_build(transform, position, yaw, 0.0f, 0.0f, scale_factor);
                render_ctx::draw(render_ctx::mesh_cube(),
                        render_ctx::material_get(color, false, false), transform);
        }

        //绘制由 from 指向 dir 的圆锥（长度 length、底部半径 radius）
        void draw_cone_dir(const vec2& from, float from_y, float dx, float dz, float length,
                float radius, const Color& color)
        {
                const float yaw = std::atan2(dx, dz);
                const float position[3] = {
                        from.x + dx * length * 0.5f,
                        from_y,
                        from.y + dz * length * 0.5f };
                const float scale_factor[3] = { radius, length, radius };

                float transform[16];
                render_ctx::transform_build(transform, position, yaw, pi * 0.5f, 0.0f, scale_factor);
                render_ctx::draw(render_ctx::mesh_cone(),
                        render_ctx::material_get(color, false, true), transform);
        }

        //按类型取敌人主色
        Color enemy_body_tone(const enemy& foe)
        {
                switch (foe.kind)
                {
                case enemy_kind::elite: return color_elite;
                case enemy_kind::ranged: return color_ranged;
                case enemy_kind::bomber: return color_bomber;
                case enemy_kind::boss: return color_boss;
                default: return color_normal;
                }
        }

        //按类型取敌人核心色
        Color enemy_core_tone(const enemy& foe)
        {
                switch (foe.kind)
                {
                case enemy_kind::elite: return color_elite_core;
                case enemy_kind::ranged: return color_ranged_core;
                case enemy_kind::bomber: return color_bomber_core;
                case enemy_kind::boss: return color_boss_core;
                default: return color_normal_core;
                }
        }

        //按类型取渲染高度
        float enemy_render_height(const enemy& foe)
        {
                switch (foe.kind)
                {
                case enemy_kind::elite: return setting::elite_render_height;
                case enemy_kind::ranged: return setting::ranged_render_height;
                case enemy_kind::bomber: return setting::bomber_render_height;
                case enemy_kind::boss: return setting::boss_render_height;
                default: return setting::enemy_render_height;
                }
        }
}

//构造
Renderer::Renderer(engine::Event_Broker& broker)
        : effects(broker)
{
}

//推进一帧
void Renderer::advance(float dt)
{
        effects.advance(dt);
}

//清空活动特效
void Renderer::reset(void)
{
        effects.reset();
        terrain.regenerate();
}

//登记本帧三维绘制项
void Renderer::draw_play(const frame_view& view)
{
        //保存视图供界面段读取
        current_view = view;

        //按震动偏移平移相机（屏幕像素 → 世界单位）
        const vec2 shake = effects.shake_offset();
        const float world_scale = view::world_scale();
        float shift_x = 0.0f;
        float shift_z = 0.0f;
        if (world_scale > 1e-3f)
        {
                shift_x = shake.x / world_scale;
                shift_z = shake.y / world_scale;
        }

        engine::Renderer* renderer = render_ctx::renderer();
        if (renderer != nullptr)
        {
                const vec2& focus = view::focus();
                renderer->camera_position_set(focus.x + shift_x,
                        view::camera_height(), focus.y + view::camera_back() + shift_z);
                renderer->camera_target_set(focus.x + shift_x, 0.0f, focus.y + shift_z);
        }

        //背景（星空与参考网格）
        effects.draw_background();

        //地表
        terrain.draw();

        //接地暗盘（在实体之前铺一层，替代渲染核心不稳定且覆盖范围受限的方向光阴影）
        draw_contact_shadows(view);

        //掉落物
        if (!view.drops.empty())
                draw_drops(view.drops);

        //投射物本体与光晕
        if (!view.projectiles.empty())
        {
                draw_projectiles(view.projectiles);
                effects.draw_glow(view.projectiles);
        }

        //敌人
        draw_enemies(view);

        //玩家
        if (view.hero != nullptr)
                draw_player(*view.hero);

        //粒子与冲击环
        effects.draw_world();
}

//绘制贴地接地暗盘（实例化一次提交；不写深度、半透明叠加）
void Renderer::draw_contact_shadows(const frame_view& view) const
{
        std::vector<float> transforms;
        transforms.reserve((view.enemies.size() + view.drops.size() + 1u) * 16u);

        //把一枚暗盘写入实例数组（圆盘网格位于 XY 平面，绕 X 轴压平到地面）
        auto append_shadow = [&transforms](const vec2& pos, float radius)
        {
                const float position[3] = { pos.x, -0.12f, pos.y };
                const float scale_factor[3] = { radius, radius, 1.0f };

                float transform[16];
                render_ctx::transform_build(transform, position, 0.0f, -pi * 0.5f, 0.0f, scale_factor);
                transforms.insert(transforms.end(), transform, transform + 16);
        };

        //玩家
        if (view.hero != nullptr && view.hero->alive)
                append_shadow(view.hero->pos, view.hero->radius * 1.15f);

        //敌人（首领与精英按体量放大；小兵与特殊兵种按碰撞半径）
        for (enemy& foe : view.enemies)
        {
                if (!foe.valid())
                        continue;

                float scale = 1.05f;
                if (foe.kind == enemy_kind::boss)
                        scale = 1.60f;
                else if (foe.kind == enemy_kind::elite)
                        scale = 1.25f;

                append_shadow(foe.pos, foe.radius * scale);
        }

        //掉落物
        for (drop& item : view.drops)
        {
                if (!item.valid())
                        continue;
                append_shadow(item.pos, item.radius * 0.95f);
        }

        //一次性实例化提交
        const uint32_t count = static_cast<uint32_t>(transforms.size() / 16u);
        if (count == 0)
                return;

        render_ctx::draw_instanced(render_ctx::mesh_disc(),
                render_ctx::material_get(Color{ 0, 0, 0, 96 }, false, false, 0.0f, true),
                transforms.data(), count);
}

//绘制玩家
void Renderer::draw_player(const player& hero) const
{
        //已阵亡不绘制
        if (!hero.alive)
                return;

        //受击无敌期内闪烁
        if (hero.invuln > 0.0f)
        {
                const int blink_slot = static_cast<int>(hero.invuln * 20.0f);
                if (blink_slot % 2 == 0)
                        return;
        }

        const float now = effects.time();
        const float body_y = setting::hero_render_height;
        const float radius = hero.radius * setting::hero_octa_radius_scale;
        const float tip_h = radius * setting::hero_octa_height_scale;
        const float spin = now * setting::hero_octa_spin_speed;
        const float breathe = 1.0f + std::sin(now * 1.5f) * setting::hero_octa_breathe;

        //地面光池与光环
        draw_ground_pool(hero.pos, hero.radius * 2.8f, Color{ color_hero.r, color_hero.g, color_hero.b, 52 });
        draw_ground_ring(hero.pos, hero.radius * 2.2f, Color{ color_hero.r, color_hero.g, color_hero.b, 96 });

        //瞄准指示线
        draw_segment(hero.pos, body_y, hero.aim.x, hero.aim.y, 30.0f, 0.7f, color_aim);

        //本体：竖直八面体
        const Color shell = (hero.invuln > 0.0f) ? color_hero_core : color_hero;
        draw_octahedron(hero.pos, body_y, radius, setting::hero_octa_height_scale, spin, shell, 0.15f);

        //顶部悬浮亮核
        const float hover = body_y + tip_h * (breathe * 1.15f + 0.10f * std::sin(now * 1.9f));
        draw_sphere(hero.pos, hover, radius * 0.17f, color_hero_core, 0.6f);

        //地面轮廓环（碰撞半径）
        draw_ground_ring(hero.pos, hero.radius, color_text);
}

//绘制敌人
void Renderer::draw_enemies(const frame_view& view) const
{
        if (view.enemies.empty())
                return;

        std::span<enemy> list = view.enemies;

        //可视区裁剪
        const vec2& focus = view::focus();
        const float cull_w = view::visible_half_width() + 80.0f;
        const float cull_h = view::visible_half_height() + 80.0f;

        const float now = effects.time();
        const int detail_level = config::get().render.model_detail;

        for (enemy& foe : list)
        {
                if (!foe.valid())
                        continue;

                if (foe.pos.x < focus.x - cull_w || foe.pos.x > focus.x + cull_w
                        || foe.pos.y < focus.y - cull_h || foe.pos.y > focus.y + cull_h)
                        continue;

                //首领单独走完整形态
                if (foe.kind == enemy_kind::boss)
                {
                        draw_boss_foe(foe, now);
                        continue;
                }

                const float body_y = enemy_render_height(foe);
                const float radius = foe.radius;
                const Color body = (foe.flash > 0.0f) ? color_flash : enemy_body_tone(foe);
                const Color core = (foe.flash > 0.0f) ? color_flash : enemy_core_tone(foe);

                //落影
                draw_ground_ring(foe.pos, radius * 1.15f,
                        Color{ core.r, core.g, core.b, 70 });

                if (foe.kind == enemy_kind::normal)
                {
                        //小兵：球体 + 内核八面体 + 两条包裹带
                        draw_sphere(foe.pos, body_y, radius, body);
                        draw_octahedron(foe.pos, body_y, radius * setting::mob_core_radius_scale,
                                1.0f, now * setting::mob_core_spin_speed, core, 0.35f);

                        if (detail_level >= 1)
                        {
                                const float band_radius = radius * 1.05f;
                                float transform[16];
                                const float position[3] = { foe.pos.x, body_y, foe.pos.y };
                                const float scale_factor[3] = { band_radius, band_radius * 0.35f, band_radius };
                                render_ctx::transform_build(transform, position, now * 0.9f, 0.0f, 0.0f, scale_factor);
                                render_ctx::draw(render_ctx::mesh_torus(),
                                        render_ctx::material_get(color_normal_band), transform);
                        }
                }
                else if (foe.kind == enemy_kind::elite)
                {
                        //精英：竖直长八面体核心 + 双角 + 双臂 + 下摆刺
                        const float core_radius = radius * setting::elite_core_radius_scale;
                        draw_octahedron(foe.pos, body_y, core_radius,
                                setting::elite_core_elongation, now * 0.4f, body);

                        //词缀环
                        if (foe.affix != elite_affix::none)
                        {
                                Color halo = color_affix_swift;
                                if (foe.affix == elite_affix::shield)
                                        halo = color_affix_shield;
                                else if (foe.affix == elite_affix::rage)
                                        halo = color_affix_rage;
                                halo.a = 150;
                                draw_ground_ring(foe.pos, radius * 1.35f, halo);
                        }

                        if (detail_level >= 1)
                        {
                                const float top = body_y + core_radius * setting::elite_core_elongation;
                                //双角
                                draw_cone_dir(foe.pos, top, -0.45f, -0.2f, radius * 0.9f,
                                        radius * 0.18f, color_elite_claw);
                                draw_cone_dir(foe.pos, top, 0.45f, -0.2f, radius * 0.9f,
                                        radius * 0.18f, color_elite_claw);
                                //双臂（向前伸出）
                                draw_segment(foe.pos, body_y + radius * 0.4f, -1.0f, 0.25f,
                                        radius * 1.5f, radius * 0.22f, color_elite);
                                draw_segment(foe.pos, body_y + radius * 0.4f, 1.0f, 0.25f,
                                        radius * 1.5f, radius * 0.22f, color_elite);
                                //下摆刺
                                for (int i = 0; i < 5; ++i)
                                {
                                        const float angle = 2.0f * pi * static_cast<float>(i) / 5.0f;
                                        draw_cone_dir(foe.pos, body_y - core_radius * 0.8f,
                                                std::cos(angle) * 0.5f, std::sin(angle) * 0.5f,
                                                radius * 0.7f, radius * 0.10f, color_elite_claw);
                                }
                        }
                }
                else if (foe.kind == enemy_kind::ranged)
                {
                        //射手：矮圆柱身体 + 朝玩家的炮管
                        float transform[16];
                        const float position[3] = { foe.pos.x, body_y, foe.pos.y };
                        const float scale_factor[3] = { radius, radius * 0.9f, radius };
                        render_ctx::transform_build(transform, position, 0.0f, 0.0f, 0.0f, scale_factor);
                        render_ctx::draw(render_ctx::mesh_cylinder(), render_ctx::material_get(body), transform);

                        //炮口方向：敌人 → 玩家（无玩家时朝 +Z）
                        float dx = 1.0f;
                        float dz = 0.0f;
                        if (view.hero != nullptr)
                        {
                                dx = view.hero->pos.x - foe.pos.x;
                                dz = view.hero->pos.y - foe.pos.y;
                        }
                        const float length = std::sqrt(dx * dx + dz * dz);
                        if (length > 1e-4f)
                        {
                                dx /= length;
                                dz /= length;
                        }
                        draw_cone_dir(foe.pos, body_y + radius * 0.35f, dx, dz, radius * 1.4f,
                                radius * 0.28f, color_ranged_core);
                        draw_sphere(foe.pos, body_y + radius * 0.35f, radius * 0.42f, core, 0.3f);
                }
                else if (foe.kind == enemy_kind::bomber)
                {
                        //自爆兵：竖直尖弹形体
                        draw_octahedron(foe.pos, body_y, radius, setting::bomber_body_elongation,
                                now * 0.8f, body, 0.35f);
                        draw_sphere(foe.pos, body_y, radius * 0.35f, core, 0.7f);
                }
                else
                {
                        draw_sphere(foe.pos, body_y, radius, body);
                }
        }
}

//绘制首领本体
void Renderer::draw_boss_foe(const enemy& boss, float now) const
{
        const float R = boss.radius;
        const float body_y = setting::boss_render_height;
        const float core_r = R * setting::boss_core_radius_scale;
        const float core_tip = core_r * setting::boss_core_elongation;
        const bool detail = config::get().render.model_detail >= 1;

        //三层嵌套核心
        draw_ground_pool(boss.pos, R * 1.9f, Color{ color_boss_core.r, color_boss_core.g, color_boss_core.b, 60 });
        draw_octahedron(boss.pos, body_y, core_r, setting::boss_core_elongation, now * 0.35f, color_boss);
        draw_octahedron(boss.pos, body_y, core_r * setting::boss_core_layer_scale,
                setting::boss_core_elongation, -now * 0.5f, color_boss_core, 0.55f);
        draw_octahedron(boss.pos, body_y, core_r * setting::boss_core_layer_scale
                * setting::boss_core_layer_scale, setting::boss_core_elongation,
                now * 0.8f, color_boss_horn, 0.8f);

        //外环晶棱（自核心下方向外上方伸出）
        for (int i = 0; i < setting::boss_lattice_count; ++i)
        {
                const float azimuth = 2.0f * pi * static_cast<float>(i)
                        / static_cast<float>(setting::boss_lattice_count) + now * 0.15f;
                const float dx = std::cos(azimuth);
                const float dz = std::sin(azimuth);
                draw_cone_dir(boss.pos, body_y - core_tip * 0.55f, dx, dz, R * 1.1f,
                        R * 0.09f, color_boss_edge);
        }

        if (!detail)
                return;

        //悬浮环带
        for (int i = 0; i < setting::boss_halo_count; ++i)
        {
                const float t = static_cast<float>(i) / static_cast<float>(setting::boss_halo_count);
                const float halo_y = body_y + (t - 0.5f) * core_tip * 1.6f;
                const float halo_r = R * setting::boss_halo_radius_scale
                        * (1.0f - 0.18f * std::fabs(t - 0.5f) * 2.0f);
                draw_ring_at(boss.pos, halo_y, halo_r,
                        Color{ color_boss_edge.r, color_boss_edge.g, color_boss_edge.b, 140 });
        }

        //顶冠双角
        const float top = body_y + core_tip * 0.9f;
        draw_cone_dir(boss.pos, top, -0.55f, -0.25f, R * 0.55f, R * 0.16f, color_boss_horn);
        draw_cone_dir(boss.pos, top, 0.55f, -0.25f, R * 0.55f, R * 0.16f, color_boss_horn);
}

//绘制投射物本体
void Renderer::draw_projectiles(std::span<projectile> list) const
{
        for (projectile& shot : list)
        {
                if (!shot.valid())
                        continue;

                const Color tone = (shot.owner == bullet_owner::player) ? color_shot_player : color_shot_enemy;
                draw_sphere(shot.pos, setting::projectile_render_height, shot.radius, tone, 0.65f);
        }
}

//绘制掉落物
void Renderer::draw_drops(std::span<drop> list) const
{
        const float now = effects.time();

        for (drop& item : list)
        {
                if (!item.valid())
                        continue;

                Color tone = color_drop_small;
                if (item.kind == drop_kind::medium)
                        tone = color_drop_medium;
                else if (item.kind == drop_kind::large)
                        tone = color_drop_large;

                const float bob = std::sin(now * setting::drop_float_speed + item.pos.x * 0.05f)
                        * setting::drop_float_amp;
                const float y = setting::drop_render_height + bob;
                const float radius = item.radius * setting::drop_octa_radius_scale;

                draw_octahedron(item.pos, y, radius, setting::drop_octa_height_scale,
                        item.spin, tone, 0.55f);
                draw_ground_pool(item.pos, item.radius * 1.8f,
                        Color{ tone.r, tone.g, tone.b, 60 });
        }
}

//在 ImGui 帧内绘制界面层
void Renderer::draw_hud(void)
{
        //整屏提示与伤害数字都压在世界之上
        draw_edge_alert();
        draw_hud_panels();
        draw_notices();
        effects.draw_damage_text();
        effects.draw_flash();

        //帧率（屏幕右上角；受设置开关控制）
        if (config::get().render.show_fps)
        {
                //按实际帧间隔估计（不能用单帧渲染耗时反推，否则会显示上千的假帧率）
                const float frame_dt = render_ctx::dt();
                const float instant = (frame_dt > 1e-5f) ? (1.0f / frame_dt) : fps_estimate;
                fps_estimate += (instant - fps_estimate) * 0.12f;

                char text[32];
                std::snprintf(text, sizeof(text), "FPS %d",
                        static_cast<int>(fps_estimate + 0.5f));
                render_ctx::ui_text(text, static_cast<float>(view::layout_width()) - 8.0f,
                        6.0f, 20.0f, color_text, 2);
        }
}

//绘制贴近地图边缘的屏幕边缘警示
void Renderer::draw_edge_alert(void) const
{
        if (current_view.hero == nullptr)
                return;

        const float hw = setting::map_half_width;
        const float hh = setting::map_half_height;
        const float margin_x = hw - std::fabs(current_view.hero->pos.x);
        const float margin_y = hh - std::fabs(current_view.hero->pos.y);

        auto level_of = [](float margin)
        {
                float t = 1.0f - margin / setting::edge_alert_margin;
                return std::clamp(t, 0.0f, 1.0f);
        };

        const float lv_left = (current_view.hero->pos.x < 0.0f) ? level_of(margin_x) : 0.0f;
        const float lv_right = (current_view.hero->pos.x > 0.0f) ? level_of(margin_x) : 0.0f;
        const float lv_top = (current_view.hero->pos.y < 0.0f) ? level_of(margin_y) : 0.0f;
        const float lv_bottom = (current_view.hero->pos.y > 0.0f) ? level_of(margin_y) : 0.0f;

        const float w = view::layout_width();
        const float h = view::layout_height();

        auto tone_of = [](float level) -> Color
        {
                return Color{ color_edge_alert.r, color_edge_alert.g, color_edge_alert.b,
                        static_cast<unsigned char>(110.0f * level) };
        };

        const float thickness = setting::edge_alert_thickness;

        //四边各画一条向内侧渐隐的警示带（强度由玩家距边界的余量决定）
        const Color clear{ color_edge_alert.r, color_edge_alert.g, color_edge_alert.b, 0 };

        if (lv_left > 0.02f)
                render_ctx::ui_rect_gradient_h(0.0f, 0.0f, thickness * lv_left, h,
                        tone_of(lv_left), clear);
        if (lv_right > 0.02f)
                render_ctx::ui_rect_gradient_h(w - thickness * lv_right, 0.0f, thickness * lv_right, h,
                        clear, tone_of(lv_right));
        if (lv_top > 0.02f)
                render_ctx::ui_rect_gradient_v(0.0f, 0.0f, w, thickness * lv_top,
                        tone_of(lv_top), clear);
        if (lv_bottom > 0.02f)
                render_ctx::ui_rect_gradient_v(0.0f, h - thickness * lv_bottom, w, thickness * lv_bottom,
                        clear, tone_of(lv_bottom));
}

//绘制 HUD 面板
void Renderer::draw_hud_panels(void) const
{
        const frame_view& view = current_view;
        const float layout_h = view::layout_height();

        //---------- 左上信息面板 ----------
        constexpr float panel_w = 236.0f;
        constexpr float panel_h = 96.0f;
        const float panel_x = hud_margin;
        const float panel_y = hud_margin;

        render_ctx::ui_rect_round(panel_x, panel_y, panel_w, panel_h, 8.0f, color_panel);
        render_ctx::ui_rect_round_line(panel_x, panel_y, panel_w, panel_h, 8.0f, 1.0f, color_panel_line);
        render_ctx::ui_rect_round(panel_x, panel_y, 3.5f, panel_h, 2.0f, color_accent);

        char text[64];

        std::snprintf(text, sizeof(text), text::hud_score, view.score);
        render_ctx::ui_text(text, panel_x + 16.0f, panel_y + 12.0f, hud_score_size, color_text);

        std::snprintf(text, sizeof(text), text::hud_wave, view.wave);
        render_ctx::ui_text(text, panel_x + 16.0f, panel_y + 44.0f, hud_small_size, color_text_dim);
        std::snprintf(text, sizeof(text), text::hud_kills, view.kills);
        render_ctx::ui_text(text, panel_x + 126.0f, panel_y + 44.0f, hud_small_size, color_text_dim);

        std::snprintf(text, sizeof(text), text::hud_level, view.level);
        render_ctx::ui_text(text, panel_x + 16.0f, panel_y + 66.0f, hud_small_size, color_text_dim);

        //连击（面板下方独立一行）
        if (view.combo >= 2)
        {
                float combo_size = hud_combo_size + static_cast<float>(view.combo) * 0.30f;
                if (combo_size > hud_combo_size * 1.7f)
                        combo_size = hud_combo_size * 1.7f;

                std::snprintf(text, sizeof(text), text::hud_combo, view.combo);
                render_ctx::ui_text(text, panel_x + 4.0f, panel_y + panel_h + 8.0f, combo_size, color_combo);
        }

        //---------- 左下状态面板（生命 + 经验）----------
        if (view.hero != nullptr)
        {
                constexpr float status_w = 300.0f;
                constexpr float status_h = 92.0f;
                const float status_x = hud_margin;
                const float status_y = layout_h - status_h - hud_margin;

                render_ctx::ui_rect_round(status_x, status_y, status_w, status_h, 8.0f, color_panel);
                render_ctx::ui_rect_round_line(status_x, status_y, status_w, status_h, 8.0f, 1.0f, color_panel_line);

                //生命标签
                std::snprintf(text, sizeof(text), text::hud_hp, view.hero->hp, view.hero->max_hp);
                render_ctx::ui_text(text, status_x + 14.0f, status_y + 10.0f, hud_hp_size, color_text);

                //生命条
                constexpr float bar_x = 14.0f;
                constexpr float bar_y = 30.0f;
                constexpr float bar_width = 272.0f;
                constexpr float bar_height = 14.0f;
                const float ratio = (view.hero->max_hp > 0)
                        ? static_cast<float>(view.hero->hp) / static_cast<float>(view.hero->max_hp)
                        : 0.0f;
                const float clamped = std::clamp(ratio, 0.0f, 1.0f);

                render_ctx::ui_rect_round(status_x + bar_x, status_y + bar_y,
                        bar_width, bar_height, 7.0f, color_bar_back);

                const Color front{
                        static_cast<unsigned char>(color_hp_low.r + (color_hp_high.r - color_hp_low.r) * clamped),
                        static_cast<unsigned char>(color_hp_low.g + (color_hp_high.g - color_hp_low.g) * clamped),
                        static_cast<unsigned char>(color_hp_low.b + (color_hp_high.b - color_hp_low.b) * clamped),
                        255 };
                if (clamped > 0.0f)
                        render_ctx::ui_rect_round(status_x + bar_x, status_y + bar_y,
                                bar_width * clamped, bar_height, 7.0f, front);

                //刻度
                for (int i = 1; i <= 3; ++i)
                        render_ctx::ui_rect(status_x + bar_x + bar_width * (0.25f * static_cast<float>(i)) - 1.0f,
                                status_y + bar_y + 2.0f, 2.0f, bar_height - 4.0f, Color{ 0, 0, 0, 110 });

                render_ctx::ui_rect_round_line(status_x + bar_x, status_y + bar_y,
                        bar_width, bar_height, 7.0f, 1.0f, color_bar_line);

                //经验标签与细条
                std::snprintf(text, sizeof(text), text::hud_xp, view.xp, view.xp_need);
                render_ctx::ui_text(text, status_x + 14.0f, status_y + 54.0f, hud_hp_size, color_text_dim);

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

        //---------- 顶部首领血条 ----------
        if (view.boss != nullptr && view.boss->hp > 0)
        {
                const enemy& boss = *view.boss;

                constexpr float boss_bar_w = 520.0f;
                constexpr float boss_bar_h = 16.0f;
                const float bar_x = (view::layout_width() - boss_bar_w) * 0.5f;
                const float bar_y = 42.0f;

                const float ratio = (boss.max_hp > 0)
                        ? static_cast<float>(boss.hp) / static_cast<float>(boss.max_hp)
                        : 0.0f;
                const float clamped = std::clamp(ratio, 0.0f, 1.0f);

                render_ctx::ui_rect_round(bar_x, bar_y, boss_bar_w, boss_bar_h, 8.0f, color_boss_hp_back);
                if (clamped > 0.0f)
                        render_ctx::ui_rect_round(bar_x, bar_y, boss_bar_w * clamped, boss_bar_h, 8.0f, color_boss_hp);

                for (int i = 1; i < setting::boss_phase_count; ++i)
                        render_ctx::ui_rect(bar_x + boss_bar_w * (static_cast<float>(i)
                                / static_cast<float>(setting::boss_phase_count)) - 1.0f,
                                bar_y + 2.0f, 2.0f, boss_bar_h - 4.0f, Color{ 0, 0, 0, 130 });

                render_ctx::ui_rect_round_line(bar_x, bar_y, boss_bar_w, boss_bar_h, 8.0f, 1.5f, color_boss_edge);

                const float center_x = view::layout_width() * 0.5f;
                std::snprintf(text, sizeof(text), text::hud_boss_phase, boss.phase + 1);
                render_ctx::ui_text(text, center_x, bar_y - 22.0f, hud_hp_size, color_boss_edge, 1);
                render_ctx::ui_text(text::hud_boss, center_x, bar_y + boss_bar_h + 6.0f, hud_small_size, color_text, 1);
        }

        //---------- 右下小地图 ----------
        if (config::get().render.minimap)
                draw_minimap();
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

        auto to_map = [&](const vec2& point) -> Vector2
        {
                return Vector2{ x + inset + (point.x + setting::map_half_width) * sx,
                        y + inset + (point.y + setting::map_half_height) * sy };
        };

        //敌人标记：圆点，首领与精英更大
        for (enemy& foe : view.enemies)
        {
                if (!foe.valid())
                        continue;

                const Vector2 point = to_map(foe.pos);

                float radius = setting::minimap_blip_size;
                Color tone = color_minimap_foe;

                if (foe.kind == enemy_kind::boss)
                {
                        radius *= 2.6f;
                        tone = color_boss_core;
                }
                else if (foe.kind == enemy_kind::elite)
                {
                        radius *= 1.8f;
                        tone = color_elite_core;
                }
                else if (foe.kind == enemy_kind::ranged)
                        tone = color_ranged_core;
                else if (foe.kind == enemy_kind::bomber)
                        tone = color_bomber_core;

                render_ctx::ui_circle(point.x, point.y, radius, tone);
        }

        //玩家标记：亮白圆点 + 外圈
        const Vector2 self = to_map(view.hero->pos);
        render_ctx::ui_circle(self.x, self.y, 3.2f, color_text);
        render_ctx::ui_circle(self.x, self.y, 4.6f, Color{ color_text.r, color_text.g, color_text.b, 70 });
}

//绘制滚动提示
void Renderer::draw_notices(void) const
{
        const frame_view& view = current_view;
        if (view.notices == nullptr)
                return;

        const float right_x = view::layout_width() - hud_margin;
        float y = 72.0f;

        for (const Hud_Notice::notice& item : *view.notices)
        {
                //淡出系数（最后 0.6 秒线性淡出）
                float fade = 1.0f;
                if (item.life < 0.6f)
                        fade = std::clamp(item.life / 0.6f, 0.0f, 1.0f);

                const float text_width = render_ctx::ui_text_width(item.text.c_str(), notice_size);
                const float pill_w = text_width + 20.0f;
                const float pill_h = 24.0f;
                const float pill_x = right_x - pill_w;

                //提示胶囊底
                render_ctx::ui_rect_round(pill_x, y, pill_w, pill_h, 12.0f,
                        Color{ 8, 12, 22, static_cast<unsigned char>(130.0f * fade) });
                render_ctx::ui_rect_round_line(pill_x, y, pill_w, pill_h, 12.0f, 1.0f,
                        Color{ color_minimap_edge.r, color_minimap_edge.g, color_minimap_edge.b,
                                static_cast<unsigned char>(90.0f * fade) });

                //文字（淡出时整体降亮度）
                Color tone = color_text;
                if (fade < 1.0f)
                {
                        const unsigned char level = static_cast<unsigned char>(255.0f * fade);
                        tone = Color{ level, level, level, 255 };
                }

                render_ctx::ui_text(item.text.c_str(), pill_x + 10.0f, y + 3.0f, notice_size, tone);
                y += pill_h + 6.0f;
        }
}


