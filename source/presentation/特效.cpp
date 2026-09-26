#include "特效.h"
#include "常量表.h"
#include "设置数据.h"
#include "视口.h"

/*
特效实现
全部为圆 / 线基元与加性混合，不依赖任何图像资源

坐标约定：
<1>draw_background / draw_glow / draw_world 由渲染器在 world 相机内调用，坐标为世界单位
<2>draw_flash 由渲染器在 ui_camera 内调用，坐标按 1280x720 设计单位
<3>shake_offset 输出屏幕像素偏移，由渲染器叠加到相机 offset 上

容量上限：粒子与冲击环均设硬上限，超出即丢弃新请求，
避免长时间游玩后粒子堆积拖慢帧率（表现层不该影响逻辑帧稳定性）
*/

using namespace Stardust_Barrage;

//容量与表现常量
namespace
{
        //粒子数上限
        constexpr int particle_cap = 900;
        //同时存在的冲击环上限
        constexpr int ring_cap = 64;
        //背景星点数
        constexpr int star_count = 720;
        //受击红闪时长（秒）
        constexpr float flash_max = 0.32f;
        //角度制转弧度
        constexpr float deg_to_rad = 0.017453292f;

        //背景网格线
        constexpr Color color_grid{ 36, 48, 76, 70 };
        //星点色
        constexpr Color color_star{ 200, 214, 255, 255 };
        //玩家弹色（与渲染器一致，用于光晕与拖尾）
        constexpr Color color_shot_player{ 255, 232, 120, 255 };
        //敌弹色
        constexpr Color color_shot_enemy{ 255, 110, 190, 255 };
        //受击红闪色
        constexpr Color color_flash{ 255, 60, 70, 255 };
        //命中火花
        constexpr Color color_spark{ 255, 238, 170, 255 };
        //小兵死亡
        constexpr Color color_death_normal{ 255, 140, 140, 255 };
        //精英死亡
        constexpr Color color_death_elite{ 220, 150, 255, 255 };

        //按比例缩放 alpha（t 为 1 时保持原值）
        inline Color fade(const Color& base, float t)
        {
                if (t < 0.0f)
                        t = 0.0f;
                else if (t > 1.0f)
                        t = 1.0f;

                return Color{ base.r, base.g, base.b,
                        static_cast<unsigned char>(base.a * t) };
        }
}

//接入事件总线
Effects::Effects(engine::Event_Broker& broker)
        : node(broker, "Effects",
                { engine::event("", "", event_category_combat, event_tag_hit),
                  engine::event("", "", event_category_combat, event_tag_death),
                  engine::event("", "", event_category_combat, event_tag_hurt) },
                [this](shared_ptr<engine::event> evt) { on_event(evt); })
{
        //预留容量：避免战斗高峰期粒子生成触发反复扩容
        particle_list.reserve(particle_cap);
        ring_list.reserve(ring_cap);
        star_list.reserve(star_count);

        //背景星点：铺满整张地图，位置一次性确定，此后不再变动
        for (int i = 0; i < star_count; i++)
        {
                star s;
                //横纵各自在整张地图范围内取值（先取 [0, 2*半宽]，再平移半个地图）
                s.pos.x = static_cast<float>(rng(0, static_cast<int64_t>(setting::map_half_width * 2.0f)))
                        - setting::map_half_width;
                s.pos.y = static_cast<float>(rng(0, static_cast<int64_t>(setting::map_half_height * 2.0f)))
                        - setting::map_half_height;
                s.size = 0.8f + 1.4f * (static_cast<float>(rng(0, 1000)) / 1000.0f);
                s.level = static_cast<unsigned char>(90 + rng(0, 110));
                s.phase = static_cast<float>(rng(0, 628)) / 100.0f;
                star_list.push_back(s);
        }
}

//推进一帧
void Effects::advance(float dt)
{
        //粒子：位移 + 阻尼 + 寿命衰减
        for (particle& p : particle_list)
        {
                p.life -= dt;
                p.pos += p.vel * dt;
                //每秒衰减约 2.6 倍速度，使火花迅速铺开后停住，而非匀速飞散
                p.vel = p.vel * (1.0f - 2.6f * dt);
        }
        erase_if(particle_list, [](const particle& p) { return p.life <= 0.0f; });

        //冲击环
        for (ring& r : ring_list)
                r.life -= dt;
        erase_if(ring_list, [](const ring& r) { return r.life <= 0.0f; });

        //红闪
        if (flash_time > 0.0f)
        {
                flash_time -= dt;
                if (flash_time < 0.0f)
                        flash_time = 0.0f;
        }

        //震动：指数衰减叠加线性收敛，使强震快速回落到零而不拖尾
        if (shake_strength > 0.0f)
        {
                shake_clock += dt;
                shake_strength -= (shake_strength * 6.0f + 6.0f) * dt;
                if (shake_strength < 0.0f)
                        shake_strength = 0.0f;
        }
}

