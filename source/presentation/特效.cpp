#include "特效.h"
#include "常量表.h"
#include "设置数据.h"
#include "视口.h"
#include "字体.h"

/*
特效实现
全部为圆 / 线基元与加性混合，不依赖任何图像资源

坐标约定：
<1>draw_background / draw_glow / draw_world 由渲染器在 world 相机内调用，坐标为世界单位；
   世界为 2.5D 三维呈现：游戏 (x, y) 映射到 3D (x, 0, y)，地面平面为 y=0，3D 的 y 轴为高度
<2>draw_flash 由渲染器在 ui_camera 内调用，坐标按 1280x720 设计单位
<3>shake_offset 输出屏幕像素偏移，由渲染器换算为世界位移后平移世界相机位姿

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
        //同时存在的枪口迸发上限（射击间隔远大于其寿命，正常只会有一两个）
        constexpr int muzzle_cap = 32;
        //同时存在的伤害数字上限
        constexpr int damage_text_cap = 96;
        //伤害数字寿命（秒）与上浮高度（世界单位）
        constexpr float damage_text_life = 0.62f;
        constexpr float damage_text_rise = 30.0f;
        //背景星点数
        constexpr int star_count = 720;
        //受击红闪时长（秒）
        constexpr float flash_max = 0.32f;
        //升级全屏光环时长（秒）
        constexpr float level_flash_max = 0.55f;
        //枪口迸发时长（秒）：出膛是一瞬间的事，闪光必须短促，长了就变成"拖着一团光"
        constexpr float muzzle_life = 0.085f;
        //角度制转弧度
        constexpr float deg_to_rad = 0.017453292f;

        //背景网格线（地表铺上草地后网格成为参考线，故透明度压到原值的三分之一）
        constexpr Color color_grid{ 36, 48, 76, 24 };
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
        //首领死亡
        constexpr Color color_death_boss{ 235, 150, 255, 255 };
        //首领出场 / 阶段切换
        constexpr Color color_boss_fx{ 200, 120, 255, 255 };
        //首领晶棱色（与渲染器同色，用于首领死亡的第二圈冲击环）
        constexpr Color color_boss_edge{ 120, 220, 255, 255 };
        //拾取闪光
        constexpr Color color_pickup{ 140, 245, 210, 255 };
        //升级光环
        constexpr Color color_level_flash{ 150, 235, 255, 255 };
        //伤害数字（普通 / 暴击）
        constexpr Color color_damage{ 255, 238, 170, 255 };
        constexpr Color color_damage_crit{ 255, 160, 96, 255 };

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
                { engine::Event("", "", event_category_combat, event_tag_hit),
                  engine::Event("", "", event_category_combat, event_tag_death),
                  engine::Event("", "", event_category_combat, event_tag_hurt),
                  engine::Event("", "", event_category_combat, event_tag_fire),
                  engine::Event("", "", event_category_combat, event_tag_boss_spawn),
                  engine::Event("", "", event_category_combat, event_tag_boss_phase),
                  engine::Event("", "", event_category_progression, event_tag_level_up),
                  engine::Event("", "", event_category_progression, event_tag_pickup) },
                [this](shared_ptr<engine::Event> evt) { on_event(evt); })
{
        //预留容量：避免战斗高峰期粒子生成触发反复扩容
        particle_list.reserve(particle_cap);
        ring_list.reserve(ring_cap);
        muzzle_list.reserve(muzzle_cap);
        damage_list.reserve(damage_text_cap);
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

        //枪口迸发
        for (muzzle& m : muzzle_list)
                m.life -= dt;
        erase_if(muzzle_list, [](const muzzle& m) { return m.life <= 0.0f; });

        //伤害数字
        for (damage_text& d : damage_list)
                d.life -= dt;
        erase_if(damage_list, [](const damage_text& d) { return d.life <= 0.0f; });

        //红闪
        if (flash_time > 0.0f)
        {
                flash_time -= dt;
                if (flash_time < 0.0f)
                        flash_time = 0.0f;
        }

        //升级光环
        if (level_flash_time > 0.0f)
        {
                level_flash_time -= dt;
                if (level_flash_time < 0.0f)
                        level_flash_time = 0.0f;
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
        muzzle_list.clear();
        damage_list.clear();
        shake_strength = 0.0f;
        shake_clock = 0.0f;
        flash_time = 0.0f;
        level_flash_time = 0.0f;
}

//绘制背景（地面网格与星空）
void Effects::draw_background(void) const
{
        //---------- 网格：每 200 世界单位一条，极暗，只提供空间尺度参照 ----------
        constexpr float grid_step = 200.0f;
        //网格贴地铺设（地面平面为 y=0）
        constexpr float grid_y = 0.0f;

        for (float x = -setting::map_half_width; x <= setting::map_half_width; x += grid_step)
                DrawLine3D(Vector3{ x, grid_y, -setting::map_half_height },
                        Vector3{ x, grid_y, setting::map_half_height }, color_grid);

        for (float y = -setting::map_half_height; y <= setting::map_half_height; y += grid_step)
                DrawLine3D(Vector3{ -setting::map_half_width, grid_y, y },
                        Vector3{ setting::map_half_width, grid_y, y }, color_grid);

        //---------- 星空：加性混合，亮度随时间轻微起伏 ----------
        float now = static_cast<float>(GetTime());
        //星点略离地，避免与网格线同面导致的深度闪烁
        float star_y = setting::star_render_height;

        BeginBlendMode(BLEND_ADDITIVE);

        for (const star& s : star_list)
        {
                float twinkle = 0.7f + 0.3f * sinf(now * 1.6f + s.phase);
                DrawPoint3D(Vector3{ s.pos.x, star_y, s.pos.y },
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
        //弹体离地高度（与渲染器的本体球一致，光晕须与本体同心）
        float shot_y = setting::projectile_render_height;

        BeginBlendMode(BLEND_ADDITIVE);

        for (projectile& shot : list)
        {
                //已回收槽位跳过
                if (!shot.valid())
                        continue;

                bool player_side = (shot.owner == bullet_owner::player);
                Color core = player_side ? color_shot_player : color_shot_enemy;

                /*
                光晕：一层比本体更大的加性球壳，由渲染器在本体之后调用。
                球壳近半面比本体更靠近相机，能通过深度测试并加性覆盖在本体上形成泛光；
                远半面被本体挡住，故不会因"同心嵌套"而糊成一团
                */
                DrawSphereEx(Vector3{ shot.pos.x, shot_y, shot.pos.y }, shot.radius * 2.2f,
                        4, 4, fade(core, 0.24f));

                //拖尾：沿速度反方向拖出一条渐隐的三维直线
                if (!trail_on)
                        continue;

                float speed = sqrtf(shot.vel.x * shot.vel.x + shot.vel.y * shot.vel.y);
                if (speed <= 1e-3f)
                        continue;

                float length = player_side ? 40.0f : 18.0f;
                Vector3 head{ shot.pos.x, shot_y, shot.pos.y };
                Vector3 tail{ shot.pos.x - shot.vel.x / speed * length, shot_y,
                        shot.pos.y - shot.vel.y / speed * length };
                Vector3 mid{ (tail.x + head.x) * 0.5f, shot_y, (tail.z + head.z) * 0.5f };

                if (player_side)
                {
                        /*
                        玩家弹：拖尾更长、分三段由暗到亮，并随时间轻微脉动
                        脉动相位掺入弹体坐标，使同屏多发的闪烁彼此错开，
                        整片弹幕看起来是"活的"而不是一起呼吸
                        */
                        float pulse = 0.85f + 0.15f * sinf(static_cast<float>(GetTime()) * 12.0f
                                + shot.pos.x * 0.05f);

                        Vector3 quarter{ (tail.x + mid.x) * 0.5f, shot_y,
                                (tail.z + mid.z) * 0.5f };

                        DrawLine3D(tail, quarter, fade(core, 0.16f * pulse));
                        DrawLine3D(quarter, mid, fade(core, 0.34f * pulse));
                        DrawLine3D(mid, head, fade(core, 0.62f * pulse));
                        continue;
                }

                DrawLine3D(tail, mid, fade(core, 0.22f));
                DrawLine3D(mid, head, fade(core, 0.50f));
        }

        EndBlendMode();
}

