#include "渲染器.h"
#include "常量表.h"
#include "设置数据.h"
#include "界面文案.h"
#include "视口.h"
#include "字体.h"

/*
渲染器实现
世界图层以 2.5D 三维基元绘制（球 / 柱 / 地面圆环 / 地面光池），不依赖任何图像资源

坐标系约定：
<1>世界实体与地图边界 → BeginMode3D(view::camera())，相机为 2.5D 透视倾斜，
   游戏世界 (x, y) 映射到 3D (x, 0, y)：地面平面为 y=0，3D 的 y 轴为高度；
   该相机为 view::camera() 的副本，额外叠加特效模块给出的震动偏移（换算为世界单位）
<2>HUD / 提示 / 受击红闪 → BeginMode2D(view::ui_camera())，坐标一律按 1280x720 设计单位
<3>帧率计数由 raylib 直接画在屏幕像素坐标上（DrawFPS 不吃相机矩阵），故放在最后

绘制层次（自下而上）：
背景星空与网格 → 地图边界 → 投射物本体 → 投射物泛光拖尾 → 敌人 → 玩家
→ 粒子与冲击环 → HUD → 滚动提示 → 受击红闪 → 帧率计数

深度要点（3D 下易踩）：
raylib 的三维基元不带法线光照，且开启深度测试；"同心嵌套"的几何体（外圈光晕包住本体）
会被更近的外层表面遮挡，故本模块的地面光晕一律改为**贴地面偏移**的光池与光带，
不与本体柱 / 球在深度上重叠
*/

using namespace Stardust_Barrage;

//配色约定（集中在此，便于统一调色）
namespace
{
        //背景
        constexpr Color color_back{ 12, 14, 24, 255 };
        //玩家本体
        constexpr Color color_hero{ 90, 220, 255, 255 };
        //玩家内芯高光
        constexpr Color color_hero_core{ 220, 250, 255, 255 };
        //玩家瞄准指示
        constexpr Color color_aim{ 60, 120, 160, 255 };
        //小兵
        constexpr Color color_normal{ 235, 80, 90, 255 };
        //小兵内芯
        constexpr Color color_normal_core{ 255, 180, 180, 255 };
        //精英
        constexpr Color color_elite{ 200, 110, 235, 255 };
        //精英内芯
        constexpr Color color_elite_core{ 245, 210, 255, 255 };
        //受击闪白
        constexpr Color color_flash{ 255, 255, 255, 255 };
        //玩家弹丸
        constexpr Color color_shot_player{ 255, 232, 120, 255 };
        //敌弹
        constexpr Color color_shot_enemy{ 255, 110, 190, 255 };
        //生命条底
        constexpr Color color_hp_back{ 40, 20, 28, 220 };
        //生命条高位
        constexpr Color color_hp_high{ 120, 230, 140, 255 };
        //生命条低位
        constexpr Color color_hp_low{ 235, 90, 90, 255 };
        //HUD 主文字
        constexpr Color color_text{ 226, 232, 245, 255 };
        //HUD 次文字
        constexpr Color color_text_dim{ 140, 152, 178, 255 };
        //地图边界线
        constexpr Color color_border{ 70, 96, 148, 255 };
        //地图边界内线
        constexpr Color color_border_inner{ 36, 50, 78, 255 };
        //地图边界内侧光带
        constexpr Color color_border_glow{ 40, 120, 180, 255 };
        //HUD 面板底色
        constexpr Color color_panel{ 10, 14, 26, 160 };
        //HUD 面板强调条
        constexpr Color color_accent{ 90, 200, 255, 220 };

        //按比例缩放 alpha（用于加性发光的强度控制）
        inline Color fade_glow(const Color& base, float t)
        {
                if (t < 0.0f)
                        t = 0.0f;
                else if (t > 1.0f)
                        t = 1.0f;

                return Color{ base.r, base.g, base.b,
                        static_cast<unsigned char>(base.a * t) };
        }
}

