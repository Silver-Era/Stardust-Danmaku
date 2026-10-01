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
        //玩家本体（冷调铂金：偏银白。三套色系由此分开——玩家银白、小兵宝蓝、精英近黑红）
        constexpr Color color_hero{ 232, 238, 246, 255 };
        //玩家棱线与高光（近白：棱上的高光是金属块最典型的光学特征）
        constexpr Color color_hero_core{ 252, 254, 255, 255 };
        //玩家表面花纹（较棱线略暗，避免整块过曝成一片白）
        constexpr Color color_hero_pattern{ 198, 208, 226, 255 };
        //玩家瞄准指示
        constexpr Color color_aim{ 150, 164, 190, 255 };
        //小兵本体（宝蓝色球体）
        constexpr Color color_normal{ 46, 92, 224, 255 };
        //小兵内部辉光
        constexpr Color color_normal_core{ 120, 186, 255, 255 };
        //小兵包裹条带（白色箍带）
        constexpr Color color_normal_band{ 236, 244, 255, 255 };
        //精英本体（近黑棱晶）
        constexpr Color color_elite{ 28, 28, 38, 255 };
        //精英内嵌晶体（红）
        constexpr Color color_elite_core{ 255, 74, 52, 255 };
        //精英爪尖（亮红）
        constexpr Color color_elite_claw{ 255, 108, 76, 255 };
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

//玩家立方体的表面纹样（玩家专属装饰，故不进驻几何体模块）
namespace
{
        //纹样点_取：面内参数 → 圆角表面点 → 沿法向浮出少许 → 变换到世界坐标
        //浮出的原因：与三角面共面会因深度精度不足而闪烁，也可能被面本身遮住
        inline Vector3 pattern_point_get(int face, float su, float sv, Vector3 center,
                float half_size, float spin, float scale)
        {
                Vector3 unit = rounded_cube_face_point_get(face, su, sv,
                        setting::hero_cube_round_power);

                float lift = setting::hero_cube_pattern_lift;
                unit.x *= lift;
                unit.y *= lift;
                unit.z *= lift;

                return rounded_cube_point_transform(unit, center, half_size, spin, scale);
        }

        //玩家立方体表面纹样：六个面各绘若干档"回字纹"方框与一枚面心菱形
        //<1>方框沿面的参数空间绘制，故无论圆角把面收成什么形状，纹样都贴着表面
        //<2>每边切成若干段：圆角化之后面已不是平面，一条长直线会被表面"切"进去，分段可减轻
        //<3>纹样与本体共用同一组 spin / scale，于是天然同步转动与呼吸，无需另行对齐
        //<4>最外档紧贴棱边，用近白色充作十二根棱的高光，是"金属实心感"的主要来源；
        //   内侧各档与面心菱形用略暗的白，与外档拉开层次，避免整块过曝成一片白
        void draw_cube_pattern(Vector3 center, float half_size, float spin, float scale)
        {
                //六个面、四边形四个角
                constexpr int face_count = 6;
                constexpr int corner_count = 4;

                //面心菱形半径：取最内档方框的一半，形成由外向内收拢的层次
                float diamond = setting::hero_cube_pattern_ratio[
                        setting::hero_cube_pattern_ring - 1] * 0.5f;

                for (int face = 0; face < face_count; face++)
                {
                        //---------- 回字纹方框：逐边采样成折线 ----------
                        for (int ring = 0; ring < setting::hero_cube_pattern_ring; ring++)
                        {
                                float r = setting::hero_cube_pattern_ratio[ring];

                                //最外档（ring 为 0）作棱线高光，其余各档作回字纹本体
                                Color line = (ring == 0) ? color_hero_core : color_hero_pattern;

                                //四角的面内参数，按绕行顺序排列、首尾相接
                                const float corner_u[corner_count] = { r, -r, -r, r };
                                const float corner_v[corner_count] = { r, r, -r, -r };

                                for (int edge = 0; edge < corner_count; edge++)
                                {
                                        int next = (edge + 1) % corner_count;

                                        for (int seg = 0; seg < setting::hero_cube_pattern_segment;
                                                seg++)
                                        {
                                                float t0 = static_cast<float>(seg)
                                                        / setting::hero_cube_pattern_segment;
                                                float t1 = static_cast<float>(seg + 1)
                                                        / setting::hero_cube_pattern_segment;

                                                float u0 = corner_u[edge]
                                                        + (corner_u[next] - corner_u[edge]) * t0;
                                                float v0 = corner_v[edge]
                                                        + (corner_v[next] - corner_v[edge]) * t0;
                                                float u1 = corner_u[edge]
                                                        + (corner_u[next] - corner_u[edge]) * t1;
                                                float v1 = corner_v[edge]
                                                        + (corner_v[next] - corner_v[edge]) * t1;

                                                DrawLine3D(pattern_point_get(face, u0, v0, center,
                                                        half_size, spin, scale),
                                                        pattern_point_get(face, u1, v1, center,
                                                                half_size, spin, scale),
                                                        line);
                                        }
                                }
                        }

                        //---------- 面心菱形：旋转 45 度的四边形，四边各一段 ----------
                        const float diamond_u[corner_count] = { 0.0f, diamond, 0.0f, -diamond };
                        const float diamond_v[corner_count] = { diamond, 0.0f, -diamond, 0.0f };

                        for (int edge = 0; edge < corner_count; edge++)
                        {
                                int next = (edge + 1) % corner_count;

                                DrawLine3D(pattern_point_get(face, diamond_u[edge],
                                        diamond_v[edge], center, half_size, spin, scale),
                                        pattern_point_get(face, diamond_u[next],
                                                diamond_v[next], center, half_size, spin, scale),
                                        color_hero_pattern);
                        }
                }
        }
}