//绘制粒子与冲击环
void Effects::draw_world(void) const
{
        BeginBlendMode(BLEND_ADDITIVE);

        //冲击环：贴地由内向外扩散，随寿命淡出
        for (const ring& r : ring_list)
        {
                float k = r.life / r.max_life;
                float radius = r.radius_end * (0.15f + 0.85f * (1.0f - k));
                Vector3 center{ r.pos.x, setting::ground_ring_height, r.pos.y };

                //DrawCircle3D 在 XY 平面生成圆，绕 X 轴转 90 度即平铺于地面
                DrawCircle3D(center, radius, Vector3{ 1.0f, 0.0f, 0.0f }, 90.0f,
                        fade(r.color, k));

                //较厚的环补一圈内线，形成"光带"而非单线
                if (r.thickness > 2.5f)
                        DrawCircle3D(center, radius - r.thickness * 0.5f,
                                Vector3{ 1.0f, 0.0f, 0.0f }, 90.0f, fade(r.color, k * 0.5f));
        }

        /*
        枪口迸发：自枪口沿出膛方向甩出的一小段光锥 + 原位一颗亮核，
        随寿命缩短并淡出；寿命仅 0.085 秒，故看到的永远是"刚出膛的那一瞬"
        */
        for (const muzzle& m : muzzle_list)
        {
                float k = m.life / m.max_life;
                float y = setting::hero_render_height;
                Vector3 muzzle_at{ m.pos.x, y, m.pos.y };
                Vector3 burst_to{ m.pos.x + m.dir.x * (12.0f + 16.0f * k), y,
                        m.pos.y + m.dir.y * (12.0f + 16.0f * k) };

                DrawCylinderEx(muzzle_at, burst_to, 1.2f + 6.0f * k, 0.4f, 6,
                        fade(color_shot_player, k * 0.55f));
                DrawSphereEx(muzzle_at, 2.0f + 4.0f * k, 6, 6,
                        fade(color_shot_player, k * 0.80f));
        }

        //粒子：悬空的发光小球，随寿命缩小并淡出（与地面冲击环拉开层次）
        for (const particle& p : particle_list)
        {
                float k = p.life / p.max_life;
                DrawSphereEx(Vector3{ p.pos.x, setting::particle_render_height, p.pos.y },
                        p.size * (0.45f + 0.55f * k), 4, 4, fade(p.color, k));
        }

        EndBlendMode();
}