//2.5D 三维绘制辅助（游戏 (x, y) 映射到 3D (x, 0, y)，地面为 y=0）
namespace
{
        //地面水平圆环（射线基元，用于描边与光环；厚度由多圈同心圆近似）
        inline void draw_ground_ring(const vec2& pos, float radius, float thickness, Color color)
        {
                Vector3 center{ pos.x, setting::ground_ring_height, pos.y };

                //DrawCircle3D 在 XY 平面生成圆，绕 X 轴转 90 度即平铺于地面
                DrawCircle3D(center, radius, Vector3{ 1.0f, 0.0f, 0.0f }, 90.0f, color);

                //较厚的环再补一圈内线，形成"光带"而非单线
                if (thickness > 2.5f)
                        DrawCircle3D(center, radius - thickness * 0.5f,
                                Vector3{ 1.0f, 0.0f, 0.0f }, 90.0f,
                                Color{ color.r, color.g, color.b,
                                        static_cast<unsigned char>(color.a * 0.5f) });
        }

        //地面光池（极扁的圆柱即实心圆盘，贴地铺开；不与本体几何在深度上重叠）
        //分段数刻意取低：光池数量与敌人同阶，圆柱每段的顶点开销是实打实的
        inline void draw_ground_pool(const vec2& pos, float radius, Color color)
        {
                DrawCylinderEx(Vector3{ pos.x, 0.2f, pos.y }, Vector3{ pos.x, 0.6f, pos.y },
                        radius, radius, 12, color);
        }

        //地面光带（贴地的水平四边形，用于地图边界内侧的加性能量感）
        inline void draw_ground_band(const vec2& center, float width, float depth, Color color)
        {
                DrawPlane(Vector3{ center.x, 0.3f, center.y }, Vector2{ width, depth }, color);
        }
}

//HUD 字号（设计单位）
namespace
{
        //得分
        constexpr float hud_score_size = 30.0f;
        //波次与击杀
        constexpr float hud_small_size = 20.0f;
        //生命数值
        constexpr float hud_hp_size = 20.0f;
        //滚动提示
        constexpr float notice_size = 22.0f;
        //边距
        constexpr float hud_margin = 18.0f;
}

//构造
Renderer::Renderer(engine::Event_Broker& broker)
        : effects(broker)
{
        //特效模块在此完成事件订阅；渲染器本身不认识逻辑层
}

//推进表现层一帧
void Renderer::advance(float dt)
{
        effects.advance(dt);
}

//清空活动特效
void Renderer::reset(void)
{
        effects.reset();
}

//绘制游玩画面
void Renderer::draw_play(const frame_view& view) const
{
        //底色（在所有相机之外清屏，避免被相机矩阵二次变换）
        ClearBackground(color_back);

        //---------- world：跟随相机的实体绘制 ----------
        //取相机副本并叠加震动偏移：不修改 view 模块持有的相机，保证逻辑层不受表现影响
        Camera3D cam = view::camera();
        vec2 shake = effects.shake_offset();

        /*
        震动偏移来自特效模块，量纲为屏幕像素；3D 相机没有 offset 字段可叠加，
        故改把震动作用到相机的位姿上：按世界缩放反算出世界位移后同时平移
        机位与注视点，视线方向不变，画面整体平移的观感与 2D 版一致
        */
        float world_scale = view::world_scale();
        if (world_scale > 0.0f)
        {
                float inv_scale = 1.0f / world_scale;

                //屏幕向右的位移对应世界 +x，屏幕向下的位移对应世界 +y（即 3D 的 +z）
                float shift_x = shake.x * inv_scale;
                float shift_z = shake.y * inv_scale;

                cam.position.x += shift_x;
                cam.position.z += shift_z;
                cam.target.x += shift_x;
                cam.target.z += shift_z;
        }

        BeginMode3D(cam);

        //背景在最底层
        effects.draw_background();

        draw_map_border();

        //投射物本体
        if (view.projectiles != nullptr)
                draw_projectiles(*view.projectiles);

        /*
        投射物泛光与拖尾
        3D 下"底衬"式光晕会被本体的深度遮挡，故改为在本体之后叠加加性球壳与拖尾线
        */
        if (view.projectiles != nullptr)
                effects.draw_glow(*view.projectiles);

        //敌人
        if (view.enemies != nullptr)
                draw_enemies(*view.enemies);

        //玩家最上层
        if (view.hero != nullptr)
                draw_player(*view.hero);

        //粒子与冲击环压在实体之上，避免被实体轮廓遮挡
        effects.draw_world();

        EndMode3D();

        //---------- 界面层：设计坐标系的 HUD 与提示 ----------
        BeginMode2D(view::ui_camera());

        draw_hud(view);
        draw_notices(view);

        //受击红闪在最上层（压过 HUD，强化"被打中"的反馈）
        effects.draw_flash();

        EndMode2D();

        //帧率计数直接画在屏幕像素坐标上（放最后，与相机无关；受设置开关控制）
        if (config::get().render.show_fps)
                DrawFPS(view::width() - 96, 14);
}

