#include "渲染器.h"
#include "常量表.h"
#include "设置数据.h"
#include "界面文案.h"
#include "视口.h"
#include "字体.h"

/*
渲染器实现
全部绘制为圆/线/矩形基元，不依赖任何图像资源

坐标系约定：
<1>世界实体与地图边界 → BeginMode2D(渲染用相机)，坐标为世界单位；
   该相机为 view::camera() 的副本，额外叠加特效模块给出的震动偏移
<2>HUD / 提示 / 受击红闪 → BeginMode2D(view::ui_camera())，坐标一律按 1280x720 设计单位
<3>帧率计数由 raylib 直接画在屏幕像素坐标上（DrawFPS 不吃相机矩阵），故放在最后

绘制层次（自下而上）：
背景星空与网格 → 地图边界 → 投射物光晕拖尾 → 投射物本体 → 敌人 → 玩家
→ 粒子与冲击环 → HUD → 滚动提示 → 受击红闪 → 帧率计数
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
        Camera2D cam = view::camera();
        vec2 shake = effects.shake_offset();
        cam.offset.x += shake.x;
        cam.offset.y += shake.y;

        BeginMode2D(cam);

        //背景在最底层
        effects.draw_background();

        draw_map_border();

        //投射物光晕与拖尾（本体的发光底衬，须先于实体本体绘制）
        if (view.projectiles != nullptr)
                effects.draw_glow(*view.projectiles);

        //投射物本体
        if (view.projectiles != nullptr)
                draw_projectiles(*view.projectiles);

        //敌人
        if (view.enemies != nullptr)
                draw_enemies(*view.enemies);

        //玩家最上层
        if (view.hero != nullptr)
                draw_player(*view.hero);

        //粒子与冲击环压在实体之上，避免被实体轮廓遮挡
        effects.draw_world();

        EndMode2D();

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
        //以原点为中心的四边矩形边框（世界坐标）
        float w = setting::map_half_width * 2.0f;
        float h = setting::map_half_height * 2.0f;
        Rectangle frame{ -setting::map_half_width, -setting::map_half_height, w, h };

        //内侧光带：加性混合的粗线，使边界像"能量墙"而非一条死线
        BeginBlendMode(BLEND_ADDITIVE);
        DrawRectangleLinesEx(frame, 12.0f, fade_glow(color_border_glow, 0.10f));
        EndBlendMode();

        //外层亮线 + 内层暗线：双层勾边让边界更利落
        DrawRectangleLinesEx(frame, 4.0f, color_border);
        DrawRectangleLinesEx(Rectangle{ -setting::map_half_width + 3.0f,
                -setting::map_half_height + 3.0f, w - 6.0f, h - 6.0f }, 1.5f,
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

        //瞄准指示线（当前朝向）
        Vector2 aim_end{ hero.pos.x + hero.aim.x * 30.0f, hero.pos.y + hero.aim.y * 30.0f };
        DrawLineV(center, aim_end, color_aim);

        //发光：加性外晕，使玩家在密集敌群中始终显眼
        BeginBlendMode(BLEND_ADDITIVE);
        DrawCircleV(center, hero.radius * 2.6f, fade_glow(color_hero, 0.16f));
        DrawCircleV(center, hero.radius * 1.5f, fade_glow(color_hero, 0.30f));
        EndBlendMode();

        //本体与描边
        DrawCircleV(center, hero.radius, color_hero);
        DrawCircleLinesV(center, hero.radius, color_text);

        //内芯高光：偏左上一点，形成球面受光感
        DrawCircleV(Vector2{ center.x - hero.radius * 0.3f, center.y - hero.radius * 0.3f },
                hero.radius * 0.42f, color_hero_core);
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

                //发光底衬：精英更亮以突出威胁等级
                BeginBlendMode(BLEND_ADDITIVE);
                DrawCircleV(center, foe.radius * (elite ? 2.4f : 1.8f),
                        fade_glow(body, elite ? 0.22f : 0.12f));
                EndBlendMode();

                //本体
                DrawCircleV(center, foe.radius, body);

                //精英加一圈外环，使威胁等级一眼可辨
                if (elite)
                        DrawCircleLinesV(center, foe.radius + 5.0f, color_elite);

                //内芯高光
                DrawCircleV(Vector2{ center.x - foe.radius * 0.28f, center.y - foe.radius * 0.28f },
                        foe.radius * 0.34f, core);
        }
}

//绘制投射物
void Renderer::draw_projectiles(vector<projectile>& list) const
{
        for (projectile& shot : list)
        {
                if (!shot.valid())
                        continue;

                //本体已是高亮实心，光晕与拖尾由特效模块在底层补足
                Color body = (shot.owner == bullet_owner::player) ? color_shot_player
                        : color_shot_enemy;

                DrawCircleV(Vector2{ shot.pos.x, shot.pos.y }, shot.radius, body);
                //细描边，使弹丸边缘在任何底色上都清晰
                DrawCircleLinesV(Vector2{ shot.pos.x, shot.pos.y }, shot.radius + 0.6f,
                        color_text);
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