//敌人几何：小兵走"球体 + 箍带"，精英走"棱晶 + 晶刺 + 爪"，两套语汇刻意不混用
namespace
{
        //小兵：宝蓝色球体，内透辉光，外裹数条白色条带
        //刻意不给手臂——双臂语汇整组留给精英，于是"有没有手臂"本身就是一眼可辨的类型信号
        void draw_normal_foe(Vector2 center, float radius, float body_h, bool detail, Color body,
                Color core, float now)
        {
                //球心抬到身高中部；球半径略大于碰撞半径，看起来更有实体感
                Vector3 ball{ center.x, body_h * 0.55f, center.y };
                float ball_r = radius * 1.05f;

                //内辉光：加性小球，让球有"能量自内部透出"的观感
                BeginBlendMode(BLEND_ADDITIVE);
                DrawSphereEx(ball, ball_r * 0.74f, 6, 6, fade_glow(core, 0.34f));
                EndBlendMode();

                DrawSphereEx(ball, ball_r, setting::mob_sphere_rings, setting::mob_sphere_slices,
                        body);

                //条带是"近看才有"的细节，远距离敌人省下这一层图元
                if (!detail)
                        return;

                /*
                包裹条带：每条沿一段球面大圆铺开，由若干细柱首尾相接而成
                <1>三条大圆各取一个倾斜角与反向自转，任何角度看过去都有条带横在球面上
                <2>条带整体浮出球面 2%，两端再多翘一截，形成参考图上那种"箍带翘角"
                <3>拼段而非一次画整条弧：raylib 没有三维弧基元，柱段是唯一可用语言
                */
                float band_r = ball_r * 1.02f;
                float band_thick = ball_r * 0.085f;
                float span = 2.7f;

                for (int band = 0; band < setting::mob_band_count; band++)
                {
                        //偶数条与奇数条反向自转，避免整群敌人像同一台机器上的零件
                        float tilt = 0.46f + 0.30f * band;
                        float spin = now * 0.24f * ((band % 2 == 0) ? 1.0f : -1.0f)
                                + 1.15f * band;

                        //以 spin 为方位角、tilt 为仰角，构造该条大圆的两个正交基轴
                        Vector3 axis_a{ cosf(spin), 0.0f, sinf(spin) };
                        Vector3 axis_b{ -sinf(spin) * cosf(tilt), sinf(tilt),
                                cosf(spin) * cosf(tilt) };

                        //弧的起点随自转缓慢移动
                        float start = now * 0.35f * ((band % 2 == 0) ? -1.0f : 1.0f) + band;

                        for (int seg = 0; seg < setting::mob_band_segment; seg++)
                        {
                                float t0 = static_cast<float>(seg) / setting::mob_band_segment;
                                float t1 = static_cast<float>(seg + 1)
                                        / setting::mob_band_segment;

                                //越靠弧的两端越外翘，中段贴合球面
                                float w0 = 1.0f + setting::mob_band_tip_extra
                                        * fabsf(t0 - 0.5f) * 2.0f;
                                float w1 = 1.0f + setting::mob_band_tip_extra
                                        * fabsf(t1 - 0.5f) * 2.0f;

                                Vector3 p0 = sphere_circle_point_get(ball, band_r * w0, axis_a,
                                        axis_b, start + span * t0);
                                Vector3 p1 = sphere_circle_point_get(ball, band_r * w1, axis_a,
                                        axis_b, start + span * t1);

                                DrawCylinderEx(p0, p1, band_thick, band_thick * 0.88f, 4,
                                        color_normal_band);
                        }
                }
        }