//绘制地图边界
void Renderer::draw_map_border(void) const
{
        //以原点为中心的四边矩形边框（世界坐标；y 取略高于地面以压住网格线）
        float hw = setting::map_half_width;
        float hh = setting::map_half_height;
        constexpr float line_h = 2.0f;

        //四角点，按逆时针排列，相邻两点构成一条边
        Vector3 corner[4] = {
                Vector3{ -hw, line_h, -hh },
                Vector3{ hw, line_h, -hh },
                Vector3{ hw, line_h, hh },
                Vector3{ -hw, line_h, hh }
        };

        //内侧光带：贴地的加性光条，使边界像"能量墙"而非一条死线
        constexpr float band_width = 26.0f;
        float band_inset = band_width * 0.5f;
        BeginBlendMode(BLEND_ADDITIVE);
        draw_ground_band(vec2{ 0.0f, -hh + band_inset }, hw * 2.0f, band_width,
                fade_glow(color_border_glow, 0.10f));
        draw_ground_band(vec2{ 0.0f, hh - band_inset }, hw * 2.0f, band_width,
                fade_glow(color_border_glow, 0.10f));
        draw_ground_band(vec2{ -hw + band_inset, 0.0f }, band_width, hh * 2.0f,
                fade_glow(color_border_glow, 0.10f));
        draw_ground_band(vec2{ hw - band_inset, 0.0f }, band_width, hh * 2.0f,
                fade_glow(color_border_glow, 0.10f));
        EndBlendMode();

        //外层亮线：细圆柱沿四条边铺设，在任何俯仰角下都有稳定可见的粗细
        for (int i = 0; i < 4; i++)
                DrawCylinderEx(corner[i], corner[(i + 1) % 4], 3.0f, 3.0f, 6, color_border);

        //内层暗线：整体内移少许，双层勾边让边界更利落
        constexpr float inner_inset = 3.0f;
        Vector3 inner[4] = {
                Vector3{ -hw + inner_inset, line_h, -hh + inner_inset },
                Vector3{ hw - inner_inset, line_h, -hh + inner_inset },
                Vector3{ hw - inner_inset, line_h, hh - inner_inset },
                Vector3{ -hw + inner_inset, line_h, hh - inner_inset }
        };
        for (int i = 0; i < 4; i++)
                DrawCylinderEx(inner[i], inner[(i + 1) % 4], 1.5f, 1.5f, 6,
                        color_border_inner);
}

