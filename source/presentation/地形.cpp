#include "地形.h"
#include "常量表.h"
#include "设置数据.h"
#include "视口.h"

/*
地形实现

坐标系：
世界坐标 (x, y) 映射到 3D (x, 0, y)，故本文件里所有"高度"都是 3D 的 y 值。
各图层由低到高分层（底色 -0.6 / 色斑 -0.45 / 浅滩 -0.3 / 河面 -0.15，植被与碎石自 0 向上），
互不共面：共面会让深度测试产生抖动（画面闪烁）。

河道构造：
中心线 x = 主正弦 + 次正弦（两分量振幅之和小于地图半宽，故河道必定在图内），
半宽 = 基准 + 一个独立的正弦摆动，于是河道既蜿蜒又宽窄自然。
沿世界 z 轴等步长采样，相邻采样点之间铺两层条带：
外层是更宽的浅滩，内层是河面，最上面叠一条加性高光作为"水光"。

植被：
按固定网格撒点，每格随机 0~N 株草、并按概率点缀花朵；
落在河面（含浅滩）之内的格子整体跳过 —— 水里不长草，也省下无用的绘制。

裁剪：
全图植被过万，draw_plants 只绘制可视区（含余量）内的植株；
裁剪范围取 view::focus() 与 view::visible_half_*，故跟随相机与视野缩放自动适配。
*/

using namespace Stardust_Barrage;

//配色与几何辅助（集中在此，便于统一调色）
namespace
{
        //圆周率（弧度换算用）
        constexpr float pi = numbers::pi_v<float>;

        //草地底色
        constexpr Color color_grass_base{ 20, 42, 34, 255 };
        //草皮色斑：暗
        constexpr Color color_grass_patch_dark{ 15, 32, 28, 255 };
        //草皮色斑：亮
        constexpr Color color_grass_patch_light{ 28, 56, 42, 255 };
        //草叶：基础 / 亮 / 暗（三档随机取色，使草地有层次）
        //明度比纯背景草色高一档：草叶细，若与底色对比太弱，远看就只剩一片绿
        constexpr Color color_blade{ 56, 120, 74, 255 };
        constexpr Color color_blade_light{ 84, 164, 100, 255 };
        constexpr Color color_blade_dark{ 40, 88, 58, 255 };
        //花朵：粉 / 白 / 金
        constexpr Color color_flower_pink{ 236, 148, 196, 255 };
        constexpr Color color_flower_white{ 232, 238, 248, 255 };
        constexpr Color color_flower_gold{ 238, 212, 128, 255 };
        //花心亮色
        constexpr Color color_flower_core{ 255, 246, 214, 255 };
        //河岸浅滩（比草地亮一档的沙石色，河与草的界线因此一眼可辨）
        constexpr Color color_river_bank{ 74, 78, 66, 255 };
        //河面（蓝调须明确压过草绿，否则河道会被读成"一条深色草地"）
        constexpr Color color_river{ 30, 68, 112, 255 };
        //河面流动高光（加性；alpha 单独给，故此处只取色相）
        constexpr Color color_river_glow{ 80, 168, 224, 255 };
        //河岸碎石
        constexpr Color color_pebble{ 72, 80, 90, 255 };

        //植被基部高度：略低于地表，使草叶像是"从地里长出来"而非浮在面上
        constexpr float blade_base_y = -0.5f;

        //贴地四边形（两个三角拼成；left/right 为两端横向边界，z0/z1 为两端纵向坐标）
        inline void draw_ground_quad(float left0, float right0, float left1, float right1,
                float z0, float z1, float y, Color color)
        {
                Vector3 a{ left0, y, z0 };
                Vector3 b{ right0, y, z0 };
                Vector3 c{ right1, y, z1 };
                Vector3 d{ left1, y, z1 };

                DrawTriangle3D(a, b, c, color);
                DrawTriangle3D(a, c, d, color);
        }
}

//构造：先生成一版地表，主菜单期间即可见
Terrain::Terrain(void)
{
        regenerate();
}

