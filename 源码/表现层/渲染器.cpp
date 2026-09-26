#include "渲染器.h"
#include "常量表.h"
#include "界面文案.h"
#include "视口.h"
#include "字体.h"

/*
渲染器实现
全部绘制为圆/线/矩形基元，不依赖任何图像资源

坐标系约定：
<1>世界实体与地图边界 → BeginMode2D(view::camera())，坐标为世界单位
<2>HUD / 提示 / 帧率计数 → BeginMode2D(view::ui_camera())，坐标一律按 1280x720 设计单位
<3>帧率计数由 raylib 直接画在屏幕像素坐标上（DrawFPS 不吃相机矩阵），故放在最后
*/

using namespace Gluttonous_Snake;

//配色约定（集中在此，便于统一调色）
namespace
{
        //背景
        constexpr Color color_back{ 12, 14, 24, 255 };
        //玩家本体
        constexpr Color color_hero{ 90, 220, 255, 255 };
        //玩家瞄准指示
        constexpr Color color_aim{ 60, 120, 160, 255 };
        //小兵
        constexpr Color color_normal{ 235, 80, 90, 255 };
        //精英
        constexpr Color color_elite{ 200, 110, 235, 255 };
        //受击闪白
        constexpr Color color_flash{ 255, 255, 255, 255 };
        //玩家弹丸
        constexpr Color color_shot_player{ 255, 232, 120, 255 };
        //敌弹
        constexpr Color color_shot_enemy{ 255, 110, 190, 255 };
        //生命条底
        constexpr Color color_hp_back{ 60, 24, 30, 255 };
        //生命条前景
        constexpr Color color_hp_front{ 120, 230, 140, 255 };
        //HUD 主文字
        constexpr Color color_text{ 226, 232, 245, 255 };
        //HUD 次文字
        constexpr Color color_text_dim{ 140, 152, 178, 255 };
        //地图边界线
        constexpr Color color_border{ 46, 58, 88, 255 };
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
Renderer::Renderer(void) = default;

//绘制游玩画面
void Renderer::draw_play(const frame_view& view) const
{
        //底色（在所有相机之外清屏，避免被相机矩阵二次变换）
        ClearBackground(color_back);

        //---------- 世界层：跟随相机的实体绘制 ----------
        BeginMode2D(view::camera());

        draw_map_border();

        //投射物在最底层，避免遮挡实体轮廓
        if (view.projectiles != nullptr)
                draw_projectiles(*view.projectiles);

        //敌人
        if (view.enemies != nullptr)
                draw_enemies(*view.enemies);

        //玩家最上层
        if (view.hero != nullptr)
                draw_player(*view.hero);

        EndMode2D();

        //---------- 界面层：设计坐标系的 HUD 与提示 ----------
        BeginMode2D(view::ui_camera());

        draw_hud(view);
        draw_notices(view);

        EndMode2D();

        //帧率计数直接画在屏幕像素坐标上（放最后，与相机无关）
        DrawFPS(view::width() - 96, 14);
}

//绘制地图边界
void Renderer::draw_map_border(void) const
{
        //以原点为中心的四边矩形边框（世界坐标）
        DrawRectangleLinesEx(Rectangle{ -setting::map_half_width, -setting::map_half_height,
                setting::map_half_width * 2.0f, setting::map_half_height * 2.0f }, 4.0f,
                color_border);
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
        Vector2 aim_end{ hero.pos.x + hero.aim.x * 26.0f, hero.pos.y + hero.aim.y * 26.0f };
        DrawLineV(center, aim_end, color_aim);

        //本体与描边
        DrawCircleV(center, hero.radius, color_hero);
        DrawCircleLinesV(center, hero.radius, color_text);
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
                Color body = (foe.kind == enemy_kind::elite) ? color_elite : color_normal;
                if (foe.flash > 0.0f)
                        body = color_flash;

                Vector2 center{ foe.pos.x, foe.pos.y };

                //精英加一圈外环，使威胁等级一眼可辨
                if (foe.kind == enemy_kind::elite)
                        DrawCircleLinesV(center, foe.radius + 4.0f, color_elite);

                DrawCircleV(center, foe.radius, body);
        }
}

//绘制投射物
void Renderer::draw_projectiles(vector<projectile>& list) const
{
        for (projectile& shot : list)
        {
                if (!shot.valid())
                        continue;

                Color body = (shot.owner == bullet_owner::player) ? color_shot_player
                        : color_shot_enemy;

                DrawCircleV(Vector2{ shot.pos.x, shot.pos.y }, shot.radius, body);
        }
}

//绘制 HUD
void Renderer::draw_hud(const frame_view& view) const
{
        //布局高（设计单位，恒等于设计高；HUD 纵向定位据此而来）
        float layout_h = view::layout_height();

        //得分（左上）
        ui_font::draw(TextFormat(text::hud_score, view.score), hud_margin, 14.0f,
                hud_score_size, color_text);

        //波次与击杀（得分下方）
        ui_font::draw(TextFormat(text::hud_wave, view.wave), hud_margin, 52.0f,
                hud_small_size, color_text_dim);
        ui_font::draw(TextFormat(text::hud_kills, view.kills), hud_margin, 78.0f,
                hud_small_size, color_text_dim);

        //生命条（左下）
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

                //底槽与前景
                DrawRectangle(static_cast<int>(bar_x), static_cast<int>(bar_y),
                        static_cast<int>(bar_width), static_cast<int>(bar_height), color_hp_back);
                DrawRectangle(static_cast<int>(bar_x), static_cast<int>(bar_y),
                        static_cast<int>(bar_width * ratio), static_cast<int>(bar_height),
                        color_hp_front);
                DrawRectangleLines(static_cast<int>(bar_x), static_cast<int>(bar_y),
                        static_cast<int>(bar_width), static_cast<int>(bar_height), color_text_dim);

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