//绘制玩家
void Renderer::draw_player(const player& hero) const
{
        //已阵亡不绘制
        if (!hero.alive)
                return;

        //受击无敌期内以每 0.1 秒为一档闪烁（可见帧约占一半）
        if (hero.invuln > 0.0f)
        {
                int blink_slot = static_cast<int>(hero.invuln * 20.0f);
                if (blink_slot % 2 == 0)
                        return;
        }

        Vector2 center{ hero.pos.x, hero.pos.y };

        /*
        绘制顺序自下而上：地面光池与光环先落地，再画瞄准线、本体球与顶盖高光
        地面元素贴地铺开，与悬空的本体球在深度上不重叠，不会被球面遮挡
        */
        float body_r = hero.radius * 1.35f;
        float body_y = setting::hero_render_height;

        //地面发光池与描边环（加性，使玩家在密集敌群中始终显眼）
        BeginBlendMode(BLEND_ADDITIVE);
        draw_ground_pool(hero.pos, hero.radius * 2.8f, fade_glow(color_hero, 0.18f));
        EndBlendMode();
        draw_ground_ring(hero.pos, hero.radius * 2.2f, 0.0f, fade_glow(color_hero, 0.35f));

        //瞄准指示线：自本体球心沿朝向水平伸出
        Vector3 aim_from{ center.x, body_y, center.y };
        Vector3 aim_to{ center.x + hero.aim.x * 30.0f, body_y,
                center.y + hero.aim.y * 30.0f };
        DrawLine3D(aim_from, aim_to, color_aim);

        //本体球与地面轮廓环（玩家只有一个，可用较高分段保证球面圆润）
        DrawSphereEx(Vector3{ center.x, body_y, center.y }, body_r, 8, 8, color_hero);
        draw_ground_ring(hero.pos, body_r, 0.0f, color_text);

        //顶盖高光：叠一颗小亮球，形成球面受光感
        DrawSphereEx(Vector3{ center.x, body_y + body_r * 0.75f, center.y },
                body_r * 0.42f, 5, 5, color_hero_core);
}

//绘制敌人
void Renderer::draw_enemies(vector<enemy>& list) const
{
        for (enemy& foe : list)
        {
                //已回收槽位跳过
                if (!foe.valid())
                        continue;

                //按类型取色，受击期间闪白
                bool elite = (foe.kind == enemy_kind::elite);
                Color body = elite ? color_elite : color_normal;
                Color core = elite ? color_elite_core : color_normal_core;
                if (foe.flash > 0.0f)
                {
                        body = color_flash;
                        core = color_flash;
                }

                Vector2 center{ foe.pos.x, foe.pos.y };

                /*
                几何形态：上下等径的柱体表示"站立的小兵/精英"，顶面单独铺一层亮色
                小圆柱作为顶盖高光，避免与本体柱共面导致的深度闪烁
                */
                float body_h = elite ? setting::elite_render_height
                        : setting::enemy_render_height;

                //发光底衬：精英更亮更大以突出威胁等级
                BeginBlendMode(BLEND_ADDITIVE);
                draw_ground_pool(foe.pos, foe.radius * (elite ? 2.6f : 1.9f),
                        fade_glow(body, elite ? 0.22f : 0.12f));
                EndBlendMode();

                //精英在地面补一圈外环，使威胁等级一眼可辨
                if (elite)
                        draw_ground_ring(foe.pos, foe.radius + 5.0f, 0.0f, color_elite);

                //本体柱体（底面略收，模拟立柱的收分；分段数取低以控顶点开销）
                DrawCylinderEx(Vector3{ center.x, 0.0f, center.y },
                        Vector3{ center.x, body_h, center.y }, foe.radius,
                        foe.radius * 0.9f, 10, body);

                //顶盖高光
                DrawCylinderEx(Vector3{ center.x, body_h, center.y },
                        Vector3{ center.x, body_h + 1.5f, center.y }, foe.radius * 0.9f,
                        foe.radius * 0.9f, 8, core);
        }
}

//绘制投射物
void Renderer::draw_projectiles(vector<projectile>& list) const
{
        for (projectile& shot : list)
        {
                if (!shot.valid())
                        continue;

                //本体为高亮实心球；泛光与拖尾由特效模块在本体之后叠加
                Color body = (shot.owner == bullet_owner::player) ? color_shot_player
                        : color_shot_enemy;

                //弹丸为悬空小球，离地高度便于在俯视下与地面网格拉开层次
                //弹丸数量可达数百，分段数取低：半径仅 4~5 世界单位，低分段已足够圆润
                DrawSphereEx(Vector3{ shot.pos.x, setting::projectile_render_height,
                        shot.pos.y }, shot.radius, 4, 4, body);
        }
}