//重新生成整张地图的地表布局
void Terrain::regenerate(void)
{
        /*
        三个正弦分量的相位每局重随机：同一张地图的河道走向因此次次不同。
        但纯随机会让河道整条蜿蜒到地图边角，开局视野里便一滴水都看不见 ——
        "地图上有河"就成了一句空话。故对主 / 次相位做一次拒绝采样：
        河道中心线在出生点附近（z = 0）偏得太远就重抽。
        尝试次数用尽即接受当前相位，绝不因为凑不出合适相位而空转。
        */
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
}

//[0,1) 随机浮点
float Terrain::rand01(void)
{
        //引擎随机器只提供整数区间，故按千分之一分辨率换算
        constexpr int scale = 100000;
        return static_cast<float>(rng(0, scale - 1)) / static_cast<float>(scale);
}

//[lo, hi) 随机浮点
float Terrain::rand_range(float lo, float hi)
{
        return lo + (hi - lo) * rand01();
}

//河道中心线的 x 坐标
float Terrain::river_center(float z) const
{
        float main = setting::river_bend_amplitude_main
                * std::sin(2.0f * pi * z / setting::river_bend_wavelength_main + phase_main);
        float sub = setting::river_bend_amplitude_sub
                * std::sin(2.0f * pi * z / setting::river_bend_wavelength_sub + phase_sub);

        return main + sub;
}

//河道半宽
float Terrain::river_width(float z) const
{
        float swing = setting::river_half_width_swing
                * std::sin(2.0f * pi * z / (setting::river_bend_wavelength_sub * 0.8f) + phase_width);

        return setting::river_half_width + swing;
}

//第 index 个采样点的 z 坐标（钳制在地图纵向范围之内）
float Terrain::node_z(int index) const
{
        float hh = setting::map_half_height;
        float z = -hh + static_cast<float>(index) * setting::river_sample_step;

        if (z > hh)
                z = hh;
        else if (z < -hh)
                z = -hh;

        return z;
}

//生成河道采样
void Terrain::build_river(void)
{
        float hh = setting::map_half_height;

        //采样点覆盖整张地图的纵向范围：末点由 node_z 钳到边界上
        int count = static_cast<int>(std::ceil(hh * 2.0f / setting::river_sample_step)) + 1;

        river.clear();
        river.reserve(static_cast<size_t>(count));

        for (int i = 0; i < count; i++)
        {
                float z = node_z(i);

                river_node item;
                item.center_x = river_center(z);
                item.half_width = river_width(z);
                river.push_back(item);
        }
}

