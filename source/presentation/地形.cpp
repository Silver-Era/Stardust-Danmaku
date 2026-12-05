#include "地形.h"
#include "常量表.h"
#include "配色.h"
#include "设置数据.h"
#include "视口.h"
#include "渲染上下文.h"

/*
地形实现

坐标系：
世界坐标 (x, y) 映射到 3D (x, 0, y)，故本文件里所有"高度"都是 3D 的 y 值。
各图层由低到高分层（底色 -0.6 / 色斑 -0.45 / 浅滩 -0.3 / 河面 -0.15），
互不共面：共面会让深度测试产生抖动（画面闪烁）。

文件组织（被依赖者在前）：
一、配色与网格辅助（匿名命名空间）
二、随机工具与河道曲线
三、布局生成（河道 / 色斑 / 植被 / 碎石）
四、河道静态网格重建
五、生命周期（重新生成 / 构造）
六、绘制（底色色斑 / 河道 / 植被 / 碎石）

性能组织：
<1>河道条带在 regenerate 后合并为三张静态网格（浅滩 / 河面 / 水光），每帧各一次绘制
<2>草皮色斑按明暗两档实例化（整批两次绘制，替代逐块绘制）
<3>植被与碎石每帧只收集可视区（含余量）内的变换矩阵，按色调分批实例化；
   花朵的亮心与花瓣分两批，碎石按位置哈希分三档暖色
*/

using namespace Stardust_Barrage;

//========================================================================
// 一、配色与网格辅助
//========================================================================
namespace
{
        //圆周率（弧度换算用）
        constexpr float pi = numbers::pi_v<float>;

        //草地底色：自然草绿
        constexpr Color color_grass_base = palette::grass_base;
        //草皮色斑：暗档（低洼湿地）
        constexpr Color color_grass_patch_dark = palette::grass_patch_dark;
        //草皮色斑：亮档（向阳坡）
        constexpr Color color_grass_patch_light = palette::grass_patch_light;
        //草叶三档色调：由暗到亮
        constexpr Color color_blade[3] = {
                palette::blade[0],
                palette::blade[1],
                palette::blade[2],
        };
        //花朵三档色调：粉 / 白 / 黄
        constexpr Color color_flower[3] = {
                palette::flower[0],
                palette::flower[1],
                palette::flower[2],
        };
        //花心亮色（暖白）
        constexpr Color color_flower_core = palette::flower_core;
        //河岸浅滩：沙滩米黄
        constexpr Color color_river_bank = palette::river_bank;
        //河面：清澈的蓝绿
        constexpr Color color_river = palette::river;
        //河面流动高光（加性；淡蓝白，低 alpha 防过曝白条）
        constexpr Color color_river_glow = palette::river_glow;
        //河岸碎石三档色调：灰褐（由位置哈希分桶，避免单调）
        constexpr Color color_pebble[3] = {
                palette::pebble[0],
                palette::pebble[1],
                palette::pebble[2],
        };

        //植被基部高度：略低于地表
        constexpr float blade_base_y = -0.5f;

        //往网格数据追加一个贴地四边形（两个三角，法线一律朝上）
        void append_ground_quad(SilverEngine::Mesh_Data& data, float left0, float right0,
                float left1, float right1, float z0, float z1, float y)
        {
                //本四边形首个顶点的下标
                const uint32_t base = static_cast<uint32_t>(data.vertices.size());

                data.vertices.push_back({ { left0, y, z0 }, { 0.0f, 0.0f }, { 0.0f, 1.0f, 0.0f } });
                data.vertices.push_back({ { right0, y, z0 }, { 1.0f, 0.0f }, { 0.0f, 1.0f, 0.0f } });
                data.vertices.push_back({ { right1, y, z1 }, { 1.0f, 1.0f }, { 0.0f, 1.0f, 0.0f } });
                data.vertices.push_back({ { left1, y, z1 }, { 0.0f, 1.0f }, { 0.0f, 1.0f, 0.0f } });

                //绕序按俯视逆时针：法线朝上（+Y），否则会被背面剔除，河道整条不可见
                data.indices.push_back(base + 0);
                data.indices.push_back(base + 3);
                data.indices.push_back(base + 2);
                data.indices.push_back(base + 0);
                data.indices.push_back(base + 2);
                data.indices.push_back(base + 1);
        }
}

//========================================================================
// 二、随机工具与河道曲线
//========================================================================

//[0,1) 随机浮点
float Terrain::rand01(void)
{
        //引擎随机器只提供整数区间，故按十万分之一分辨率换算
        constexpr int scale = 100000;
        return static_cast<float>(rng(0, scale - 1)) / static_cast<float>(scale);
}