//清空全部活动特效
void Effects::reset(void)
{
        particle_list.clear();
        ring_list.clear();
        shake_strength = 0.0f;
        shake_clock = 0.0f;
        flash_time = 0.0f;
}

//绘制背景（星空与网格）
void Effects::draw_background(void) const
{
        //---------- 网格：每 200 世界单位一条，极暗，只提供空间尺度参照 ----------
        constexpr float grid_step = 200.0f;

        for (float x = -setting::map_half_width; x <= setting::map_half_width; x += grid_step)
                DrawLineV(Vector2{ x, -setting::map_half_height },
                        Vector2{ x, setting::map_half_height }, color_grid);

        for (float y = -setting::map_half_height; y <= setting::map_half_height; y += grid_step)
                DrawLineV(Vector2{ -setting::map_half_width, y },
                        Vector2{ setting::map_half_width, y }, color_grid);

        //---------- 星空：加性混合，亮度随时间轻微起伏 ----------
        float now = static_cast<float>(GetTime());

        BeginBlendMode(BLEND_ADDITIVE);

        for (const star& s : star_list)
        {
                float twinkle = 0.7f + 0.3f * sinf(now * 1.6f + s.phase);
                DrawCircleV(Vector2{ s.pos.x, s.pos.y }, s.size,
                        Color{ color_star.r, color_star.g, color_star.b,
                                static_cast<unsigned char>(s.level * twinkle) });
        }

        EndBlendMode();
}

//绘制投射物光晕与拖尾
void Effects::draw_glow(vector<projectile>& list) const
{
        //拖尾开关（逐帧现取，设置一改下一帧即变）
        bool trail_on = config::get().render.bullet_trail;

        BeginBlendMode(BLEND_ADDITIVE);

        for (projectile& shot : list)
        {
                //已回收槽位跳过
                if (!shot.valid())
                        continue;

                bool player_side = (shot.owner == bullet_owner::player);
                Color core = player_side ? color_shot_player : color_shot_enemy;

                //光晕：两层递减，形成中心亮、外围弥散的发光感
                DrawCircleV(Vector2{ shot.pos.x, shot.pos.y }, shot.radius * 3.4f,
                        fade(core, 0.20f));
                DrawCircleV(Vector2{ shot.pos.x, shot.pos.y }, shot.radius * 1.9f,
                        fade(core, 0.45f));

                //拖尾：沿速度反方向拖出一条渐隐线
                if (!trail_on)
                        continue;

                float speed = sqrtf(shot.vel.x * shot.vel.x + shot.vel.y * shot.vel.y);
                if (speed <= 1e-3f)
                        continue;

                float length = player_side ? 28.0f : 18.0f;
                Vector2 head{ shot.pos.x, shot.pos.y };
                Vector2 tail{ shot.pos.x - shot.vel.x / speed * length,
                        shot.pos.y - shot.vel.y / speed * length };
                Vector2 mid{ (tail.x + head.x) * 0.5f, (tail.y + head.y) * 0.5f };

                DrawLineEx(tail, mid, shot.radius * 1.7f, fade(core, 0.22f));
                DrawLineEx(mid, head, shot.radius * 1.1f, fade(core, 0.50f));
        }

        EndBlendMode();
}

//绘制粒子与冲击环
void Effects::draw_world(void) const
{
        BeginBlendMode(BLEND_ADDITIVE);

        //冲击环：由内向外扩散，随寿命淡出
        for (const ring& r : ring_list)
        {
                float k = r.life / r.max_life;
                float radius = r.radius_end * (0.15f + 0.85f * (1.0f - k));

                DrawCircleLinesV(Vector2{ r.pos.x, r.pos.y }, radius, fade(r.color, k));

                //较厚的环补一圈内线，形成"光带"而非单线
                if (r.thickness > 2.5f)
                        DrawCircleLinesV(Vector2{ r.pos.x, r.pos.y },
                                radius - r.thickness * 0.5f, fade(r.color, k * 0.5f));
        }

        //粒子：随寿命缩小并淡出
        for (const particle& p : particle_list)
        {
                float k = p.life / p.max_life;
                DrawCircleV(Vector2{ p.pos.x, p.pos.y }, p.size * (0.45f + 0.55f * k),
                        fade(p.color, k));
        }

        EndBlendMode();
}