//生成草皮色斑
void Terrain::build_patches(void)
{
        float hw = setting::map_half_width;
        float hh = setting::map_half_height;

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
        float hw = setting::map_half_width;
        float hh = setting::map_half_height;
        float cell = setting::vegetation_cell;

        int cols = static_cast<int>(std::ceil(hw * 2.0f / cell));
        int rows = static_cast<int>(std::ceil(hh * 2.0f / cell));

        grasses.clear();
        flowers.clear();

        //预留容量取"每格平均 1.5 株草"与"每格 1/8 概率出花"的估算值，避免反复扩容
        size_t cells = static_cast<size_t>(cols) * static_cast<size_t>(rows);
        grasses.reserve(cells * 2u);
        flowers.reserve(cells / 8u + 1u);

        const Color blade_tone[3] = { color_blade, color_blade_light, color_blade_dark };
        const Color flower_tone[3] = { color_flower_pink, color_flower_white, color_flower_gold };

        for (int ix = 0; ix < cols; ix++)
        {
                for (int iz = 0; iz < rows; iz++)
                {
                        float cell_x = -hw + (static_cast<float>(ix) + 0.5f) * cell;
                        float cell_z = -hh + (static_cast<float>(iz) + 0.5f) * cell;

                        //河面与浅滩之内不长草：水流干净，也省下无用的绘制
                        float center = river_center(cell_z);
                        float water = river_width(cell_z) + setting::river_bank_extra;
                        if (std::fabs(cell_x - center) < water)
                                continue;

                        //草丛：每格随机 0 ~ vegetation_grass_per_cell 株
                        int count = static_cast<int>(rng(0, setting::vegetation_grass_per_cell));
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
                                item.color = blade_tone[rng(0, 2)];
                                grasses.push_back(item);
                        }

                        //花朵：按概率零散点缀在草丛之间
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
                                item.color = flower_tone[rng(0, 2)];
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
                float z0 = node_z(static_cast<int>(i));
                float z1 = node_z(static_cast<int>(i) + 1);

                //两岸各撒几颗
                for (int side = 0; side < 2; side++)
                {
                        float sign = (side == 0) ? -1.0f : 1.0f;

                        for (int k = 0; k < setting::river_pebble_per_segment; k++)
                        {
                                float z = rand_range(z0, z1);
                                float offset = river_width(z)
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

//绘制地表
void Terrain::draw(void) const
{
        draw_ground();
        draw_river();

        //草丛、花朵与碎石属于"细节层"，受设置开关控制；
        //草地与河道是地表的底线，不随开关消失
        if (config::get().render.terrain_detail)
        {
                draw_plants();
                draw_pebbles();
        }
}

//绘制草地底色与草皮色斑
void Terrain::draw_ground(void) const
{
        //底色：一张覆盖全图的大平面
        DrawPlane(Vector3{ 0.0f, setting::ground_base_height, 0.0f },
                Vector2{ setting::map_half_width * 2.0f, setting::map_half_height * 2.0f },
                color_grass_base);

        //色斑：贴地圆盘铺出深浅不匀的草皮（数量仅数十，无需裁剪）
        for (const patch& item : patches)
        {
                DrawCircle3D(Vector3{ item.pos.x, setting::ground_patch_height, item.pos.y },
                        item.radius, Vector3{ 1.0f, 0.0f, 0.0f }, 90.0f, item.color);
        }
}

//绘制河道（浅滩 + 河面 + 水光）
void Terrain::draw_river(void) const
{
        if (river.size() < 2)
                return;

        constexpr float bank = setting::river_bank_extra;

        //浅滩：比河面更宽一档的条带，先铺底层
        for (size_t i = 0; i + 1 < river.size(); i++)
        {
                const river_node& a = river[i];
                const river_node& b = river[i + 1];

                draw_ground_quad(a.center_x - a.half_width - bank,
                        a.center_x + a.half_width + bank,
                        b.center_x - b.half_width - bank,
                        b.center_x + b.half_width + bank,
                        node_z(static_cast<int>(i)), node_z(static_cast<int>(i) + 1),
                        setting::river_bank_height, color_river_bank);
        }

        //河面：窄一档的条带叠在浅滩之上
        for (size_t i = 0; i + 1 < river.size(); i++)
        {
                const river_node& a = river[i];
                const river_node& b = river[i + 1];

                draw_ground_quad(a.center_x - a.half_width, a.center_x + a.half_width,
                        b.center_x - b.half_width, b.center_x + b.half_width,
                        node_z(static_cast<int>(i)), node_z(static_cast<int>(i) + 1),
                        setting::river_surface_height, color_river);
        }

        //水光：河面中央的加性窄带，宽度随时间缓慢起伏（纯视觉，无玩法含义）
        float flow = 0.75f + 0.25f * std::sin(static_cast<float>(GetTime()) * 1.2f);

        BeginBlendMode(BLEND_ADDITIVE);
        for (size_t i = 0; i + 1 < river.size(); i++)
        {
                const river_node& a = river[i];
                const river_node& b = river[i + 1];

                float wa = a.half_width * 0.44f * flow;
                float wb = b.half_width * 0.44f * flow;

                draw_ground_quad(a.center_x - wa, a.center_x + wa, b.center_x - wb,
                        b.center_x + wb, node_z(static_cast<int>(i)),
                        node_z(static_cast<int>(i) + 1), setting::river_surface_height + 0.06f,
                        Color{ color_river_glow.r, color_river_glow.g, color_river_glow.b, 62 });
        }
        EndBlendMode();
}

//绘制草丛与花朵（仅可视区内）
void Terrain::draw_plants(void) const
{
        const vec2& focus = view::focus();
        float half_w = view::visible_half_width() + setting::terrain_cull_margin;
        float half_h = view::visible_half_height() + setting::terrain_cull_margin;

        float left = focus.x - half_w;
        float right = focus.x + half_w;
        float top = focus.y - half_h;
        float bottom = focus.y + half_h;

        //草丛密而细，先铺草，再把花朵叠在其上
        for (const blade& item : grasses)
        {
                if (item.pos.x < left || item.pos.x > right || item.pos.y < top
                        || item.pos.y > bottom)
                        continue;

                draw_blade(item);
        }

        for (const blade& item : flowers)
        {
                if (item.pos.x < left || item.pos.x > right || item.pos.y < top
                        || item.pos.y > bottom)
                        continue;

                draw_blade(item);
        }
}

//绘制河岸碎石（仅可视区内）
void Terrain::draw_pebbles(void) const
{
        const vec2& focus = view::focus();
        float half_w = view::visible_half_width() + setting::terrain_cull_margin;
        float half_h = view::visible_half_height() + setting::terrain_cull_margin;

        float left = focus.x - half_w;
        float right = focus.x + half_w;
        float top = focus.y - half_h;
        float bottom = focus.y + half_h;

        for (const pebble& item : pebbles)
        {
                if (item.pos.x < left || item.pos.x > right || item.pos.y < top
                        || item.pos.y > bottom)
                        continue;

                //半埋的卵石：低矮圆台，段数取低（数量与河道长度同阶）
                DrawCylinderEx(Vector3{ item.pos.x, 0.0f, item.pos.y },
                        Vector3{ item.pos.x, item.radius * 0.85f, item.pos.y },
                        item.radius, item.radius * 0.55f, 6, color_pebble);
        }
}

//绘制单株植被：两个正交三角面合成一株（花朵另叠一颗亮心）
void Terrain::draw_blade(const blade& item) const
{
        //朝向给出叶面倾倒方向，其垂直方向给出叶根宽度
        float dir_x = std::cos(item.angle);
        float dir_z = std::sin(item.angle);
        float half = item.width * 0.5f;
        float lean = item.width * 0.6f;
        float top = blade_base_y + item.height;

        /*
        十字草：绕竖轴正交的两个三角面
        单面草在侧对视线时会退化成一条线（2.5D 斜俯视下约有一半草叶处于这个角度），
        成片草丛因此看起来稀稀拉拉；两个正交面保证任何视角下都有一面朝向着相机
        */
        const float face_turn[2][2] = { { dir_x, dir_z }, { dir_z, -dir_x } };

        Vector3 crown{};

        for (int f = 0; f < 2; f++)
        {
                float fx = face_turn[f][0];
                float fz = face_turn[f][1];

                //宽度轴：与倾倒方向在水平面内正交
                Vector3 left{ item.pos.x - fz * half, blade_base_y, item.pos.y + fx * half };
                Vector3 right{ item.pos.x + fz * half, blade_base_y, item.pos.y - fx * half };
                Vector3 tip{ item.pos.x + fx * lean, top, item.pos.y + fz * lean };

                DrawTriangle3D(left, right, tip, item.color);

                if (f == 0)
                        crown = tip;
        }

        //花心：自花冠顶点再向上伸出的小三角，使"花"与"草"一眼可辨
        if (item.flower)
        {
                float core = item.width * 0.30f;

                Vector3 c1{ crown.x - dir_z * core, crown.y + core * 1.6f, crown.z + dir_x * core };
                Vector3 c2{ crown.x + dir_z * core, crown.y + core * 1.6f, crown.z - dir_x * core };

                DrawTriangle3D(crown, c1, c2, color_flower_core);
        }
}