//绘制 HUD
void Renderer::draw_hud(const frame_view& view) const
{
        //布局高（设计单位，恒等于设计高；HUD 纵向定位据此而来）
        float layout_h = view::layout_height();

        //---------- 左上信息面板：底板 + 左侧强调条 + 三行文本 ----------
        constexpr float panel_w = 236.0f;
        constexpr float panel_h = 104.0f;
        float panel_x = hud_margin - 8.0f;
        float panel_y = 8.0f;

        DrawRectangleRounded(Rectangle{ panel_x, panel_y, panel_w, panel_h }, 0.12f, 6,
                color_panel);
        DrawRectangle(static_cast<int>(panel_x), static_cast<int>(panel_y), 4,
                static_cast<int>(panel_h), color_accent);

        //得分（面板内第一行，字号最大）
        ui_font::draw(TextFormat(text::hud_score, view.score), hud_margin + 4.0f, 16.0f,
                hud_score_size, color_text);

        //波次与击杀（面板内第二、三行）
        ui_font::draw(TextFormat(text::hud_wave, view.wave), hud_margin + 4.0f, 56.0f,
                hud_small_size, color_text_dim);
        ui_font::draw(TextFormat(text::hud_kills, view.kills), hud_margin + 4.0f, 82.0f,
                hud_small_size, color_text_dim);

        //---------- 左下生命条：圆角底槽 + 随比例变色的前景 + 刻度 ----------
        const player* hero = view.hero;
        if (hero != nullptr)
        {
                //条体尺寸（设计单位）
                constexpr float bar_width = 260.0f;
                constexpr float bar_height = 18.0f;
                float bar_x = hud_margin;
                float bar_y = layout_h - bar_height - hud_margin;

                //剩余比例（分母恒为正）
                float ratio = (hero->max_hp > 0)
                        ? static_cast<float>(hero->hp) / static_cast<float>(hero->max_hp)
                        : 0.0f;
                if (ratio < 0.0f)
                        ratio = 0.0f;
                else if (ratio > 1.0f)
                        ratio = 1.0f;

                //底槽
                DrawRectangleRounded(Rectangle{ bar_x, bar_y, bar_width, bar_height }, 0.5f, 6,
                        color_hp_back);

                //前景：生命越低越偏红（比例插值，比单纯变短更易察觉危险）
                Color front{ static_cast<unsigned char>(color_hp_low.r
                                + (color_hp_high.r - color_hp_low.r) * ratio),
                        static_cast<unsigned char>(color_hp_low.g
                                + (color_hp_high.g - color_hp_low.g) * ratio),
                        static_cast<unsigned char>(color_hp_low.b
                                + (color_hp_high.b - color_hp_low.b) * ratio), 255 };

                float fill_w = bar_width * ratio;
                if (fill_w > 0.0f)
                        DrawRectangleRounded(Rectangle{ bar_x, bar_y, fill_w, bar_height }, 0.5f, 6,
                                front);

                //刻度：每 25% 一格暗线，便于快速读数
                for (int i = 1; i <= 3; i++)
                {
                        float tick_x = bar_x + bar_width * (0.25f * i);
                        DrawLineV(Vector2{ tick_x, bar_y + 2.0f }, Vector2{ tick_x, bar_y + bar_height - 2.0f },
                                Color{ 0, 0, 0, 120 });
                }

                //外框
                DrawRectangleRoundedLinesEx(Rectangle{ bar_x, bar_y, bar_width, bar_height }, 0.5f, 6,
                        1.5f, color_text_dim);

                //数值
                ui_font::draw(TextFormat(text::hud_hp, hero->hp, hero->max_hp), bar_x,
                        bar_y - 26.0f, hud_hp_size, color_text);
        }
}

//绘制滚动提示
void Renderer::draw_notices(const frame_view& view) const
{
        if (view.notices == nullptr)
                return;

        //自右上角向下排列（设计单位）
        float right_x = view::layout_width() - hud_margin;
        float y = 52.0f;

        for (const Hud_Notice::notice& item : *view.notices)
        {
                //剩余时间不足 0.6 秒时淡出（以文字灰度近似透明度变化）
                Color tone = color_text;
                if (item.life < 0.6f)
                {
                        unsigned char level = static_cast<unsigned char>(
                                255.0f * (item.life / 0.6f));
                        tone = Color{ level, level, level, 255 };
                }

                ui_font::draw_right(item.text.c_str(), right_x, y, notice_size, tone);

                y += notice_size + 6.0f;
        }
}