//绘制伤害数字
void Effects::draw_damage_text(void) const
{
        //无数字或设置已关闭则直接返回（逐帧现取开关）
        if (damage_list.empty() || !config::get().render.damage_number)
                return;

        //世界坐标 → 屏幕像素：与渲染器共用同一份世界相机
        Camera3D cam = view::camera();
        float s = view::scale();
        if (s <= 0.0f)
                return;

        for (const damage_text& d : damage_list)
        {
                //k 由 1 衰减到 0
                float k = d.life / d.max_life;

                //数字悬在命中点上方一段高度（略高于粒子层），并随寿命上浮
                float rise = (1.0f - k) * damage_text_rise;
                Vector3 world{ d.pos.x, setting::particle_render_height + 22.0f + rise, d.pos.y };
                Vector2 screen = GetWorldToScreen(world, cam);

                //屏幕像素 → 设计单位（ui_camera 以 设计单位 x scale 映射到像素）
                float design_x = screen.x / s;
                float design_y = screen.y / s;

                float size = d.crit ? 26.0f : 20.0f;
                Color tone = d.crit ? color_damage_crit : color_damage;
                tone.a = static_cast<unsigned char>(255.0f * k);

                ui_font::draw_center(TextFormat("%d", d.value), design_x, design_y, size, tone);
        }
}

