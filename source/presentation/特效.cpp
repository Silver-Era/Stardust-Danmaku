#include "特效.h"
#include "常量表.h"
#include "配色.h"
#include "设置数据.h"
#include "视口.h"
#include "渲染上下文.h"

/*
特效实现
全部为程序化几何与加性混合，不依赖任何图像资源

坐标约定：
<1>draw_background / draw_glow / draw_world 由渲染器在三维场景内调用，坐标为世界单位；
   世界为 2.5D 三维呈现：游戏 (x, y) 映射到 3D (x, 0, y)，地面平面为 y=0，3D 的 y 轴为高度
<2>draw_damage_text / draw_flash 由渲染器在 UI 绘制回调内调用，坐标按 1280x720 设计单位
<3>shake_offset 输出屏幕像素偏移，由渲染器换算为世界位移后平移相机位姿

文件组织（被依赖者在前）：
一、容量上限与配色（匿名命名空间）
二、构造与复位（事件订阅 + 背景星点布点）
三、推进与状态查询
四、特效生成器（粒子簇 / 冲击闪光 / 冲击环 / 枪口迸发 / 震动）
五、事件处理（依赖第四节生成器）
六、绘制（背景 / 弹体光晕 / 世界特效 / 伤害数字 / 红闪）

容量上限：粒子与冲击环均设硬上限，超出即丢弃新请求，
避免长时间游玩后粒子堆积拖慢帧率（表现层不该影响逻辑帧稳定性）
*/

using namespace Stardust_Barrage;

//========================================================================
// 一、容量上限与配色
//========================================================================
namespace
{
        //粒子数上限
        constexpr int particle_cap = 900;
        //同时存在的冲击环上限
        constexpr int ring_cap = 64;
        //同时存在的枪口迸发上限（射击间隔远大于其寿命，正常只会有一两个）
        constexpr int muzzle_cap = 32;
        //同时存在的命中冲击闪光上限
        constexpr int impact_cap = 64;
        //同时存在的伤害数字上限
        constexpr int damage_text_cap = 96;
        //伤害数字寿命（秒）与上浮高度（世界单位）
        constexpr float damage_text_life = 0.62f;
        constexpr float damage_text_rise = 30.0f;
        //背景星点数（地图放大十倍，按面积同比加密）
        constexpr int star_count = 2600;
        //受击红闪时长（秒）
        constexpr float flash_max = 0.32f;
        //升级全屏光环时长（秒）
        constexpr float level_flash_max = 0.55f;
        //枪口迸发时长（秒）
        constexpr float muzzle_life = 0.085f;
        //角度制转弧度
        constexpr float deg_to_rad = 0.017453292f;
        //圆周率
        constexpr float pi = numbers::pi_v<float>;

        //背景网格线（极淡灰蓝，只作空间尺度参照）
        constexpr Color color_grid = palette::fx_grid;
        //星点色（冷白）
        constexpr Color color_star = palette::fx_star;
        //玩家弹色（与渲染器一致，用于光晕与拖尾）
        constexpr Color color_shot_player = palette::shot_player;
        //敌弹色
        constexpr Color color_shot_enemy = palette::shot_enemy;
        //受击红闪色
        constexpr Color color_flash = palette::fx_flash;
        //命中火花（暖白）
        constexpr Color color_spark = palette::fx_spark;
        //小兵死亡（珊瑚）
        constexpr Color color_death_normal = palette::fx_death_normal;
        //精英死亡（紫）
        constexpr Color color_death_elite = palette::fx_death_elite;
        //射手死亡（青绿）
        constexpr Color color_death_ranged = palette::fx_death_ranged;
        //自爆兵死亡（橙黄，爆裂感）
        constexpr Color color_death_bomber = palette::fx_death_bomber;
        //首领死亡（深红提亮）
        constexpr Color color_death_boss = palette::fx_death_boss;
        //首领出场 / 阶段切换
        constexpr Color color_boss_fx = palette::fx_boss;
        //首领晶棱色
        constexpr Color color_boss_edge = palette::fx_boss_edge;
        //拾取闪光（淡绿）
        constexpr Color color_pickup = palette::fx_pickup;
        //升级光环（白）
        constexpr Color color_level_flash = palette::fx_level;
        //伤害数字（普通 / 暴击）
        constexpr Color color_damage = palette::fx_damage;
        constexpr Color color_damage_crit = palette::fx_damage_crit;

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