        /*
        精英：按参考图复刻的晶簇魔物
        构造自上而下为——顶部双角、头冠、菱形核心（含斜向能量条）、肩甲、分段棱锥臂、弯钩爪、下摆尖刺
        <1>横向尺寸（体宽与各部粗细）按体半径 R 现算，纵向长度按体高 H 现算：
           这两组比例随敌人体型变化，混用会让高瘦与矮胖的精英走形
        <2>全部由 raylib 三维基元拼出，不引入网格资源，也不使用 rlgl 底层调用
        <3>摆臂相位取世界坐标，避免整屏精英同步摆动
        */
        void draw_elite_foe(Vector2 center, float radius, float body_h, float side_x,
                float side_z, bool detail, Color body, Color core, Color claw, float now,
                float seed)
        {
                //体半径与体高的简写
                float R = radius;
                float H = body_h;

                //核心：中心高度、最宽半径、自最宽处向上下收尖的距离
                float core_y = H * 0.55f;
                float core_r = R * 1.05f;
                float core_tip = H * 0.42f;

                //前向单位向量：由侧向绕竖直轴旋转 90 度得到
                float face_x = side_z;
                float face_z = -side_x;

                //---------- 核心：上下两段六棱锥对拼成菱形多面体 ----------
                DrawCylinderEx(Vector3{ center.x, core_y, center.y },
                        Vector3{ center.x, core_y + core_tip, center.y }, core_r, R * 0.06f,
                        6, body);
                DrawCylinderEx(Vector3{ center.x, core_y, center.y },
                        Vector3{ center.x, core_y - core_tip, center.y }, core_r, R * 0.06f,
                        6, body);

                /*
                核心表面的斜向能量条：加性细棱柱，浮在核心表面之外一点点
                <1>径向取 core_r * 1.02，略大于六棱柱的外接圆，保证不会被核心自身挡掉
                <2>两端的方位角不同，于是柱面上呈现一道斜纹，与参考图里核心的红色裂纹同构
                <3>两条绕竖直轴左右分列，正面看过去是一个张开的"V"字
                */
                BeginBlendMode(BLEND_ADDITIVE);
                for (int band = 0; band < setting::elite_core_band_count; band++)
                {
                        float sign = (band == 0) ? 1.0f : -1.0f;
                        float theta_top = 0.52f * sign;
                        float theta_bottom = 1.02f * sign;

                        Vector3 top{ center.x + (face_x * cosf(theta_top)
                                        + side_x * sinf(theta_top)) * core_r * 1.02f,
                                core_y + core_r * 0.45f,
                                center.y + (face_z * cosf(theta_top)
                                        + side_z * sinf(theta_top)) * core_r * 1.02f };
                        Vector3 bottom{ center.x + (face_x * cosf(theta_bottom)
                                        + side_x * sinf(theta_bottom)) * core_r * 1.02f,
                                core_y - core_r * 0.45f,
                                center.y + (face_z * cosf(theta_bottom)
                                        + side_z * sinf(theta_bottom)) * core_r * 1.02f };

                        DrawCylinderEx(top, bottom, core_r * 0.10f, core_r * 0.10f, 4,
                                fade_glow(core, 0.55f));
                }
                EndBlendMode();

                /*
                顶部双角：自核心上部向斜上外方伸出的长锥
                <1>根段近黑、末段转亮红，还原参考图里角由暗到亮的渐变
                <2>方向略偏向后，正面看时两根角不会与核心轮廓糊成一团
                */
                for (int i = 0; i < setting::elite_horn_count; i++)
                {
                        float sign = (i == 0) ? -1.0f : 1.0f;

                        //角的方向：向外为主、向上为辅，另带一点向后的分量
                        float dx = side_x * sign * 0.62f - face_x * 0.12f;
                        float dz = side_z * sign * 0.62f - face_z * 0.12f;
                        float dy = 0.78f;
                        float dn = sqrtf(dx * dx + dy * dy + dz * dz);
                        dx /= dn;
                        dy /= dn;
                        dz /= dn;

                        Vector3 root{ center.x + dx * core_r * 0.44f, core_y + core_tip * 0.86f,
                                center.y + dz * core_r * 0.44f };

                        //角分两段：根段粗、末段细，末端收成一点
                        float seg_root = H * 0.36f;
                        float seg_tip = H * 0.26f;
                        Vector3 mid{ root.x + dx * seg_root, root.y + dy * seg_root,
                                root.z + dz * seg_root };
                        Vector3 tip{ mid.x + dx * seg_tip, mid.y + dy * seg_tip,
                                mid.z + dz * seg_tip };

                        DrawCylinderEx(root, mid, R * 0.17f, R * 0.10f, 4, body);
                        DrawCylinderEx(mid, tip, R * 0.10f, R * 0.012f, 4, claw);
                }

                //---------- 头冠：双角之间的一组黑刺，居中一根最长 ----------
                for (int i = 0; i < setting::elite_crown_spike_count; i++)
                {
                        //居中的序号为 1，另外两根向左右前方各偏一档
                        float lean = static_cast<float>(i) - 1.0f;
                        float dx = (face_x * 0.42f + side_x * 0.34f) * lean;
                        float dz = (face_z * 0.42f + side_z * 0.34f) * lean;

                        Vector3 root{ center.x + dx * core_r * 0.72f, core_y + core_tip * 0.88f,
                                center.y + dz * core_r * 0.72f };

                        //副刺比主刺短且更偏，三根一样齐会显得呆板
                        float len = H * (0.45f - 0.14f * fabsf(lean));
                        Vector3 tip{ root.x + dx * len * 1.6f, root.y + len,
                                root.z + dz * len * 1.6f };

                        DrawCylinderEx(root, tip, R * 0.12f, R * 0.012f, 4, body);
                }

                //---------- 肩甲：左右各一块矮棱块与一根外向短刺 ----------
                //肩甲撑起横向轮廓，远距离也保留
                float shoulder_y = core_y + core_tip * 0.10f;

                for (int i = 0; i < 2; i++)
                {
                        float sign = (i == 0) ? -1.0f : 1.0f;
                        float px = center.x + side_x * sign * core_r * 0.92f;
                        float pz = center.y + side_z * sign * core_r * 0.92f;

                        //矮棱块：上下略收的六棱柱
                        DrawCylinderEx(Vector3{ px, shoulder_y - H * 0.08f, pz },
                                Vector3{ px, shoulder_y + H * 0.08f, pz },
                                R * 0.34f, R * 0.27f, 6, body);

                        //外向短刺：自肩甲斜向外上方
                        float dx = side_x * sign * 0.86f + face_x * 0.14f;
                        float dz = side_z * sign * 0.86f + face_z * 0.14f;
                        float dy = 0.44f;
                        float dn = sqrtf(dx * dx + dy * dy + dz * dz);
                        dx /= dn;
                        dy /= dn;
                        dz /= dn;

                        float spike_len = H * 0.26f;
                        DrawCylinderEx(Vector3{ px, shoulder_y + H * 0.05f, pz },
                                Vector3{ px + dx * spike_len,
                                        shoulder_y + H * 0.05f + dy * spike_len,
                                        pz + dz * spike_len },
                                R * 0.11f, R * 0.012f, 4, body);
                }

                /*
                双臂与弯钩爪：只在近景绘制
                臂爪是"近看才有"的细节，远距离省下这一整层，把预算留给轮廓性的核心、角与下摆
                */
                if (detail)
                {
                        //臂分两节：上臂与下臂的长度以体高为基准
                        float arm_upper = H * 0.26f;
                        float arm_fore = H * 0.23f;

                        for (int i = 0; i < 2; i++)
                        {
                                float sign = (i == 0) ? -1.0f : 1.0f;

                                //摆臂：相位取世界坐标，避免整屏同步
                                float swing = sinf(now * 1.7f + seed * 0.013f
                                        + (sign > 0.0f ? 1.6f : 0.0f)) * R * 0.10f;

                                //肩点自核心上部生出，臂因此从"胸口"高度向两侧横向展开
                                Vector3 shoulder{ center.x + side_x * sign * core_r * 0.86f,
                                        core_y + core_tip * 0.06f,
                                        center.y + side_z * sign * core_r * 0.86f };

                                //肘部带一点下垂与摆动，腕部再垂一档——参考图里两臂是略向下垂的
                                Vector3 elbow{ shoulder.x + side_x * sign * arm_upper,
                                        shoulder.y - H * 0.03f + swing * 0.6f,
                                        shoulder.z + side_z * sign * arm_upper };
                                Vector3 wrist{ elbow.x + side_x * sign * arm_fore,
                                        elbow.y - H * 0.10f + swing,
                                        elbow.z + side_z * sign * arm_fore };

                                //上臂棱锥：肩端粗、肘端细，收窄约 37%
                                DrawCylinderEx(shoulder, elbow, R * 0.30f, R * 0.19f, 4, body);
                                //前臂棱锥：续收约 32%，两段之间因此露出一道肘部折角
                                DrawCylinderEx(elbow, wrist, R * 0.19f, R * 0.13f, 4, body);

                                /*
                                爪：大块弯钩，朝下内弯
                                <1>每根钩由两段棱锥首尾相接折出弯势：raylib 没有三维弧基元，
                                   用两段直锥折出折角，观感上就是一只带弯度的钩
                                <2>第一段以向下为主、略沿臂向外；第二段折回下方并内勾，钩尖因此收回
                                <3>主钩绕腕端扇形张开，末位另有一根反向的拇指钩
                                */
                                int hook_total = setting::elite_claw_count + 1;

                                for (int hook = 0; hook < hook_total; hook++)
                                {
                                        bool opposed = (hook == setting::elite_claw_count);

                                        float spread = opposed ? 1.05f
                                                : (static_cast<float>(hook)
                                                        / static_cast<float>(
                                                                setting::elite_claw_count - 1)
                                                        - 0.5f) * 1.30f;

                                        //第一段方向：向下为主，向外与前后按张角分摊
                                        float d1x = side_x * sign * 0.30f
                                                + face_x * spread * 0.62f;
                                        float d1z = side_z * sign * 0.30f
                                                + face_z * spread * 0.62f;
                                        float d1y = -0.95f;
                                        float n1 = sqrtf(d1x * d1x + d1y * d1y + d1z * d1z);
                                        d1x /= n1;
                                        d1y /= n1;
                                        d1z /= n1;

                                        float hook_seg_1 = H * 0.18f;
                                        Vector3 knuckle{ wrist.x + d1x * hook_seg_1,
                                                wrist.y + d1y * hook_seg_1,
                                                wrist.z + d1z * hook_seg_1 };

                                        //第二段方向：折回下方并向内勾，钩尖由此收回
                                        float d2x = -side_x * sign * 0.42f
                                                + face_x * spread * 0.34f;
                                        float d2z = -side_z * sign * 0.42f
                                                + face_z * spread * 0.34f;
                                        float d2y = -0.88f;
                                        float n2 = sqrtf(d2x * d2x + d2y * d2y + d2z * d2z);
                                        d2x /= n2;
                                        d2y /= n2;
                                        d2z /= n2;

                                        float hook_seg_2 = H * 0.16f;
                                        Vector3 tip{ knuckle.x + d2x * hook_seg_2,
                                                knuckle.y + d2y * hook_seg_2,
                                                knuckle.z + d2z * hook_seg_2 };

                                        //钩根近黑、钩尖转亮红
                                        DrawCylinderEx(wrist, knuckle, R * 0.15f, R * 0.10f,
                                                4, body);
                                        DrawCylinderEx(knuckle, tip, R * 0.10f, R * 0.012f,
                                                4, claw);
                                }

                                //爪心的加性红：一小团贴在腕端，还原参考图里"爪缝透红光"的观感
                                BeginBlendMode(BLEND_ADDITIVE);
                                DrawSphereEx(Vector3{ wrist.x, wrist.y + R * 0.10f, wrist.z },
                                        R * 0.30f, 5, 5, fade_glow(core, 0.30f));
                                EndBlendMode();
                        }
                }

                /*
                下摆尖刺：自核心下部向下伸出的长短刺，参考图里像一袭裙摆
                <1>方位角绕竖直轴均匀铺开，长度按序号交替长短，避免一圈刺一样齐
                <2>方向接近竖直向下，刺因此不会横向捅出体外太远
                <3>长度以体高为基准并控制在贴地之前，否则刺尖会穿到地面之下被地形切掉
                */
                for (int i = 0; i < setting::elite_skirt_spike_count; i++)
                {
                        float azimuth = 6.2831853f * i / setting::elite_skirt_spike_count;
                        //长度交错：序号对 4 取模的余数决定档位
                        float len_k = 0.70f + 0.30f * (static_cast<float>((i * 3) % 4) / 3.0f);
                        float len = H * 0.28f * len_k;

                        float dx = cosf(azimuth);
                        float dz = sinf(azimuth);

                        //刺根：自核心下部出发，根部随后被核心盖住
                        Vector3 root{ center.x + dx * core_r * 0.55f, core_y - core_tip * 0.62f,
                                center.y + dz * core_r * 0.55f };
                        //刺尖：近乎竖直向下，末端略微向外撇
                        Vector3 tip{ root.x + dx * len * 0.22f, root.y - len * 0.96f,
                                root.z + dz * len * 0.22f };

                        DrawCylinderEx(root, tip, R * 0.11f, R * 0.012f, 4, body);
                }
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
        : hero_cube(rounded_cube_build(setting::hero_cube_subdiv,
                setting::hero_cube_round_power)),
          effects(broker)
{
        //特效模块在此完成事件订阅；渲染器本身不认识逻辑层
        //玩家立方体网格只与细分格数、圆角指数有关，构造时构建一次即可逐帧复用
}

//推进表现层一帧
void Renderer::advance(float dt)
{
        effects.advance(dt);
}

//清空活动特效并重铺地表
void Renderer::reset(void)
{
        effects.reset();

        //地表随开局重新生成：河道走向、草皮色斑与植被分布每局都不同
        terrain.regenerate();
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

        //背景在最底层（星空与参考网格）
        effects.draw_background();

        //地表紧接背景：草地、河道与植被都贴在地面上下，故居于所有实体之下
        terrain.draw();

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
        float body_y = setting::hero_render_height;
        //立方体半边长由碰撞半径派生：看起来多大与实际多大始终成同一比例
        float half_size = hero.radius * setting::hero_cube_half_size;
        float now = static_cast<float>(GetTime());

        //自转与呼吸：静止的立方体只能看到一个面，转起来才有体积感；呼吸幅度很小，只为不呆板
        float spin = now * setting::hero_cube_spin_speed;
        float breathe = 1.0f + sinf(now * 1.5f) * setting::hero_cube_breathe;

        Vector3 cube_center{ center.x, body_y, center.y };

        /*
        绘制顺序自下而上：地面光池与光环先落地，再画瞄准线，最后叠立方体本体
        地面元素贴地铺开，与悬空的立方体在深度上不重叠，不会被本体遮挡
        */
        BeginBlendMode(BLEND_ADDITIVE);
        draw_ground_pool(hero.pos, hero.radius * 2.8f, fade_glow(color_hero, 0.20f));
        EndBlendMode();
        draw_ground_ring(hero.pos, hero.radius * 2.2f, 0.0f, fade_glow(color_hero, 0.38f));

        //瞄准指示线：自立方体中心沿朝向水平伸出
        Vector3 aim_to{ center.x + hero.aim.x * 30.0f, body_y,
                center.y + hero.aim.y * 30.0f };
        DrawLine3D(cube_center, aim_to, color_aim);

        /*
        此处原先罩着一层加性球壳作外发光，现已移除，原因如下：
        <1>球壳半径取到 half_size 的 1.50~1.62 倍，而 L^power 圆角立方体的外接半径为 1.442 倍，
           球壳因此完整包住了本体
        <2>球壳先绘制并把深度写满，后绘制的本体在深度测试中被整片剔除，
           表现为"能透过玩家看到后面的草地"
        <3>本项目约定不使用 rlgl 底层调用，无法单独关闭球壳的深度写入，
           故柔光改由贴地的地面光池与光环承担——两者不与悬空的立方体竞争深度
        */

        //本体：高细分圆角立方体，逐三角面绘制
        //无敌期改用高光色，让"现在打不中"这件事从颜色上就能读出来
        Color shell = (hero.invuln > 0.0f) ? color_hero_core : color_hero;
        rounded_cube_draw(hero_cube, cube_center, half_size, spin, breathe, shell);

        //表面纹样：两档回字纹方框 + 面心菱形，与本体同步自转与呼吸
        draw_cube_pattern(cube_center, half_size, spin, breathe);

        /*
        顶部光标：立方体上方悬浮的一颗小亮核，缓慢升降
        立方体不透明，亮核若放在其内部会被完全遮住；改悬浮于顶端之上，
        既不与本体争夺深度，又保证玩家位置在混战里一眼可辨
        */
        float hover = body_y + half_size * (1.35f + 0.10f * sinf(now * 1.9f));
        DrawSphereEx(Vector3{ center.x, hover, center.y }, half_size * 0.17f, 6, 6,
                color_hero_core);

        //地面轮廓环：标出玩家的碰撞半径
        draw_ground_ring(hero.pos, hero.radius, 0.0f, color_text);
}

//绘制敌人
void Renderer::draw_enemies(vector<enemy>& list) const
{
        //可视区裁剪：细节化之后单个敌人的图元数上升，故先按视野剔除
        const vec2& focus = view::focus();
        float cull_w = view::visible_half_width() + 60.0f;
        float cull_h = view::visible_half_height() + 60.0f;

        //细节门限：远离视野中心的敌人只留主体，省下条带 / 晶刺 / 爪指
        constexpr float detail_range = 900.0f;

        float now = static_cast<float>(GetTime());

        for (enemy& foe : list)
        {
                //已回收槽位跳过
                if (!foe.valid())
                        continue;

                if (fabs(foe.pos.x - focus.x) > cull_w || fabs(foe.pos.y - focus.y) > cull_h)
                        continue;

                //按类型取色，受击期间整体闪白
                bool elite = (foe.kind == enemy_kind::elite);
                Color body = elite ? color_elite : color_normal;
                Color core = elite ? color_elite_core : color_normal_core;
                Color claw = color_elite_claw;
                if (foe.flash > 0.0f)
                {
                        body = color_flash;
                        core = color_flash;
                        claw = color_flash;
                }

                Vector2 center{ foe.pos.x, foe.pos.y };

                //身高（3D 的 y 方向）：精英整体大一号
                float body_h = elite ? setting::elite_render_height : setting::enemy_render_height;

                float offset_x = foe.pos.x - focus.x;
                float offset_y = foe.pos.y - focus.y;
                bool detail = (offset_x * offset_x + offset_y * offset_y)
                        <= detail_range * detail_range;

                //发光底衬：精英更亮更大以突出威胁等级
                BeginBlendMode(BLEND_ADDITIVE);
                draw_ground_pool(foe.pos, foe.radius * (elite ? 2.6f : 1.9f),
                        fade_glow(core, elite ? 0.22f : 0.14f));
                EndBlendMode();

                //精英在地面补一圈外环，使威胁等级一眼可辨
                if (elite)
                        draw_ground_ring(foe.pos, foe.radius + 5.0f, 0.0f, color_elite_core);

                /*
                朝向：敌人每帧朝玩家重算速度方向，故速度方向即"面朝方向"。
                小兵是球体，朝向只喂给条带相位；精英的双臂沿朝向的垂直方向张开，
                于是它始终像张开双手扑过来。摆臂相位取世界坐标，
                避免整群敌人同步摆臂而被一眼看穿
                */
                float face_x = 1.0f;
                float face_z = 0.0f;
                float speed = sqrtf(foe.vel.x * foe.vel.x + foe.vel.y * foe.vel.y);
                if (speed > 1e-3f)
                {
                        face_x = foe.vel.x / speed;
                        face_z = foe.vel.y / speed;
                }

                //横向单位向量（与朝向垂直）
                float side_x = -face_z;
                float side_z = face_x;

                //两套语汇各自成型：小兵只有球与箍带，精英只有棱晶、晶刺与爪
                if (elite)
                        draw_elite_foe(center, foe.radius, body_h, side_x, side_z, detail,
                                body, core, claw, now, foe.pos.x + foe.pos.y);
                else
                        draw_normal_foe(center, foe.radius, body_h, detail, body, core, now);
        }
}

//绘制投射物
void Renderer::draw_projectiles(vector<projectile>& list) const
{
        for (projectile& shot : list)
        {
                if (!shot.valid())
                        continue;

                //本体颜色按归属方区分；泛光与拖尾由特效模块在本体之后叠加
                Color body = (shot.owner == bullet_owner::player) ? color_shot_player
                        : color_shot_enemy;

                float shot_y = setting::projectile_render_height;

                if (shot.owner == bullet_owner::player)
                {
                        /*
                        玩家弹：光梭
                        沿速度方向拉长的柱体 + 前端实心球 + 尾端收细的小球，
                        读作"射出去的一道光矢"，与敌方弹的圆球一眼可分。
                        玩家弹速度恒定，故速度方向即弹体朝向
                        */
                        float speed = sqrtf(shot.vel.x * shot.vel.x + shot.vel.y * shot.vel.y);
                        float dir_x = 1.0f;
                        float dir_z = 0.0f;
                        if (speed > 1e-3f)
                        {
                                dir_x = shot.vel.x / speed;
                                dir_z = shot.vel.y / speed;
                        }

                        float half_len = shot.radius * 2.1f;

                        Vector3 head{ shot.pos.x + dir_x * half_len, shot_y,
                                shot.pos.y + dir_z * half_len };
                        Vector3 tail{ shot.pos.x - dir_x * half_len, shot_y,
                                shot.pos.y - dir_z * half_len };

                        DrawCylinderEx(tail, head, shot.radius * 0.80f, shot.radius * 0.80f, 6,
                                body);
                        DrawSphereEx(head, shot.radius * 0.95f, 5, 5, body);
                        DrawSphereEx(tail, shot.radius * 0.55f, 4, 4, body);

                        continue;
                }

                //敌方弹：悬空小球，离地高度便于在俯视下与地面网格拉开层次
                //弹丸数量可达数百，分段数取低：半径仅 4~5 世界单位，低分段已足够圆润
                DrawSphereEx(Vector3{ shot.pos.x, shot_y, shot.pos.y }, shot.radius, 4, 4, body);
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