//[lo, hi) 随机浮点
float Terrain::rand_range(float lo, float hi)
{
        return lo + (hi - lo) * rand01();
}

//河道中心线的 x 坐标（z 处）
float Terrain::river_center(float z) const
{
        //主蜿蜒分量
        const float main = setting::river_bend_amplitude_main
                * std::sin(2.0f * pi * z / setting::river_bend_wavelength_main + phase_main);
        //次蜿蜒分量（短波长细节）
        const float sub = setting::river_bend_amplitude_sub
                * std::sin(2.0f * pi * z / setting::river_bend_wavelength_sub + phase_sub);

        return main + sub;
}

//河道半宽（z 处）
float Terrain::river_width(float z) const
{
        //沿程宽度摆动
        const float swing = setting::river_half_width_swing
                * std::sin(2.0f * pi * z / (setting::river_bend_wavelength_sub * 0.8f) + phase_width);

        return setting::river_half_width + swing;
}

//第 index 个采样点的 z 坐标
float Terrain::node_z(int index) const
{
        const float hh = setting::map_half_height;
        const float z = -hh + static_cast<float>(index) * setting::river_sample_step;

        return std::clamp(z, -hh, hh);
}

//========================================================================
// 三、布局生成
//========================================================================

//生成河道采样
void Terrain::build_river(void)
{
        const float hh = setting::map_half_height;
        const int count = static_cast<int>(std::ceil(hh * 2.0f / setting::river_sample_step)) + 1;

        river.clear();
        river.reserve(static_cast<size_t>(count));

        for (int i = 0; i < count; i++)
        {
                //本采样点 z 坐标
                const float z = node_z(i);

                river_node item;
                item.center_x = river_center(z);
                item.half_width = river_width(z);
                river.push_back(item);
        }
}

//生成草皮色斑
void Terrain::build_patches(void)
{
        const float hw = setting::map_half_width;
        const float hh = setting::map_half_height;

        patches.clear();
        patches.reserve(static_cast<size_t>(setting::ground_patch_count));

        for (int i = 0; i < setting::ground_patch_count; i++)
        {
                patch item;
                item.pos = vec2{ rand_range(-hw, hw), rand_range(-hh, hh) };
                item.radius = rand_range(setting::ground_patch_radius_min,
                        setting::ground_patch_radius_max);
                item.color = (rng(0, 1) == 0) ? color_grass_patch_dark : color_grass_patch_light;
                patches.push_back(item);
        }
}

//生成草丛与花朵
void Terrain::build_plants(void)
{
        const float hw = setting::map_half_width;
        const float hh = setting::map_half_height;
        const float cell = setting::vegetation_cell;

        const int cols = static_cast<int>(std::ceil(hw * 2.0f / cell));
        const int rows = static_cast<int>(std::ceil(hh * 2.0f / cell));

        grasses.clear();
        flowers.clear();

        //预留容量取"每格平均 2 株草"与"每格 1/8 概率出花"的估算值
        const size_t cells = static_cast<size_t>(cols) * static_cast<size_t>(rows);
        grasses.reserve(cells * 2u);
        flowers.reserve(cells / 8u + 1u);

        for (int ix = 0; ix < cols; ix++)
        {
                for (int iz = 0; iz < rows; iz++)
                {
                        //网格中心坐标
                        const float cell_x = -hw + (static_cast<float>(ix) + 0.5f) * cell;
                        const float cell_z = -hh + (static_cast<float>(iz) + 0.5f) * cell;

                        //河面与浅滩之内不长草
                        const float center = river_center(cell_z);
                        const float water = river_width(cell_z) + setting::river_bank_extra;
                        if (std::fabs(cell_x - center) < water)
                                continue;

                        //草丛：每格随机 0 ~ vegetation_grass_per_cell 株
                        const int count = static_cast<int>(rng(0, setting::vegetation_grass_per_cell));
                        for (int i = 0; i < count; i++)
                        {
                                blade item;
                                item.pos = vec2{
                                        cell_x + rand_range(-cell * 0.45f, cell * 0.45f),
                                        cell_z + rand_range(-cell * 0.45f, cell * 0.45f) };
                                item.angle = rand_range(0.0f, pi * 2.0f);
                                item.width = rand_range(setting::grass_width_min,
                                        setting::grass_width_max);
                                item.height = rand_range(setting::grass_height_min,
                                        setting::grass_height_max);
                                item.tone = static_cast<int>(rng(0, 2));
                                grasses.push_back(item);
                        }

                        //花朵：按概率零散点缀
                        if (static_cast<int>(rng(0, 99)) < setting::vegetation_flower_percent)
                        {
                                blade item;
                                item.pos = vec2{
                                        cell_x + rand_range(-cell * 0.40f, cell * 0.40f),
                                        cell_z + rand_range(-cell * 0.40f, cell * 0.40f) };
                                item.angle = rand_range(0.0f, pi * 2.0f);
                                item.width = setting::flower_size;
                                item.height = setting::flower_size * 1.8f;
                                item.flower = true;
                                item.tone = static_cast<int>(rng(0, 2));
                                flowers.push_back(item);
                        }
                }
        }
}