//绘制受击红闪与升级光环
void Effects::draw_flash(void) const
{
        float w = view::layout_width();
        float h = view::layout_height();

        //---------- 受击红闪：中央不受影响、四边较重的红晕 ----------
        if (flash_time > 0.0f)
        {
                float k = flash_time / flash_max;
                float band = h * 0.16f;

                DrawRectangle(0, 0, static_cast<int>(w), static_cast<int>(band),
                        fade(color_flash, k * 0.16f));
                DrawRectangle(0, static_cast<int>(h - band), static_cast<int>(w),
                        static_cast<int>(band), fade(color_flash, k * 0.20f));
                DrawRectangle(0, 0, static_cast<int>(w * 0.09f), static_cast<int>(h),
                        fade(color_flash, k * 0.12f));
                DrawRectangle(static_cast<int>(w * 0.91f), 0, static_cast<int>(w * 0.09f),
                        static_cast<int>(h), fade(color_flash, k * 0.12f));
        }

        //---------- 升级光环：全屏加性青白光晕（压在红闪之上，二者互不冲突）----------
        if (level_flash_time > 0.0f)
        {
                float k = level_flash_time / level_flash_max;
                float band = h * 0.12f;

                BeginBlendMode(BLEND_ADDITIVE);
                DrawRectangle(0, 0, static_cast<int>(w), static_cast<int>(h),
                        fade(color_level_flash, k * 0.14f));
                DrawRectangle(0, 0, static_cast<int>(w), static_cast<int>(band),
                        fade(color_level_flash, k * 0.24f));
                DrawRectangle(0, static_cast<int>(h - band), static_cast<int>(w),
                        static_cast<int>(band), fade(color_level_flash, k * 0.24f));
                EndBlendMode();
        }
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
void Effects::on_event(shared_ptr<engine::Event> evt)
{
        //空事件与空载荷一律忽略
        if (evt == nullptr || !evt->config.is_object())
                return;

        //命中：小簇火花（位置由战斗系统写入载荷）
        if (evt->tag == event_tag_hit)
        {
                float x = evt->config.value("pos_x", 0.0f);
                float y = evt->config.value("pos_y", 0.0f);
                //火花给足数量并略微收窄速度区间：读作"撞出一簇火星"，而非四散成雾
                burst(vec2{ x, y }, 6, color_spark, 50.0f, 170.0f, 0.16f, 0.32f);

                /*
                伤害数字：受设置开关控制（render.damage_number，逐帧现取）
                达上限即丢弃新的一条，不驱逐已有数字——表现层不该因刷屏而抖动
                */
                if (config::get().render.damage_number
                        && static_cast<int>(damage_list.size()) < damage_text_cap)
                {
                        damage_text d;
                        d.pos = vec2{ x, y };
                        d.value = evt->config.value("damage", 0);
                        d.crit = evt->config.value("crit", 0) != 0;
                        d.life = damage_text_life;
                        d.max_life = damage_text_life;
                        damage_list.push_back(d);
                }
        }
        //击杀：按类型给出差异化的爆散与冲击环
        else if (evt->tag == event_tag_death)
        {
                float x = evt->config.value("pos_x", 0.0f);
                float y = evt->config.value("pos_y", 0.0f);
                string kind = evt->config.value("target_kind", string("normal"));

                if (kind == "boss")
                {
                        //首领：大范围爆散 + 双重冲击环 + 强震
                        burst(vec2{ x, y }, 44, color_death_boss, 120.0f, 460.0f, 0.40f, 0.90f);
                        spawn_ring(vec2{ x, y }, 210.0f, 9.0f, color_death_boss, 0.70f);
                        spawn_ring(vec2{ x, y }, 120.0f, 5.0f, color_boss_edge, 0.45f);
                        trigger_shake(20.0f);
                }
                else if (kind == "elite")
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
        //玩家出膛：枪口迸发（位置与朝向由武器系统写入载荷）
        else if (evt->tag == event_tag_fire)
        {
                float x = evt->config.value("pos_x", 0.0f);
                float y = evt->config.value("pos_y", 0.0f);
                vec2 dir{ evt->config.value("aim_x", 1.0f), evt->config.value("aim_y", 0.0f) };

                spawn_muzzle(vec2{ x, y }, dir);
        }
        //拾取经验：原地一小簇青绿闪光（位置由成长系统写入载荷）
        else if (evt->tag == event_tag_pickup)
        {
                float x = evt->config.value("pos_x", 0.0f);
                float y = evt->config.value("pos_y", 0.0f);

                burst(vec2{ x, y }, 4, color_pickup, 40.0f, 130.0f, 0.12f, 0.24f);
        }
        //升级：全屏加性光环（位置上没有可用的实体引用，故做成全屏反馈）
        else if (evt->tag == event_tag_level_up)
        {
                level_flash_time = level_flash_max;
        }
        //首领出场：大冲击环 + 爆散 + 强震（位置由波次系统写入载荷）
        else if (evt->tag == event_tag_boss_spawn)
        {
                float x = evt->config.value("pos_x", 0.0f);
                float y = evt->config.value("pos_y", 0.0f);

                burst(vec2{ x, y }, 34, color_boss_fx, 100.0f, 400.0f, 0.35f, 0.80f);
                spawn_ring(vec2{ x, y }, 240.0f, 8.0f, color_boss_fx, 0.75f);
                trigger_shake(16.0f);
        }
        //首领阶段切换：原地一圈扩散环（位置由 Boss 系统写入载荷）
        else if (evt->tag == event_tag_boss_phase)
        {
                float x = evt->config.value("pos_x", 0.0f);
                float y = evt->config.value("pos_y", 0.0f);

                burst(vec2{ x, y }, 18, color_boss_fx, 80.0f, 300.0f, 0.25f, 0.55f);
                spawn_ring(vec2{ x, y }, 180.0f, 6.0f, color_boss_fx, 0.55f);
                trigger_shake(12.0f);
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

//生成一次枪口迸发
void Effects::spawn_muzzle(const vec2& pos, const vec2& dir)
{
        if (static_cast<int>(muzzle_list.size()) >= muzzle_cap)
                return;

        muzzle m;
        m.pos = pos;
        m.dir = vec_normalize(dir);

        //朝向退化（零向量）时兜底为 +X，避免光锥长度为零而看不见
        if (m.dir.x == 0.0f && m.dir.y == 0.0f)
                m.dir = vec2{ 1.0f, 0.0f };

        m.life = muzzle_life;
        m.max_life = muzzle_life;

        muzzle_list.push_back(m);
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