        //把一组（位置 / 偏航 / 俯仰 / 缩放）写入实例变换数组
        void append_transform(std::vector<float>& target, const float position[3],
                float yaw, float pitch, const float scale[3])
        {
                float transform[16];
                render_ctx::transform_build(transform, position, yaw, pitch, 0.0f, scale);
                target.insert(target.end(), transform, transform + 16);
        }
}

//========================================================================
// 二、构造与复位
//========================================================================

//接入事件总线
Effects::Effects(SilverEngine::Event_Broker& broker)
        : node(broker, "Effects",
                { SilverEngine::Event("", "", event_category_combat, event_tag_hit),
                  SilverEngine::Event("", "", event_category_combat, event_tag_death),
                  SilverEngine::Event("", "", event_category_combat, event_tag_hurt),
                  SilverEngine::Event("", "", event_category_combat, event_tag_fire),
                  SilverEngine::Event("", "", event_category_combat, event_tag_boss_spawn),
                  SilverEngine::Event("", "", event_category_combat, event_tag_boss_phase),
                  SilverEngine::Event("", "", event_category_progression, event_tag_level_up),
                  SilverEngine::Event("", "", event_category_progression, event_tag_pickup) },
                [this](shared_ptr<SilverEngine::Event> evt)
                {
                        //回调穿越引擎分发层：载荷类型不符等异常一旦抛出即进程终止（无日志闪退），
                        //故就地吞没，畸形事件按忽略处理
                        try
                        {
                                on_event(evt);
                        }
                        catch (...)
                        {
                        }
                })
{
        //预留容量：避免战斗高峰期粒子生成触发反复扩容
        particle_list.reserve(particle_cap);
        ring_list.reserve(ring_cap);
        muzzle_list.reserve(muzzle_cap);
        impact_list.reserve(impact_cap);
        damage_list.reserve(damage_text_cap);
        star_list.reserve(star_count);

        //背景星点：铺满整张地图，位置一次性确定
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

//清空全部活动特效
void Effects::reset(void)
{
        particle_list.clear();
        ring_list.clear();
        muzzle_list.clear();
        impact_list.clear();
        damage_list.clear();
        shake_strength = 0.0f;
        shake_clock = 0.0f;
        flash_time = 0.0f;
        level_flash_time = 0.0f;
}

//========================================================================
// 三、推进与状态查询
//========================================================================

//推进一帧
void Effects::advance(float dt)
{
        //表现层时钟
        clock += dt;

        //粒子：位移 + 阻尼 + 寿命衰减
        for (particle& p : particle_list)
        {
                p.life -= dt;
                p.pos += p.vel * dt;
                //每秒衰减约 2.6 倍速度，使火花迅速铺开后停住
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

        //命中冲击闪光
        for (impact& item : impact_list)
                item.life -= dt;
        erase_if(impact_list, [](const impact& item) { return item.life <= 0.0f; });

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

        //震动：指数衰减叠加线性收敛
        if (shake_strength > 0.0f)
        {
                shake_clock += dt;
                shake_strength -= (shake_strength * 6.0f + 6.0f) * dt;
                if (shake_strength < 0.0f)
                        shake_strength = 0.0f;
        }
}

//当前相机震动偏移
vec2 Effects::shake_offset(void) const
{
        //开关关闭或已衰减完则无偏移
        if (shake_strength <= 0.0f || !config::get().render.screen_shake)
                return vec2{ 0.0f, 0.0f };

        //两个不同频率的正弦交错，避免震动呈规则往复
        return vec2{ std::sin(shake_clock * 62.0f) * shake_strength,
                std::cos(shake_clock * 47.0f) * shake_strength * 0.85f };
}

//表现层时钟
float Effects::time(void) const
{
        return clock;
}

//========================================================================
// 四、特效生成器
//========================================================================

//生成一簇粒子
void Effects::burst(const vec2& pos, int count, Color color, float speed_min,
        float speed_max, float life_min, float life_max)
{
        //粒子开关关闭时不生成
        if (!config::get().render.hit_particle)
                return;

        //[0,1] 随机浮点（引擎随机器只给整数区间）
        auto rand01 = [this]() { return static_cast<float>(rng(0, 1000)) / 1000.0f; };

        for (int i = 0; i < count; i++)
        {
                //达到上限即停止
                if (static_cast<int>(particle_list.size()) >= particle_cap)
                        return;

                const float angle = static_cast<float>(rng(0, 3599)) * 0.1f * deg_to_rad;
                const float speed = speed_min + (speed_max - speed_min) * rand01();
                const float life = life_min + (life_max - life_min) * rand01();

                particle p;
                p.pos = pos;
                p.vel = vec2{ std::cos(angle) * speed, std::sin(angle) * speed };
                p.life = life;
                p.max_life = life;
                p.size = 1.6f + 2.4f * rand01();
                p.color = color;

                particle_list.push_back(p);
        }
}

//生成一簇带方向的粒子（沿 dir 的扇形散布）
void Effects::burst_dir(const vec2& pos, int count, Color color, const vec2& dir,
        float spread_deg, float speed_min, float speed_max, float life_min, float life_max)
{
        //粒子开关关闭时不生成
        if (!config::get().render.hit_particle)
                return;

        //基准角（dir 的极角）与半张角
        const float base_angle = std::atan2(dir.y, dir.x);
        const float half_spread = spread_deg * 0.5f * deg_to_rad;

        //[0,1] 随机浮点
        auto rand01 = [this]() { return static_cast<float>(rng(0, 1000)) / 1000.0f; };

        for (int i = 0; i < count; i++)
        {
                if (static_cast<int>(particle_list.size()) >= particle_cap)
                        return;

                //在基准角两侧均匀抖动，形成入射方向的扇形
                const float offset = (rand01() - 0.5f) * 2.0f * half_spread;
                const float angle = base_angle + offset;
                const float speed = speed_min + (speed_max - speed_min) * rand01();
                const float life = life_min + (life_max - life_min) * rand01();

                particle p;
                p.pos = pos;
                p.vel = vec2{ std::cos(angle) * speed, std::sin(angle) * speed };
                p.life = life;
                p.max_life = life;
                p.size = 1.8f + 2.8f * rand01();
                p.color = color;

                particle_list.push_back(p);
        }
}

//生成一次命中冲击闪光（沿入射方向的短光锥）
void Effects::spawn_impact(const vec2& pos, const vec2& dir, Color color, float size, float life)
{
        //与粒子同开关
        if (!config::get().render.hit_particle)
                return;

        if (static_cast<int>(impact_list.size()) >= impact_cap)
                return;

        impact item;
        item.pos = pos;
        item.dir = vec_normalize(dir);
        if (item.dir.x == 0.0f && item.dir.y == 0.0f)
                item.dir = vec2{ 1.0f, 0.0f };
        item.size = size;
        item.life = life;
        item.max_life = life;
        item.color = color;

        impact_list.push_back(item);
}

//生成一个扩散冲击环
void Effects::spawn_ring(const vec2& pos, float radius_end, float thickness, Color color,
        float life)
{
        //与粒子同开关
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

        //朝向退化（零向量）时兜底为 +X
        if (m.dir.x == 0.0f && m.dir.y == 0.0f)
                m.dir = vec2{ 1.0f, 0.0f };

        m.life = muzzle_life;
        m.max_life = muzzle_life;

        muzzle_list.push_back(m);
}

//触发相机震动（取较强的一次，不叠加）
void Effects::trigger_shake(float strength)
{
        //开关关闭时不产生震动
        if (!config::get().render.screen_shake)
                return;

        //取较强的一次，不做叠加
        if (strength > shake_strength)
                shake_strength = strength;
}

//========================================================================
// 五、事件处理
//========================================================================

//事件处理
void Effects::on_event(shared_ptr<SilverEngine::Event> evt)
{
        //空事件与空载荷一律忽略
        if (evt == nullptr || !evt->config.is_object())
                return;

        //命中：沿入射方向的扇形火花 + 冲击闪光（位置与方向由战斗系统写入载荷）
        if (evt->tag == event_tag_hit)
        {
                const float x = evt->config.value(event_field_pos_x, 0.0f);
                const float y = evt->config.value(event_field_pos_y, 0.0f);
                const bool crit = evt->config.value(event_field_crit, 0) != 0;

                //入射方向（零向量时退回 +X，保证扇形有基准）
                vec2 dir{ evt->config.value(event_field_dir_x, 1.0f), evt->config.value(event_field_dir_y, 0.0f) };
                dir = vec_normalize(dir);
                if (dir.x == 0.0f && dir.y == 0.0f)
                        dir = vec2{ 1.0f, 0.0f };

                const Color spark = crit ? color_damage_crit : color_spark;
                const int count = crit ? 14 : 9;

                //主簇：沿入射方向前抛的扇形火花
                burst_dir(vec2{ x, y }, count, spark, dir, 38.0f,
                        70.0f, crit ? 300.0f : 220.0f, 0.16f, 0.34f);
                //反溅：少量向后散开的短命火花
                burst(vec2{ x, y }, 3, spark, 30.0f, 110.0f, 0.10f, 0.20f);

                //冲击闪光（沿入射方向的短光锥）
                spawn_impact(vec2{ x, y }, dir, spark, crit ? 4.2f : 2.6f, crit ? 0.18f : 0.12f);

                //伤害数字：受设置开关控制
                if (config::get().render.damage_number
                        && static_cast<int>(damage_list.size()) < damage_text_cap)
                {
                        damage_text d;
                        d.pos = vec2{ x, y };
                        d.value = evt->config.value(event_field_damage, 0);
                        d.crit = crit;
                        d.life = damage_text_life;
                        d.max_life = damage_text_life;
                        damage_list.push_back(d);
                }
        }
        //击杀：按类型给出差异化的爆散与冲击环
        else if (evt->tag == event_tag_death)
        {
                const float x = evt->config.value(event_field_pos_x, 0.0f);
                const float y = evt->config.value(event_field_pos_y, 0.0f);
                const string kind = evt->config.value(event_field_target_kind, string("normal"));

                if (kind == "boss")
                {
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
                else if (kind == "bomber")
                {
                        //自爆兵：接触即爆的兵种，死亡即一次完整的爆裂演出
                        burst(vec2{ x, y }, 26, color_death_bomber, 90.0f, 360.0f, 0.24f, 0.55f);
                        spawn_ring(vec2{ x, y }, setting::bomber_blast_radius, 7.0f,
                                color_death_bomber, 0.50f);
                        trigger_shake(setting::bomber_blast_shake);
                }
                else if (kind == "ranged")
                {
                        burst(vec2{ x, y }, 12, color_death_ranged, 60.0f, 240.0f, 0.20f, 0.46f);
                        spawn_ring(vec2{ x, y }, 52.0f, 4.0f, color_death_ranged, 0.34f);
                        trigger_shake(5.0f);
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
        //玩家出膛：枪口迸发
        else if (evt->tag == event_tag_fire)
        {
                const float x = evt->config.value(event_field_pos_x, 0.0f);
                const float y = evt->config.value(event_field_pos_y, 0.0f);
                const vec2 dir{ evt->config.value(event_field_aim_x, 1.0f), evt->config.value(event_field_aim_y, 0.0f) };

                spawn_muzzle(vec2{ x, y }, dir);
        }
        //拾取经验：原地一小簇青绿闪光
        else if (evt->tag == event_tag_pickup)
        {
                const float x = evt->config.value(event_field_pos_x, 0.0f);
                const float y = evt->config.value(event_field_pos_y, 0.0f);

                burst(vec2{ x, y }, 4, color_pickup, 40.0f, 130.0f, 0.12f, 0.24f);
        }
        //升级：全屏光环
        else if (evt->tag == event_tag_level_up)
        {
                level_flash_time = level_flash_max;
        }
        //首领出场：大冲击环 + 爆散 + 强震
        else if (evt->tag == event_tag_boss_spawn)
        {
                const float x = evt->config.value(event_field_pos_x, 0.0f);
                const float y = evt->config.value(event_field_pos_y, 0.0f);

                burst(vec2{ x, y }, 34, color_boss_fx, 100.0f, 400.0f, 0.35f, 0.80f);
                spawn_ring(vec2{ x, y }, 240.0f, 8.0f, color_boss_fx, 0.75f);
                trigger_shake(16.0f);
        }
        //首领阶段切换：原地一圈扩散环
        else if (evt->tag == event_tag_boss_phase)
        {
                const float x = evt->config.value(event_field_pos_x, 0.0f);
                const float y = evt->config.value(event_field_pos_y, 0.0f);

                burst(vec2{ x, y }, 18, color_boss_fx, 80.0f, 300.0f, 0.25f, 0.55f);
                spawn_ring(vec2{ x, y }, 180.0f, 6.0f, color_boss_fx, 0.55f);
                trigger_shake(12.0f);
        }
}

//========================================================================
// 六、绘制
//========================================================================

//绘制背景（地面网格与星空）
void Effects::draw_background(void) const
{
        //---------- 网格：每 200 世界单位一条，极暗，只提供空间尺度参照 ----------
        constexpr float grid_step = 200.0f;
        std::vector<float> grid_transforms;
        grid_transforms.reserve(128u * 16u);

        //竖线（沿 z 延伸）
        const float line_scale_z[3] = { 0.7f, 0.25f, setting::map_half_height * 2.0f };
        for (float x = -setting::map_half_width; x <= setting::map_half_width + 1.0f; x += grid_step)
        {
                const float position[3] = { x, 0.25f, 0.0f };
                append_transform(grid_transforms, position, 0.0f, 0.0f, line_scale_z);
        }
        //横线（沿 x 延伸）
        const float line_scale_x[3] = { setting::map_half_width * 2.0f, 0.25f, 0.7f };
        for (float z = -setting::map_half_height; z <= setting::map_half_height + 1.0f; z += grid_step)
        {
                const float position[3] = { 0.0f, 0.25f, z };
                append_transform(grid_transforms, position, 0.0f, 0.0f, line_scale_x);
        }

        //网格线批次为空时不提交（空 vector 的 data() 可能为空指针，与其余批次同一约定）
        const uint32_t grid_count = static_cast<uint32_t>(grid_transforms.size() / 16u);
        if (grid_count > 0)
                render_ctx::draw_instanced(render_ctx::mesh_cube(),
                        render_ctx::material_get(color_grid, false, false),
                        grid_transforms.data(), grid_count);

        //---------- 星空：加性混合，按基础亮度分三档实例化，尺寸随时间闪烁 ----------
        const vec2& focus = view::focus();
        const float half_w = view::visible_half_width() + 80.0f;
        const float half_h = view::visible_half_height() + 80.0f;

        //暗 / 中 / 亮三档
        std::array<std::vector<float>, 3> star_batches;
        for (auto& batch : star_batches)
                batch.reserve(256u * 16u);

        for (const star& s : star_list)
        {
                if (s.pos.x < focus.x - half_w || s.pos.x > focus.x + half_w
                        || s.pos.y < focus.y - half_h || s.pos.y > focus.y + half_h)
                        continue;

                //闪烁：尺寸随表现层时钟按各自相位脉动
                const float twinkle = 0.78f + 0.30f * std::sin(clock * 1.8f + s.phase);
                const float size = s.size * twinkle;

                const float position[3] = { s.pos.x, setting::star_render_height, s.pos.y };
                const float scale_factor[3] = { size, size, size };
                append_transform(star_batches[s.level < 128 ? 0 : (s.level < 176 ? 1 : 2)],
                        position, s.phase, 0.0f, scale_factor);
        }

        //三档亮度（加法混合，亮档更醒目）
        constexpr unsigned char star_alpha[3] = { 130, 180, 225 };
        const SilverEngine::Mesh_Handle star_mesh = render_ctx::mesh_octahedron();
        for (int tier = 0; tier < 3; ++tier)
        {
                const uint32_t count = static_cast<uint32_t>(star_batches[tier].size() / 16u);
                if (count == 0)
                        continue;
                render_ctx::draw_instanced(star_mesh,
                        render_ctx::material_get(Color{ color_star.r, color_star.g, color_star.b,
                                star_alpha[tier] }, true, false),
                        star_batches[tier].data(), count);
        }
}

//绘制投射物泛光与拖尾（光晕按"归属 x 是否暴击"分四批，拖尾按"归属 x 近/中/远段"分六批）
void Effects::draw_glow(std::span<projectile> list) const
{
        //拖尾开关
        const bool trail_on = config::get().render.bullet_trail;
        //弹体离地高度
        const float shot_y = setting::projectile_render_height;

        //光晕四批（玩家普通 / 玩家暴击 / 敌方普通 / 敌方暴击）
        std::array<std::vector<float>, 4> glow_batches;
        for (auto& batch : glow_batches)
                batch.reserve(list.size() * 16u);
        //拖尾六批（归属 2 x 近 / 中 / 远 3 段）
        std::array<std::vector<float>, 6> trail_batches;
        for (auto& batch : trail_batches)
                batch.reserve(list.size() * 16u);

        for (projectile& shot : list)
        {
                const bool player_side = (shot.owner == bullet_owner::player);

                //光晕：比本体更大的加性球壳（暴击弹更大）
                const float glow_radius = shot.radius * (shot.crit ? 2.9f : 2.2f);
                const float glow_scale[3] = { glow_radius, glow_radius, glow_radius };
                const float glow_position[3] = { shot.pos.x, shot_y, shot.pos.y };
                append_transform(glow_batches[(player_side ? 0 : 2) + (shot.crit ? 1 : 0)],
                        glow_position, 0.0f, 0.0f, glow_scale);

                //拖尾：沿速度反方向拆成"近亮 / 中渡 / 远暗"三段渐隐尾迹
                if (!trail_on)
                        continue;

                const float speed = std::sqrt(shot.vel.x * shot.vel.x + shot.vel.y * shot.vel.y);
                if (speed <= 1e-3f)
                        continue;

                const float length = player_side ? 48.0f : 22.0f;
                const float dir_x = shot.vel.x / speed;
                const float dir_z = shot.vel.y / speed;
                const float yaw = std::atan2(dir_x, dir_z);

                //三段的长度占比与粗细占比
                constexpr float part_len[3] = { 0.40f, 0.35f, 0.25f };
                constexpr float part_wide[3] = { 1.0f, 0.75f, 0.55f };

                float traveled = 0.0f;
                for (int part = 0; part < 3; ++part)
                {
                        const float seg_length = length * part_len[part];
                        const float seg_center[3] = {
                                shot.pos.x - dir_x * (traveled + seg_length * 0.5f),
                                shot_y,
                                shot.pos.y - dir_z * (traveled + seg_length * 0.5f) };
                        const float seg_scale[3] = { part_wide[part], part_wide[part], seg_length };
                        append_transform(trail_batches[(player_side ? 0 : 3) + part],
                                seg_center, yaw, 0.0f, seg_scale);
                        traveled += seg_length;
                }
        }

        //光晕（加性、不写深度；暴击批更亮）
        const SilverEngine::Mesh_Handle sphere = render_ctx::mesh_sphere();
        constexpr float glow_strength[4] = { 0.16f, 0.24f, 0.16f, 0.24f };
        for (int batch_index = 0; batch_index < 4; ++batch_index)
        {
                const uint32_t count = static_cast<uint32_t>(glow_batches[batch_index].size() / 16u);
                if (count == 0)
                        continue;
                const Color& tone = (batch_index < 2) ? color_shot_player : color_shot_enemy;
                render_ctx::draw_instanced(sphere,
                        render_ctx::material_get(fade(tone, glow_strength[batch_index]), true, false),
                        glow_batches[batch_index].data(), count);
        }

        //拖尾（六批各自的透明度形成渐隐）
        const SilverEngine::Mesh_Handle cube = render_ctx::mesh_cube();
        constexpr float trail_strength[6] = { 0.55f, 0.32f, 0.16f, 0.40f, 0.22f, 0.10f };
        for (int batch_index = 0; batch_index < 6; ++batch_index)
        {
                const uint32_t count = static_cast<uint32_t>(trail_batches[batch_index].size() / 16u);
                if (count == 0)
                        continue;
                const Color& tone = (batch_index < 3) ? color_shot_player : color_shot_enemy;
                render_ctx::draw_instanced(cube,
                        render_ctx::material_get(fade(tone, trail_strength[batch_index]), true, false),
                        trail_batches[batch_index].data(), count);
        }
}

//绘制枪口迸发、命中冲击闪光、粒子与冲击环
void Effects::draw_world(void) const
{
        //---------- 冲击环：贴地扩散，随寿命淡出 ----------
        for (const ring& r : ring_list)
        {
                const float k = r.life / r.max_life;
                const float radius = r.radius_end * (0.15f + 0.85f * (1.0f - k));

                float transform[16];
                const float position[3] = { r.pos.x, setting::ground_ring_height, r.pos.y };
                const float scale_factor[3] = { radius, radius, radius };
                render_ctx::transform_build(transform, position, 0.0f, 0.0f, 0.0f, scale_factor);
                render_ctx::draw(render_ctx::mesh_torus(),
                        render_ctx::material_get(fade(r.color, k), true, false), transform);
        }

        //---------- 枪口迸发：一小段光锥 + 原位亮核 ----------
        for (const muzzle& m : muzzle_list)
        {
                const float k = m.life / m.max_life;
                const float length = 12.0f + 16.0f * k;
                //光锥长度中心（局部 +Y 经俯仰 90 度后指向 +Z，再由偏航对齐出膛方向）
                const float yaw = std::atan2(m.dir.x, m.dir.y);
                const float center[3] = {
                        m.pos.x + m.dir.x * length * 0.5f,
                        setting::hero_render_height,
                        m.pos.y + m.dir.y * length * 0.5f };
                const float cone_scale[3] = { 1.2f + 6.0f * k, length, 1.2f + 6.0f * k };

                float transform[16];
                render_ctx::transform_build(transform, center, yaw, pi * 0.5f, 0.0f, cone_scale);
                render_ctx::draw(render_ctx::mesh_cone(),
                        render_ctx::material_get(fade(color_shot_player, k * 0.55f), true, false), transform);

                //原位亮核
                const float core_position[3] = { m.pos.x, setting::hero_render_height, m.pos.y };
                const float core_scale[3] = { 2.0f + 4.0f * k, 2.0f + 4.0f * k, 2.0f + 4.0f * k };
                render_ctx::transform_build(transform, core_position, 0.0f, 0.0f, 0.0f, core_scale);
                render_ctx::draw(render_ctx::mesh_sphere(),
                        render_ctx::material_get(fade(color_shot_player, k * 0.80f), true, false), transform);
        }

        //---------- 命中冲击闪光：沿入射方向的短光锥 + 原位亮核 ----------
        for (const impact& item : impact_list)
        {
                const float k = item.life / item.max_life;
                const float length = 10.0f + 16.0f * k;
                const float radius = item.size * (0.45f + 0.55f * k);
                const float yaw = std::atan2(item.dir.x, item.dir.y);

                const float center[3] = {
                        item.pos.x + item.dir.x * length * 0.5f,
                        setting::projectile_render_height,
                        item.pos.y + item.dir.y * length * 0.5f };
                const float cone_scale[3] = { radius, length, radius };

                float transform[16];
                render_ctx::transform_build(transform, center, yaw, pi * 0.5f, 0.0f, cone_scale);
                render_ctx::draw(render_ctx::mesh_cone(),
                        render_ctx::material_get(fade(item.color, k * 0.85f), true, false), transform);

                //命中点亮核
                const float core_position[3] = {
                        item.pos.x, setting::projectile_render_height, item.pos.y };
                const float core_scale[3] = {
                        radius * 1.3f, radius * 1.3f, radius * 1.3f };
                render_ctx::transform_build(transform, core_position, 0.0f, 0.0f, 0.0f, core_scale);
                render_ctx::draw(render_ctx::mesh_sphere(),
                        render_ctx::material_get(fade(item.color, k), true, false), transform);
        }

        //---------- 粒子：按颜色 + 透明度分桶实例化的发光小球 ----------
        std::map<uint32_t, std::vector<float>> batches;
        for (const particle& p : particle_list)
        {
                const float k = std::clamp(p.life / p.max_life, 0.0f, 1.0f);
                const float size = p.size * (0.35f + 0.65f * k);

                const float position[3] = { p.pos.x, setting::particle_render_height, p.pos.y };
                const float scale_factor[3] = { size, size, size };

                float transform[16];
                render_ctx::transform_build(transform, position, 0.0f, 0.0f, 0.0f, scale_factor);

                //透明度分 6 桶（键高 8 位为桶序号），让火花随寿命自然淡出
                const uint32_t bucket = static_cast<uint32_t>(k * 5.99f);
                const uint32_t key = (bucket << 24)
                        | (static_cast<uint32_t>(p.color.r) << 16)
                        | (static_cast<uint32_t>(p.color.g) << 8)
                        | static_cast<uint32_t>(p.color.b);
                std::vector<float>& batch = batches[key];
                batch.insert(batch.end(), transform, transform + 16);
        }

        const SilverEngine::Mesh_Handle sphere = render_ctx::mesh_sphere();
        for (const auto& entry : batches)
        {
                //还原颜色与桶对应透明度（最低 40，最高 240）
                const uint32_t bucket = (entry.first >> 24) & 0xFFu;
                const Color tone{
                        static_cast<unsigned char>((entry.first >> 16) & 0xFF),
                        static_cast<unsigned char>((entry.first >> 8) & 0xFF),
                        static_cast<unsigned char>(entry.first & 0xFF),
                        static_cast<unsigned char>(40 + bucket * 40) };
                const uint32_t count = static_cast<uint32_t>(entry.second.size() / 16u);
                render_ctx::draw_instanced(sphere, render_ctx::material_get(tone, true, false),
                        entry.second.data(), count);
        }
}

//绘制伤害数字
void Effects::draw_damage_text(void) const
{
        //无数字或设置已关闭则直接返回
        if (damage_list.empty() || !config::get().render.damage_number)
                return;

        const float scale_factor = view::scale();
        if (scale_factor <= 0.0f)
                return;

        for (const damage_text& d : damage_list)
        {
                //k 由 1 衰减到 0
                const float k = d.life / d.max_life;

                //数字悬在命中点上方一段高度，并随寿命上浮
                const float rise = (1.0f - k) * damage_text_rise;
                const float world[3] = { d.pos.x, setting::particle_render_height + 22.0f + rise, d.pos.y };

                float pixel_x = 0.0f, pixel_y = 0.0f, depth = 0.0f;
                if (!render_ctx::project_to_screen(world, pixel_x, pixel_y, depth))
                        continue;

                //屏幕像素换算为设计单位
                const float design_x = pixel_x / scale_factor;
                const float design_y = pixel_y / scale_factor;

                const float size = d.crit ? 26.0f : 20.0f;
                const Color tone = d.crit
                        ? Color{ color_damage_crit.r, color_damage_crit.g, color_damage_crit.b,
                                static_cast<unsigned char>(255.0f * k) }
                        : Color{ color_damage.r, color_damage.g, color_damage.b,
                                static_cast<unsigned char>(255.0f * k) };

                char text[32];
                std::snprintf(text, sizeof(text), "%d", d.value);
                //先画一层深色阴影，再叠主文字，避免亮色数字在亮背景上发虚
                render_ctx::ui_text(text, design_x + 1.5f, design_y + 1.5f, size,
                        Color{ 24, 16, 10, static_cast<unsigned char>(200.0f * k) }, 1);
                render_ctx::ui_text(text, design_x, design_y, size, tone, 1);
        }
}

//绘制受击红闪与升级光环
void Effects::draw_flash(void) const
{
        const float w = view::layout_width();
        const float h = view::layout_height();

        //---------- 受击红闪：中央不受影响、四边较重的红晕 ----------
        if (flash_time > 0.0f)
        {
                const float k = flash_time / flash_max;
                const float band = h * 0.16f;

                render_ctx::ui_rect(0.0f, 0.0f, w, band, fade(color_flash, k * 0.16f));
                render_ctx::ui_rect(0.0f, h - band, w, band, fade(color_flash, k * 0.20f));
                render_ctx::ui_rect(0.0f, 0.0f, w * 0.09f, h, fade(color_flash, k * 0.12f));
                render_ctx::ui_rect(w * 0.91f, 0.0f, w * 0.09f, h, fade(color_flash, k * 0.12f));
        }

        //---------- 升级光环：全屏暖金白光晕 ----------
        if (level_flash_time > 0.0f)
        {
                const float k = level_flash_time / level_flash_max;
                const float band = h * 0.12f;

                render_ctx::ui_rect(0.0f, 0.0f, w, h, fade(color_level_flash, k * 0.14f));
                render_ctx::ui_rect(0.0f, 0.0f, w, band, fade(color_level_flash, k * 0.24f));
                render_ctx::ui_rect(0.0f, h - band, w, band, fade(color_level_flash, k * 0.24f));
        }
}