//生成河岸碎石
void Terrain::build_pebbles(void)
{
        pebbles.clear();

        for (size_t i = 0; i + 1 < river.size(); i++)
        {
                //本段首尾采样点 z 坐标
                const float z0 = node_z(static_cast<int>(i));
                const float z1 = node_z(static_cast<int>(i) + 1);

                //两岸各撒几颗
                for (int side = 0; side < 2; side++)
                {
                        //岸侧符号（左 -1 / 右 +1）
                        const float sign = (side == 0) ? -1.0f : 1.0f;

                        for (int k = 0; k < setting::river_pebble_per_segment; k++)
                        {
                                //本颗碎石的沿程位置与离岸偏移
                                const float z = rand_range(z0, z1);
                                const float offset = river_width(z)
                                        + rand_range(4.0f, setting::river_bank_extra - 4.0f);

                                pebble item;
                                item.pos = vec2{ river_center(z) + sign * offset, z };
                                item.radius = rand_range(setting::pebble_radius_min,
                                        setting::pebble_radius_max);
                                pebbles.push_back(item);
                        }
                }
        }
}

//========================================================================
// 四、河道静态网格重建
//========================================================================

//按当前布局重建河道静态网格（浅滩 / 河面 / 水光）
void Terrain::rebuild_meshes(void)
{
        //释放旧网格
        SilverEngine::Renderer* renderer = render_ctx::renderer();
        if (renderer != nullptr)
        {
                if (bank_mesh != 0)
                        renderer->resource().mesh_unload(bank_mesh);
                if (water_mesh != 0)
                        renderer->resource().mesh_unload(water_mesh);
                if (glow_mesh != 0)
                        renderer->resource().mesh_unload(glow_mesh);
        }
        bank_mesh = 0;
        water_mesh = 0;
        glow_mesh = 0;

        //河道采样不足两点时只需空地
        if (renderer == nullptr || river.size() < 2)
        {
                mesh_dirty = false;
                return;
        }

        //三层条带（浅滩 / 河面 / 水光）
        SilverEngine::Mesh_Data bank_data;
        SilverEngine::Mesh_Data water_data;
        SilverEngine::Mesh_Data glow_data;

        constexpr float bank_extra = setting::river_bank_extra;

        for (size_t i = 0; i + 1 < river.size(); i++)
        {
                const river_node& a = river[i];
                const river_node& b = river[i + 1];
                const float z0 = node_z(static_cast<int>(i));
                const float z1 = node_z(static_cast<int>(i) + 1);

                //浅滩
                append_ground_quad(bank_data,
                        a.center_x - a.half_width - bank_extra,
                        a.center_x + a.half_width + bank_extra,
                        b.center_x - b.half_width - bank_extra,
                        b.center_x + b.half_width + bank_extra,
                        z0, z1, setting::river_bank_height);

                //河面
                append_ground_quad(water_data,
                        a.center_x - a.half_width,
                        a.center_x + a.half_width,
                        b.center_x - b.half_width,
                        b.center_x + b.half_width,
                        z0, z1, setting::river_surface_height);

                //水光（窄带，加性；带宽沿程缓慢起伏，形成碎金般的波光）
                const float shimmer0 = 0.40f + 0.10f * std::sin(z0 * 0.011f + phase_width * 1.7f);
                const float shimmer1 = 0.40f + 0.10f * std::sin(z1 * 0.011f + phase_width * 1.7f);
                const float wa = a.half_width * shimmer0;
                const float wb = b.half_width * shimmer1;
                append_ground_quad(glow_data,
                        a.center_x - wa, a.center_x + wa,
                        b.center_x - wb, b.center_x + wb,
                        z0, z1, setting::river_surface_height + 0.06f);
        }

        renderer->resource().mesh_load(bank_mesh, bank_data);
        renderer->resource().mesh_load(water_mesh, water_data);
        renderer->resource().mesh_load(glow_mesh, glow_data);
        mesh_dirty = false;
}

//========================================================================
// 五、生命周期
//========================================================================

