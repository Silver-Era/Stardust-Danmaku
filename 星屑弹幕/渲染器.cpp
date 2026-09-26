#include "渲染器.h"
#include "常量表.h"

/*
渲染器实现
全部绘制为圆/线/矩形基元，不依赖任何图像资源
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
}

//构造
Renderer::Renderer(void) = default;

//绘制游玩画面
void Renderer::draw_play(const frame_view& view) const
{
        //底色
        ClearBackground(color_back);

        //投射物在最底层，避免遮挡实体轮廓
        if (view.projectiles != nullptr)
                draw_projectiles(*view.projectiles);

        //敌人
        if (view.enemies != nullptr)
                draw_enemies(*view.enemies);

        //玩家最上层
        if (view.hero != nullptr)
                draw_player(*view.hero);

        //HUD 与提示
        draw_hud(view);
        draw_notices(view);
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
        //得分（左上）
        DrawText(TextFormat("SCORE %d", view.score), 18, 14, 30, color_text);

        //波次与击杀（得分下方）
        DrawText(TextFormat("WAVE %d", view.wave), 18, 52, 20, color_text_dim);
        DrawText(TextFormat("KILLS %d", view.kills), 18, 78, 20, color_text_dim);

        //生命条（左下）
        const player* hero = view.hero;
        if (hero != nullptr)
        {
                //条体尺寸
                constexpr int bar_width = 260;
                constexpr int bar_height = 18;
                constexpr int bar_x = 18;
                int bar_y = setting::view_height - bar_height - 18;

                //剩余比例（分母恒为正）
                float ratio = (hero->max_hp > 0)
                        ? static_cast<float>(hero->hp) / static_cast<float>(hero->max_hp)
                        : 0.0f;
                if (ratio < 0.0f)
                        ratio = 0.0f;

                //底槽与前景
                DrawRectangle(bar_x, bar_y, bar_width, bar_height, color_hp_back);
                DrawRectangle(bar_x, bar_y, static_cast<int>(bar_width * ratio), bar_height,
                        color_hp_front);
                DrawRectangleLines(bar_x, bar_y, bar_width, bar_height, color_text_dim);

                //数值
                DrawText(TextFormat("HP %d / %d", hero->hp, hero->max_hp), bar_x,
                        bar_y - 24, 20, color_text);
        }

        //帧率（右上）
        DrawFPS(setting::view_width - 96, 14);
}

//绘制滚动提示
void Renderer::draw_notices(const frame_view& view) const
{
        if (view.notices == nullptr)
                return;

        //自右上角向下排列
        int y = 52;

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

                //右对齐：按字号估算文本宽度
                constexpr int font_size = 22;
                int text_width = MeasureText(item.text.c_str(), font_size);
                DrawText(item.text.c_str(), setting::view_width - text_width - 18, y, font_size, tone);

                y += font_size + 6;
        }
}