//绘制受击红闪
void Effects::draw_flash(void) const
{
        if (flash_time <= 0.0f)
                return;

        float k = flash_time / flash_max;
        float w = view::layout_width();
        float h = view::layout_height();

        //中央不受影响、四边较重的红晕：用四条边带近似，比整屏纯色更克制
        float band = h * 0.16f;

        DrawRectangle(0, 0, static_cast<int>(w), static_cast<int>(band), fade(color_flash, k * 0.16f));
        DrawRectangle(0, static_cast<int>(h - band), static_cast<int>(w), static_cast<int>(band),
                fade(color_flash, k * 0.20f));
        DrawRectangle(0, 0, static_cast<int>(w * 0.09f), static_cast<int>(h), fade(color_flash, k * 0.12f));
        DrawRectangle(static_cast<int>(w * 0.91f), 0, static_cast<int>(w * 0.09f), static_cast<int>(h),
                fade(color_flash, k * 0.12f));
}

//当前相机震动偏移
vec2 Effects::shake_offset(void) const
{
        //开关关闭或已衰减完则无偏移
        if (shake_strength <= 0.0f || !config::get().render.screen_shake)
                return vec2{ 0.0f, 0.0f };

        //两个不同频率的正弦交错，避免震动呈规则往复而被一眼看穿
        return vec2{ sinf(shake_clock * 62.0f) * shake_strength,
                cosf(shake_clock * 47.0f) * shake_strength * 0.85f };
}

//事件处理
void Effects::on_event(shared_ptr<engine::event> evt)
{
        //空事件与空载荷一律忽略
        if (evt == nullptr || !evt->config.is_object())
                return;

        //命中：小簇火花（位置由战斗系统写入载荷）
        if (evt->tag == event_tag_hit)
        {
                float x = evt->config.value("pos_x", 0.0f);
                float y = evt->config.value("pos_y", 0.0f);
                burst(vec2{ x, y }, 4, color_spark, 40.0f, 160.0f, 0.14f, 0.30f);
        }
        //击杀：按类型给出差异化的爆散与冲击环
        else if (evt->tag == event_tag_death)
        {
                float x = evt->config.value("pos_x", 0.0f);
                float y = evt->config.value("pos_y", 0.0f);
                bool elite = evt->config.value("target_kind", string("normal")) == "elite";

                if (elite)
                {
                        burst(vec2{ x, y }, 22, color_death_elite, 80.0f, 320.0f, 0.28f, 0.62f);
                        spawn_ring(vec2{ x, y }, 92.0f, 6.0f, color_death_elite, 0.48f);
                        trigger_shake(11.0f);
                }
                else
                {
                        burst(vec2{ x, y }, 8, color_death_normal, 50.0f, 200.0f, 0.18f, 0.40f);
                        spawn_ring(vec2{ x, y }, 34.0f, 3.0f, color_death_normal, 0.26f);
                        trigger_shake(3.0f);
                }
        }
        //玩家受击：震动 + 红闪
        else if (evt->tag == event_tag_hurt)
        {
                trigger_shake(10.0f);
                flash_time = flash_max;
        }
}

//生成一簇粒子
void Effects::burst(const vec2& pos, int count, Color color, float speed_min,
        float speed_max, float life_min, float life_max)
{
        //粒子开关关闭时不生成（连生成也省去，避免无谓的容器增长）
        if (!config::get().render.hit_particle)
                return;

        for (int i = 0; i < count; i++)
        {
                //达到上限即停止，不驱逐已有粒子
                if (static_cast<int>(particle_list.size()) >= particle_cap)
                        return;

                float angle = static_cast<float>(rng(0, 3599)) * 0.1f * deg_to_rad;
                float speed = speed_min + (speed_max - speed_min)
                        * (static_cast<float>(rng(0, 1000)) / 1000.0f);
                float life = life_min + (life_max - life_min)
                        * (static_cast<float>(rng(0, 1000)) / 1000.0f);

                particle p;
                p.pos = pos;
                p.vel = vec2{ cosf(angle) * speed, sinf(angle) * speed };
                p.life = life;
                p.max_life = life;
                p.size = 1.6f + 2.4f * (static_cast<float>(rng(0, 1000)) / 1000.0f);
                p.color = color;

                particle_list.push_back(p);
        }
}

//生成一个扩散冲击环
void Effects::spawn_ring(const vec2& pos, float radius_end, float thickness, Color color,
        float life)
{
        //与粒子同开关（同属"命中粒子"表现）
        if (!config::get().render.hit_particle)
                return;

        if (static_cast<int>(ring_list.size()) >= ring_cap)
                return;

        ring r;
        r.pos = pos;
        r.life = life;
        r.max_life = life;
        r.radius_end = radius_end;
        r.thickness = thickness;
        r.color = color;

        ring_list.push_back(r);
}

//触发相机震动
void Effects::trigger_shake(float strength)
{
        //开关关闭时不产生震动
        if (!config::get().render.screen_shake)
                return;

        //取较强的一次，不做叠加：连续受击不应把画面晃到无法辨认
        if (strength > shake_strength)
                shake_strength = strength;
}