//重新生成整张地图的地表布局
void Terrain::regenerate(void)
{
        //三个正弦分量的相位每局重随机（主 / 次相位做拒绝采样，保证出生点附近有河）
        for (int attempt = 0; attempt < 32; attempt++)
        {
                phase_main = rand_range(0.0f, pi * 2.0f);
                phase_sub = rand_range(0.0f, pi * 2.0f);

                if (std::fabs(river_center(0.0f)) <= setting::river_birth_offset_limit)
                        break;
        }

        phase_width = rand_range(0.0f, pi * 2.0f);

        build_river();
        build_patches();
        build_plants();
        build_pebbles();
        mesh_dirty = true;
}

//构造：先生成布局数据，网格在首次绘制时创建
Terrain::Terrain(void)
{
        regenerate();
}

//========================================================================
// 六、绘制
//========================================================================

//绘制地表
void Terrain::draw(void)
{
        //首次绘制时创建河道网格（此时渲染器已就绪）
        if (mesh_dirty)
                rebuild_meshes();

        draw_ground();
        draw_river();

        //细节层受设置开关控制
        if (config::get().render.terrain_detail)
        {
                draw_plants();
                draw_pebbles();
        }
}

//绘制草地底色与草皮色斑
void Terrain::draw_ground(void)
{
        //底色：一张覆盖全图的大平面
        float transform[16];
        const float position[3] = { 0.0f, setting::ground_base_height, 0.0f };
        const float scale[3] = {
                setting::map_half_width * 2.0f, 1.0f, setting::map_half_height * 2.0f };
        render_ctx::transform_build(transform, position, 0.0f, 0.0f, 0.0f, scale);
        render_ctx::draw(render_ctx::mesh_ground(), render_ctx::material_get(color_grass_base), transform);

        //色斑：按明暗两档实例化（贴地圆盘铺出深浅不匀的草皮）
        std::vector<float> dark_batch;
        std::vector<float> light_batch;
        dark_batch.reserve(patches.size() * 16u / 2u);
        light_batch.reserve(patches.size() * 16u / 2u);

        for (const patch& item : patches)
        {
                const float patch_position[3] = { item.pos.x, setting::ground_patch_height, item.pos.y };
                const float patch_scale[3] = { item.radius, item.radius, 1.0f };
                //圆盘网格位于 XY 平面，绕 X 轴压平到地面
                render_ctx::transform_build(transform, patch_position, 0.0f, -pi * 0.5f, 0.0f, patch_scale);

                //按档位写入对应批次
                std::vector<float>& batch = (item.color.r == color_grass_patch_dark.r)
                        ? dark_batch : light_batch;
                batch.insert(batch.end(), transform, transform + 16);
        }

        const SilverEngine::Mesh_Handle disc = render_ctx::mesh_disc();
        const uint32_t dark_count = static_cast<uint32_t>(dark_batch.size() / 16u);
        if (dark_count > 0)
                render_ctx::draw_instanced(disc, render_ctx::material_get(color_grass_patch_dark),
                        dark_batch.data(), dark_count);
        const uint32_t light_count = static_cast<uint32_t>(light_batch.size() / 16u);
        if (light_count > 0)
                render_ctx::draw_instanced(disc, render_ctx::material_get(color_grass_patch_light),
                        light_batch.data(), light_count);
}

//绘制河道（浅滩 + 河面 + 水光）
void Terrain::draw_river(void)
{
        //浅滩
        if (bank_mesh != 0)
                render_ctx::draw(bank_mesh, render_ctx::material_get(color_river_bank), nullptr);
        //河面
        if (water_mesh != 0)
                render_ctx::draw(water_mesh, render_ctx::material_get(color_river), nullptr);
        //水光（加性、不写深度）
        if (glow_mesh != 0)
        {
                SilverEngine::Material_Handle glow = render_ctx::material_get(color_river_glow, true, false, 0.05f);
                render_ctx::draw(glow_mesh, glow, nullptr);
        }
}

//绘制草丛与花朵（仅可视区内，按色调分批实例化；花心单独一批）
void Terrain::draw_plants(void)
{
        const vec2& focus = view::focus();
        const float half_w = view::visible_half_width() + setting::terrain_cull_margin;
        const float half_h = view::visible_half_height() + setting::terrain_cull_margin;

        const float left = focus.x - half_w;
        const float right = focus.x + half_w;
        const float top = focus.y - half_h;
        const float bottom = focus.y + half_h;

        //把一株植被的叶片变换写入批次
        auto append_blade = [](std::vector<float>& batch, const blade& item)
        {
                float transform[16];
                const float position[3] = { item.pos.x, blade_base_y, item.pos.y };
                const float scale[3] = { item.width, item.height, 1.0f };
                render_ctx::transform_build(transform, position, item.angle, 0.0f, 0.0f, scale);
                batch.insert(batch.end(), transform, transform + 16);
        };

        //把一朵花的花心变换写入批次（悬于花瓣顶端的亮心）
        auto append_flower_core = [](std::vector<float>& batch, const blade& item)
        {
                float transform[16];
                const float position[3] = {
                        item.pos.x, blade_base_y + item.height * 0.92f, item.pos.y };
                const float scale[3] = { item.width * 0.32f, item.width * 0.55f, 1.0f };
                render_ctx::transform_build(transform, position, item.angle, 0.0f, 0.0f, scale);
                batch.insert(batch.end(), transform, transform + 16);
        };

        //每色调一批变换矩阵（草 3 批 + 花 3 批 + 花心 1 批）
        std::array<std::vector<float>, 7> batches;
        for (auto& batch : batches)
                batch.reserve(2048u * 16u);

        //草丛
        for (const blade& item : grasses)
        {
                if (item.pos.x < left || item.pos.x > right || item.pos.y < top || item.pos.y > bottom)
                        continue;
                append_blade(batches[item.tone], item);
        }

        //花朵（色调槽 3..5，花心槽 6）
        for (const blade& item : flowers)
        {
                if (item.pos.x < left || item.pos.x > right || item.pos.y < top || item.pos.y > bottom)
                        continue;
                append_blade(batches[3 + item.tone], item);
                append_flower_core(batches[6], item);
        }

        //叶片网格（双面，避免侧视时消失）
        const SilverEngine::Mesh_Handle blade_mesh = render_ctx::mesh_blade();
        for (int tone = 0; tone < 3; ++tone)
        {
                const uint32_t count = static_cast<uint32_t>(batches[tone].size() / 16u);
                if (count == 0)
                        continue;
                render_ctx::draw_instanced(blade_mesh,
                        render_ctx::material_get(color_blade[tone], false, true, 0.0f, true),
                        batches[tone].data(), count);
        }
        for (int tone = 0; tone < 3; ++tone)
        {
                const uint32_t count = static_cast<uint32_t>(batches[3 + tone].size() / 16u);
                if (count == 0)
                        continue;
                render_ctx::draw_instanced(blade_mesh,
                        render_ctx::material_get(color_flower[tone], false, true, 0.0f, true),
                        batches[3 + tone].data(), count);
        }

        //花心一批（暖白微发光，双面）
        const uint32_t core_count = static_cast<uint32_t>(batches[6].size() / 16u);
        if (core_count > 0)
                render_ctx::draw_instanced(blade_mesh,
                        render_ctx::material_get(color_flower_core, false, true, 0.12f, true),
                        batches[6].data(), core_count);
}

//绘制河岸碎石（仅可视区内，按位置哈希分三档暖色实例化）
void Terrain::draw_pebbles(void)
{
        const vec2& focus = view::focus();
        const float half_w = view::visible_half_width() + setting::terrain_cull_margin;
        const float half_h = view::visible_half_height() + setting::terrain_cull_margin;

        //三档色调各一批
        std::array<std::vector<float>, 3> batches;
        for (auto& batch : batches)
                batch.reserve(pebbles.size() * 16u / 3u);

        for (const pebble& item : pebbles)
        {
                if (item.pos.x < focus.x - half_w || item.pos.x > focus.x + half_w
                        || item.pos.y < focus.y - half_h || item.pos.y > focus.y + half_h)
                        continue;

                //位置哈希分桶（稳定：同一颗碎石每帧落入同一色调桶）
                const uint32_t hash = static_cast<uint32_t>(item.pos.x * 7.0f)
                        ^ static_cast<uint32_t>(item.pos.y * 13.0f);
                const uint32_t tone = hash % 3u;

                //半埋的卵石：扁平球体
                float transform[16];
                const float position[3] = { item.pos.x, 0.0f, item.pos.y };
                const float scale[3] = { item.radius, item.radius * 0.55f, item.radius };
                render_ctx::transform_build(transform, position, 0.0f, 0.0f, 0.0f, scale);
                std::vector<float>& batch = batches[tone];
                batch.insert(batch.end(), transform, transform + 16);
        }

        const SilverEngine::Mesh_Handle sphere = render_ctx::mesh_sphere();
        for (int tone = 0; tone < 3; ++tone)
        {
                const uint32_t count = static_cast<uint32_t>(batches[tone].size() / 16u);
                if (count == 0)
                        continue;
                render_ctx::draw_instanced(sphere, render_ctx::material_get(color_pebble[tone]),
                        batches[tone].data(), count);
        }
}
