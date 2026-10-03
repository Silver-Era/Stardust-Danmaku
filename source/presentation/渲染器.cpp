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
背景星空与网格 → 地表 → 投射物本体 → 投射物泛光拖尾 → 掉落物 → 敌人 → 玩家
→ 粒子与冲击环 → 边缘警示 → HUD → 滚动提示 → 受伤红闪 → 帧率计数

地图边界不再有地面显式画线：方位感改由"贴近边界时的屏幕边缘警示"与 HUD 右下角小地图承担，
故世界图层里不存在任何代表地图四边的几何体。

深度要点（3D 下易踩）：
raylib 的三维基元不带法线光照，且开启深度测试；"同心嵌套"的几何体（外圈光晕包住本体）
会被更近的外层表面遮挡，故本模块的地面光晕一律改为**贴地面偏移**的光池，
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
        //射手本体（青绿炮台）
        constexpr Color color_ranged{ 62, 176, 148, 255 };
        //射手炮口与支撑环（亮青绿）
        constexpr Color color_ranged_core{ 168, 250, 220, 255 };
        //自爆兵外壳（橙红尖弹）
        constexpr Color color_bomber{ 208, 96, 34, 255 };
        //自爆兵内核（炽黄）
        constexpr Color color_bomber_core{ 255, 206, 96, 255 };
        //精英词缀描边：迅捷（青）
        constexpr Color color_affix_swift{ 96, 240, 220, 255 };
        //精英词缀描边：护盾（蓝白）
        constexpr Color color_affix_shield{ 150, 196, 255, 255 };
        //精英词缀描边：狂暴（橙红）
        constexpr Color color_affix_rage{ 255, 126, 72, 255 };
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
        //HUD 面板底色
        constexpr Color color_panel{ 10, 14, 26, 160 };
        //HUD 面板强调条
        constexpr Color color_accent{ 90, 200, 255, 220 };
        //连击数字（暖金：与"得分/伤害"一族同色系，但更亮）
        constexpr Color color_combo{ 255, 206, 110, 255 };
        //小地图底板
        constexpr Color color_minimap_back{ 8, 12, 22, 190 };
        //小地图边框
        constexpr Color color_minimap_edge{ 90, 200, 255, 170 };
        //小地图上的普通敌人标记
        constexpr Color color_minimap_foe{ 214, 124, 124, 255 };
        //首领本体（深紫黑棱晶）
        constexpr Color color_boss{ 40, 28, 62, 255 };
        //首领内嵌核心（青紫，加性发光用）
        constexpr Color color_boss_core{ 168, 110, 255, 255 };
        //首领晶棱与悬浮环带（亮青）
        constexpr Color color_boss_edge{ 120, 220, 255, 255 };
        //首领角尖（亮品红）
        constexpr Color color_boss_horn{ 255, 120, 220, 255 };
        //掉落物：小经验（青绿）
        constexpr Color color_drop_small{ 120, 240, 200, 255 };
        //掉落物：中经验（金）
        constexpr Color color_drop_medium{ 255, 214, 110, 255 };
        //掉落物：大经验（品红）
        constexpr Color color_drop_large{ 255, 130, 230, 255 };
        //首领血条底
        constexpr Color color_boss_hp_back{ 42, 24, 48, 230 };
        //首领血条前景
        constexpr Color color_boss_hp{ 206, 96, 255, 255 };
        //经验条前景
        constexpr Color color_xp{ 96, 224, 210, 255 };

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
}

/*
建模精度与共用网格

<1>建模精度档位每帧现取（设置界面一改，下一帧的几何分段即随之变化）；
   下标做夹取，使"配置文件被手改成越界值"也不会越界访问档位表
<2>几个八面体网格与游戏状态无关（只与纵长比有关），故首次使用时构建一次并长期复用；
   放在函数内静态量上，省去在渲染器里为每个形体各加一个成员
*/
namespace
{
        //当前建模精度档位（夹到 [0, model_detail_levels - 1]）
        int model_detail_get(void)
        {
                int level = config::get().render.model_detail;
                if (level < 0)
                        level = 0;
                else if (level >= setting::model_detail_levels)
                        level = setting::model_detail_levels - 1;
                return level;
        }

        //正八面体（小兵两极晶锥用）
        const octahedron& polar_mesh(void)
        {
                static const octahedron mesh = octahedron_build(1.0f);
                return mesh;
        }

        //精英核心网格（纵长比取常量表 elite_core_elongation）
        const octahedron& elite_core_mesh(void)
        {
                static const octahedron mesh = octahedron_build(setting::elite_core_elongation);
                return mesh;
        }

        //首领外层核心网格（纵长比取常量表 boss_core_elongation）
        const octahedron& boss_core_mesh(void)
        {
                static const octahedron mesh = octahedron_build(setting::boss_core_elongation);
                return mesh;
        }

        //自爆兵外壳网格（纵长比取常量表 bomber_body_elongation）
        const octahedron& bomber_mesh(void)
        {
                static const octahedron mesh = octahedron_build(setting::bomber_body_elongation);
                return mesh;
        }

        //精英词缀 → 其地面环的颜色（无词缀时退回精英本体的红）
        inline Color affix_color_get(elite_affix affix)
        {
                switch (affix)
                {
                case elite_affix::swift:
                        return color_affix_swift;
                case elite_affix::shield:
                        return color_affix_shield;
                case elite_affix::rage:
                        return color_affix_rage;
                default:
                        return color_elite_core;
                }
        }
}

//敌人几何：小兵走"球体 + 箍带"，精英走"棱晶 + 晶刺 + 爪"，两套语汇刻意不混用
namespace
{
        //小兵：宝蓝色球体，内透辉光，外裹数条白色条带，两极各伸出一枚晶锥
        //刻意不给手臂——双臂语汇整组留给精英，于是"有没有手臂"本身就是一眼可辨的类型信号
        void draw_normal_foe(Vector2 center, float radius, float body_h, bool detail, Color body,
                Color core, float now)
        {
                //球心抬到身高中部；球半径略大于碰撞半径，看起来更有实体感
                Vector3 ball{ center.x, body_h * 0.55f, center.y };
                float ball_r = radius * 1.05f;

                //建模精度档位（球面分段、条带数量与段数都按档位取）
                int level = model_detail_get();
                int rings = setting::mob_sphere_rings_by_detail[level];
                int slices = setting::mob_sphere_slices_by_detail[level];

                //内辉光：加性小球，让球有"能量自内部透出"的观感
                BeginBlendMode(BLEND_ADDITIVE);
                DrawSphereEx(ball, ball_r * 0.74f, 6, 6, fade_glow(core, 0.34f));
                EndBlendMode();

                DrawSphereEx(ball, ball_r, rings, slices, body);

                /*
                两极晶锥：上下各一枚竖直小八面体，尖端自球面探出
                <1>球体本身没有任何方向感，加上这对晶锥后，"上下轴"一眼可读，
                   俯视下也能看出敌人是立着的而非一颗贴地的点
                <2>晶锥用八面体网格绘制，自带逐面明暗，与纯色球面形成材质对比
                <3>低档位省下这一层（档位越低图元越省）
                */
                if (level >= setting::core_edge_min_detail)
                {
                        //晶锥半径与上下偏移：尖端恰好自球面探出约 25% 球半径
                        float spike_r = ball_r * 0.30f;
                        float spike_offset = ball_r * 0.90f;

                        //两极反向自转，避免整屏小兵像同一台机器上的零件
                        float spin = now * setting::mob_core_spin_speed + center.x * 0.01f;

                        octahedron_draw(polar_mesh(), Vector3{ ball.x, ball.y + spike_offset,
                                ball.z }, spike_r, spin, 1.0f, core);
                        octahedron_draw(polar_mesh(), Vector3{ ball.x, ball.y - spike_offset,
                                ball.z }, spike_r, -spin, 1.0f, core);
                }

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

                //条带数量与段数同受建模精度档位控制
                int band_count = setting::mob_band_count_by_detail[level];
                int band_seg = setting::mob_band_segment_by_detail[level];

                for (int band = 0; band < band_count; band++)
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

                        for (int seg = 0; seg < band_seg; seg++)
                        {
                                float t0 = static_cast<float>(seg) / band_seg;
                                float t1 = static_cast<float>(seg + 1) / band_seg;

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
        构造自上而下为——顶部双角、头冠、菱形核心（含斜向能量条）、肩甲、前伸抓握臂、多指前勾爪、下摆尖刺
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

                //核心：最宽半径、自最宽处向上下收尖的距离（竖直长八面体）
                float core_r = R * setting::elite_core_radius_scale;
                float core_tip = core_r * setting::elite_core_elongation;
                //核心中心高度：由收尖距离上推，保证下尖落在贴地之上，不与地形相交
                float core_y = core_tip + H * 0.08f;

                //前向单位向量：由侧向绕竖直轴旋转 90 度得到
                float face_x = side_z;
                float face_z = -side_x;

                /*
                核心：竖直长八面体，改走几何体模块的网格绘制
                <1>从"两段四棱锥柱"改为网格后，八个三角面各自带明暗，
                   核心因此有明确的体积与受光方向，而不是一整块平色
                <2>纵长比由网格烘焙（elite_core_elongation），绘制半径给 core_r 时
                   上下尖端恰好落在 core_y ± core_tip
                */
                octahedron_draw(elite_core_mesh(), Vector3{ center.x, core_y, center.y },
                        core_r, 0.0f, 1.0f, body);

                /*
                核心棱线：达到建模精度门限时描出八面体的十二条棱
                棱线取爪尖的亮红，与核心的斜向能量条同色，读作"棱晶内部的裂纹透光"
                */
                if (model_detail_get() >= setting::core_edge_min_detail)
                        octahedron_edges_draw(elite_core_mesh(),
                                Vector3{ center.x, core_y, center.y }, core_r, 0.0f, 1.0f,
                                setting::core_edge_lift, claw);

                /*
                核心表面的斜向能量条：加性细棱柱，浮在核心表面之外一点点
                <1>径向取 core_r * 1.02，略大于核心赤道的外接圆，保证不会被核心自身挡掉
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
                双臂与抓握爪：只在近景绘制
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

                                //肩点自核心上部生出：双臂由此从"胸口"高度向前探出
                                Vector3 shoulder{ center.x + side_x * sign * core_r * 0.86f,
                                        core_y + core_tip * 0.06f,
                                        center.y + side_z * sign * core_r * 0.86f };

                                /*
                                两段臂的走向：以"前向"为主轴，向侧向略外张，再带一点下压
                                <1>上臂外张 0.34、前臂收拢到 0.16，两段之间折出一道肘角，
                                   正面看是两把向外撇出又指回前方的"八字环抱"
                                <2>竖向压得很少（不僵直平举），但不再像旧版那样垂到体侧
                                <3>摆动只施加在前臂竖向，于是观感是"爪在身前微微探抓"而非整臂抖
                                */
                                float up_len = sqrtf(1.0f + 0.34f * 0.34f + 0.18f * 0.18f);
                                float ux = face_x / up_len;
                                float uy = -0.18f / up_len;
                                float uz = face_z / up_len;
                                float ulx = side_x * sign * 0.34f / up_len;
                                float ulz = side_z * sign * 0.34f / up_len;

                                Vector3 elbow{ shoulder.x + (ux + ulx) * arm_upper,
                                        shoulder.y + uy * arm_upper,
                                        shoulder.z + (uz + ulz) * arm_upper };

                                float fore_len = sqrtf(1.0f + 0.16f * 0.16f + 0.06f * 0.06f);
                                float fx = face_x / fore_len;
                                float fy = -0.06f / fore_len;
                                float fz = face_z / fore_len;
                                float flx = side_x * sign * 0.16f / fore_len;
                                float flz = side_z * sign * 0.16f / fore_len;

                                Vector3 wrist{ elbow.x + (fx + flx) * arm_fore,
                                        elbow.y + fy * arm_fore + swing,
                                        elbow.z + (fz + flz) * arm_fore };

                                //上臂棱锥：肩端粗、肘端细，收窄约 37%
                                DrawCylinderEx(shoulder, elbow, R * 0.30f, R * 0.19f, 4, body);
                                //前臂棱锥：续收约 32%，两段之间因此露出一道肘部折角
                                DrawCylinderEx(elbow, wrist, R * 0.19f, R * 0.13f, 4, body);

                                /*
                                爪：向前张开的多指爪，指尖前勾
                                <1>每根指由两段棱锥首尾相接折出弯势：raylib 没有三维弧基元，
                                   用两段直锥折出折角，观感上就是一根带弯度的指
                                <2>第一段以向前为主、按张角在竖直方向摊开（三根指由下到上列成一扇）
                                <3>第二段折向前内、指尖朝掌心收拢并略下压，读作"正要合拢的抓"
                                <4>末位另有一根对生拇指：横向向内撇出，自下方反扣
                                */
                                int hook_total = setting::elite_claw_count + 1;

                                for (int hook = 0; hook < hook_total; hook++)
                                {
                                        bool opposed = (hook == setting::elite_claw_count);

                                        //主指的张角（-0.65 ~ +0.65，对应由下到上三根）
                                        float fan = opposed ? 0.20f
                                                : (static_cast<float>(hook)
                                                        / static_cast<float>(
                                                                setting::elite_claw_count - 1)
                                                        - 0.5f) * 1.30f;
                                        //横向分量：主指略向外，对生拇指向内撇
                                        float lat = opposed ? -sign * 0.55f : sign * 0.16f;

                                        //第一段方向：向前为主，在竖直方向按张角摊开
                                        float d1x = face_x * 0.88f + side_x * lat;
                                        float d1z = face_z * 0.88f + side_z * lat;
                                        float d1y = fan * 0.55f;
                                        float n1 = sqrtf(d1x * d1x + d1y * d1y + d1z * d1z);
                                        d1x /= n1;
                                        d1y /= n1;
                                        d1z /= n1;

                                        float hook_seg_1 = H * 0.18f;
                                        Vector3 knuckle{ wrist.x + d1x * hook_seg_1,
                                                wrist.y + d1y * hook_seg_1,
                                                wrist.z + d1z * hook_seg_1 };

                                        //第二段方向：折向前内，指尖向掌心收拢并略下压
                                        float d2x = face_x * 0.58f - side_x * lat * 1.1f;
                                        float d2z = face_z * 0.58f - side_z * lat * 1.1f;
                                        float d2y = -fan * 0.60f - 0.30f;
                                        float n2 = sqrtf(d2x * d2x + d2y * d2y + d2z * d2z);
                                        d2x /= n2;
                                        d2y /= n2;
                                        d2z /= n2;

                                        float hook_seg_2 = H * 0.16f;
                                        Vector3 tip{ knuckle.x + d2x * hook_seg_2,
                                                knuckle.y + d2y * hook_seg_2,
                                                knuckle.z + d2z * hook_seg_2 };

                                        //指根近黑、指尖转亮红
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

        /*
        射手：扁球炮塔 + 沿朝向伸出的炮管 + 贴地支撑环
        <1>与"小兵是球、精英是棱晶"两套语汇都不重合：炮管是它独有的识别特征，
           俯视下也能一眼分出"这家伙在远处放冷枪"
        <2>炮管指向由调用方给的朝向向量决定（敌人每帧朝玩家重算速度方向，
           但射手在驻停时速度为零，故朝向另由 pos→hero 方向单独传入）
        <3>图元数刻意压低：射手中后期数量可观，炮管只用一个六棱柱加一颗亮核
        */
        void draw_ranged_foe(Vector2 center, float radius, float body_h, float face_x,
                float face_z, bool detail, Color body, Color core, float now)
        {
                float R = radius;

                //炮塔：略扁的球，落在身高中部（离地不高，读作"贴地的火力点"）
                Vector3 turret{ center.x, body_h * 0.55f, center.y };
                DrawSphereEx(turret, R * 1.02f, 8, 12, body);

                //炮管：沿朝向伸出的细柱，管口略粗并带一颗亮核
                float barrel_len = R * 2.4f;
                Vector3 muzzle{ turret.x + face_x * barrel_len,
                        turret.y + body_h * 0.14f,
                        turret.z + face_z * barrel_len };

                DrawCylinderEx(turret, muzzle, R * 0.34f, R * 0.42f, 6, body);
                DrawSphereEx(muzzle, R * 0.38f, 5, 5, core);

                //贴地支撑环：把"这是个架在地面上的炮台"补完整
                draw_ground_ring(vec2{ center.x, center.y }, R * 1.30f, 0.0f,
                        fade_glow(core, 0.60f));

                //瞄准镜是近看才有的细节
                if (!detail)
                        return;

                //随开火节拍脉动的亮核（相位掺入横坐标，避免整屏同步闪）
                float glow = 1.0f + 0.18f * sinf(now * 4.2f + center.x * 0.02f);
                DrawSphereEx(Vector3{ turret.x, turret.y + R * 0.86f, turret.z }, R * 0.26f * glow,
                        5, 5, core);
        }

        /*
        自爆兵：竖直尖弹外壳 + 脉动的炽热内核 + 四根引信刺
        <1>外壳用八面体网格（逐面明暗），与球体小兵形成材质对比
        <2>内核为加性发光球，尺寸随脉动呼吸——"引信在烧"的读图信号
        <3>速度最快、外形最尖，玩家应当优先点掉它
        */
        void draw_bomber_foe(Vector2 center, float radius, float body_h, bool detail, Color body,
                Color core, float now)
        {
                float R = radius;

                //脉动系数（纯呈现，不影响任何玩法数值）
                float pulse = 1.0f + 0.10f * sinf(now * 7.0f + center.x * 0.05f);

                Vector3 at{ center.x, body_h * 0.58f, center.y };

                //外壳：竖直尖弹
                octahedron_draw(bomber_mesh(), at, R * 1.12f * pulse, now * 1.8f, 1.0f, body);

                //炽热内核
                BeginBlendMode(BLEND_ADDITIVE);
                DrawSphereEx(at, R * 0.66f * pulse, 6, 6, fade_glow(core, 0.60f));
                EndBlendMode();

                //引信刺是近看才有的细节
                if (!detail)
                        return;

                for (int i = 0; i < 4; i++)
                {
                        float az = 1.5707963f * static_cast<float>(i) + now * 0.9f;
                        float dx = cosf(az);
                        float dz = sinf(az);

                        Vector3 root{ at.x + dx * R * 0.86f, at.y, at.z + dz * R * 0.86f };
                        Vector3 tip{ at.x + dx * R * 1.62f, at.y + R * 0.42f,
                                at.z + dz * R * 1.62f };

                        DrawCylinderEx(root, tip, R * 0.15f, R * 0.03f, 4, core);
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
        //连击数
        constexpr float hud_combo_size = 28.0f;
        //边距
        constexpr float hud_margin = 18.0f;
}

//构造
Renderer::Renderer(engine::Event_Broker& broker)
        : hero_octa(octahedron_build(setting::hero_octa_height_scale)),
          drop_octa(octahedron_build(setting::drop_octa_height_scale)),
          effects(broker)
{
        //特效模块在此完成事件订阅；渲染器本身不认识逻辑层
        //玩家与掉落物的八面体网格只与纵长比有关，构造时构建一次即可逐帧复用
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

        //掉落物最先落地（经验晶粒贴地，位于所有实体之下）
        if (view.drops != nullptr)
                draw_drops(*view.drops);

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
        draw_enemies(view);

        //玩家最上层
        if (view.hero != nullptr)
                draw_player(*view.hero);

        //粒子与冲击环压在实体之上，避免被实体轮廓遮挡
        effects.draw_world();

        EndMode3D();

        //---------- 界面层：设计坐标系的 HUD 与提示 ----------
        BeginMode2D(view::ui_camera());

        //边缘警示先画：它在最底层，HUD 与提示压在它之上
        draw_edge_alert(view);

        draw_hud(view);
        draw_notices(view);

        //伤害数字：世界坐标投影到屏幕后按设计单位绘制，压过 HUD 但不遮挡红闪
        effects.draw_damage_text();

        //受击红闪与升级光环在最上层（强化"被打中 / 升级"的反馈）
        effects.draw_flash();

        EndMode2D();

        //帧率计数直接画在屏幕像素坐标上（放最后，与相机无关；受设置开关控制）
        if (config::get().render.show_fps)
                DrawFPS(view::width() - 96, 14);
}

//绘制“贴近地图边缘”的屏幕边缘警示（界面相机内）
void Renderer::draw_edge_alert(const frame_view& view) const
{
        //玩家缺失时不提示（主菜单与结算不经过本函数，此处只是兜底）
        if (view.hero == nullptr)
                return;

        //地图半宽半高与玩家位置
        float hw = setting::map_half_width;
        float hh = setting::map_half_height;

        //玩家距各边的余量（正值表示尚在边界之内）
        float margin_x = hw - fabsf(view.hero->pos.x);
        float margin_y = hh - fabsf(view.hero->pos.y);

        //警示强度：0 表示够远，1 表示已贴边（线性归一后夹取）
        auto level_of = [](float margin)
        {
                float t = 1.0f - margin / setting::edge_alert_margin;
                if (t < 0.0f)
                        t = 0.0f;
                else if (t > 1.0f)
                        t = 1.0f;
                return t;
        };

        float lv_left = (view.hero->pos.x < 0.0f) ? level_of(margin_x) : 0.0f;
        float lv_right = (view.hero->pos.x > 0.0f) ? level_of(margin_x) : 0.0f;
        float lv_top = (view.hero->pos.y < 0.0f) ? level_of(margin_y) : 0.0f;
        float lv_bottom = (view.hero->pos.y > 0.0f) ? level_of(margin_y) : 0.0f;

        //屏幕设计尺寸（界面相机下即设计单位）
        float w = view::layout_width();
        float h = view::layout_height();

        //渐变带厚度按强度增长（越贴边越厚），颜色固定为暖橙红
        auto band_thickness = [](float level)
        {
                return setting::edge_alert_thickness * level;
        };

        //向内侧渐隐的实心色
        auto tone_of = [](float level)
        {
                unsigned char a = static_cast<unsigned char>(150.0f * level);
                return Color{ 255, 96, 72, a };
        };

        //左边缘：自左向右渐隐
        float t_left = band_thickness(lv_left);
        if (t_left > 0.5f)
                DrawRectangleGradientH(0, 0, static_cast<int>(t_left), static_cast<int>(h),
                        tone_of(lv_left), Color{ 255, 96, 72, 0 });

        //右边缘：自右向左渐隐
        float t_right = band_thickness(lv_right);
        if (t_right > 0.5f)
                DrawRectangleGradientH(static_cast<int>(w - t_right), 0,
                        static_cast<int>(t_right), static_cast<int>(h),
                        Color{ 255, 96, 72, 0 }, tone_of(lv_right));

        //上边缘：自上向下渐隐
        float t_top = band_thickness(lv_top);
        if (t_top > 0.5f)
                DrawRectangleGradientV(0, 0, static_cast<int>(w), static_cast<int>(t_top),
                        tone_of(lv_top), Color{ 255, 96, 72, 0 });

        //下边缘：自下向上渐隐
        float t_bottom = band_thickness(lv_bottom);
        if (t_bottom > 0.5f)
                DrawRectangleGradientV(0, static_cast<int>(h - t_bottom), static_cast<int>(w),
                        static_cast<int>(t_bottom), Color{ 255, 96, 72, 0 }, tone_of(lv_bottom));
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
        //八面体赤道半径由碰撞半径派生：看起来多大与实际多大始终成同一比例
        float radius = hero.radius * setting::hero_octa_radius_scale;
        //上下尖点高度：赤道半径 × 纵长比
        float tip_h = radius * setting::hero_octa_height_scale;
        float now = static_cast<float>(GetTime());

        //自转与呼吸：静止的八面体只能看到固定的几个面，转起来才有体积感；呼吸幅度很小，只为不呆板
        float spin = now * setting::hero_octa_spin_speed;
        float breathe = 1.0f + sinf(now * 1.5f) * setting::hero_octa_breathe;

        Vector3 body_center{ center.x, body_y, center.y };

        /*
        绘制顺序自下而上：地面光池与光环先落地，再画瞄准线，最后叠八面体本体
        地面元素贴地铺开，与悬空的八面体在深度上不重叠，不会被本体遮挡
        */
        BeginBlendMode(BLEND_ADDITIVE);
        draw_ground_pool(hero.pos, hero.radius * 2.8f, fade_glow(color_hero, 0.20f));
        EndBlendMode();
        draw_ground_ring(hero.pos, hero.radius * 2.2f, 0.0f, fade_glow(color_hero, 0.38f));

        //瞄准指示线：自八面体中心沿朝向水平伸出
        Vector3 aim_to{ center.x + hero.aim.x * 30.0f, body_y,
                center.y + hero.aim.y * 30.0f };
        DrawLine3D(body_center, aim_to, color_aim);

        /*
        此处原先罩着一层加性球壳作外发光，现已移除，原因如下：
        <1>球壳半径取到本体尺寸的 1.50~1.62 倍，球壳因此完整包住了本体
        <2>球壳先绘制并把深度写满，后绘制的本体在深度测试中被整片剔除，
           表现为"能透过玩家看到后面的草地"
        <3>本项目约定不使用 rlgl 底层调用，无法单独关闭球壳的深度写入，
           故柔光改由贴地的地面光池与光环承担——两者不与悬空的本体竞争深度
        */

        //本体：竖直八面体，逐三角面绘制
        //无敌期改用高光色，让"现在打不中"这件事从颜色上就能读出来
        Color shell = (hero.invuln > 0.0f) ? color_hero_core : color_hero;
        octahedron_draw(hero_octa, body_center, radius, spin, breathe, shell);

        /*
        棱线高光：八面体十二条棱逐条描近白色
        <1>棱上的高光是金属块最典型的光学特征，这一层顶替原先立方体回字纹所承担的"发光轮廓"职责
        <2>棱线的自转 / 缩放 / 浮出统一在几何体模块内施加，与本体天然同步
        */
        octahedron_edges_draw(hero_octa, body_center, radius, spin, breathe,
                setting::hero_octa_edge_lift, color_hero_core);

        /*
        顶部光标：八面体上尖点之上悬浮的一颗小亮核，缓慢升降
        八面体不透明，亮核若放在其内部会被完全遮住；改悬浮于尖端之上，
        既不与本体争夺深度，又保证玩家位置在混战里一眼可辨
        */
        float hover = body_y + tip_h * (1.15f + 0.10f * sinf(now * 1.9f));
        DrawSphereEx(Vector3{ center.x, hover, center.y }, radius * 0.17f, 6, 6,
                color_hero_core);

        //地面轮廓环：标出玩家的碰撞半径
        draw_ground_ring(hero.pos, hero.radius, 0.0f, color_text);
}

//绘制敌人
void Renderer::draw_enemies(const frame_view& view) const
{
        //敌人容器缺失则无物可画
        if (view.enemies == nullptr)
                return;

        vector<enemy>& list = *view.enemies;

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
                bool boss = (foe.kind == enemy_kind::boss);
                bool elite = (foe.kind == enemy_kind::elite);
                bool ranged = (foe.kind == enemy_kind::ranged);
                bool bomber = (foe.kind == enemy_kind::bomber);

                Color body = color_normal;
                Color core = color_normal_core;
                Color claw = color_elite_claw;

                if (boss)
                {
                        body = color_boss;
                        core = color_boss_core;
                        claw = color_boss_horn;
                }
                else if (elite)
                {
                        body = color_elite;
                        core = color_elite_core;
                }
                else if (ranged)
                {
                        body = color_ranged;
                        core = color_ranged_core;
                        claw = color_ranged_core;
                }
                else if (bomber)
                {
                        body = color_bomber;
                        core = color_bomber_core;
                        claw = color_bomber_core;
                }

                if (foe.flash > 0.0f)
                {
                        body = color_flash;
                        core = color_flash;
                        claw = color_flash;
                }

                Vector2 center{ foe.pos.x, foe.pos.y };

                //身高（3D 的 y 方向）：首领整体最大，精英次之，自爆兵再次
                float body_h = setting::enemy_render_height;
                if (boss)
                        body_h = setting::boss_render_height;
                else if (elite)
                        body_h = setting::elite_render_height;
                else if (bomber)
                        body_h = setting::bomber_render_height;
                else if (ranged)
                        body_h = setting::ranged_render_height;

                float offset_x = foe.pos.x - focus.x;
                float offset_y = foe.pos.y - focus.y;
                bool detail = (offset_x * offset_x + offset_y * offset_y)
                        <= detail_range * detail_range;

                //发光底衬：首领最亮最大，精英次之
                float pool_scale = boss ? 3.0f : (elite ? 2.6f : (bomber ? 2.2f : 1.9f));
                float pool_glow = boss ? 0.26f : (elite ? 0.22f : (bomber ? 0.20f : 0.14f));
                BeginBlendMode(BLEND_ADDITIVE);
                draw_ground_pool(foe.pos, foe.radius * pool_scale, fade_glow(core, pool_glow));
                EndBlendMode();

                /*
                地面外环：首领与精英各补一圈，使威胁等级一眼可辨
                <1>精英的环色按词缀区分（迅捷青 / 护盾蓝白 / 狂暴橙红），
                   玩家不看形体也能从环色读出这只精英的额外特性
                <2>射手自带贴地支撑环、自爆兵自带炽热内核，故不再另加底环
                */
                if (boss)
                        draw_ground_ring(foe.pos, foe.radius + 12.0f, 0.0f, color_boss_core);
                else if (elite)
                        draw_ground_ring(foe.pos, foe.radius + 5.0f, 0.0f,
                                affix_color_get(foe.affix));

                /*
                朝向：敌人每帧朝玩家重算速度方向，故速度方向即"面朝方向"。
                首领取"站桩弹幕塔"形态，速度为 0，此时 face 兜底为 +X（朝向不影响其表现）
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

                /*
                各类型一套独立语汇：
                小兵球与箍带、精英棱晶与爪、首领嵌套核心与环带、射手炮台、自爆尖弹
                */
                if (boss)
                        draw_boss_foe(center, foe.radius, body_h, detail, now);
                else if (elite)
                        draw_elite_foe(center, foe.radius, body_h, side_x, side_z, detail,
                                body, core, claw, now, foe.pos.x + foe.pos.y);
                else if (ranged)
                {
                        /*
                        射手朝向另行计算：它在"驻停"状态下速度为零，
                        速度方向退化为兜底值，炮管会横指 +X 而不是指向玩家
                        */
                        float aim_x = 1.0f;
                        float aim_z = 0.0f;

                        if (view.hero != nullptr)
                        {
                                vec2 to_hero = view.hero->pos - foe.pos;
                                float len = to_hero.length();
                                if (len > 1e-3f)
                                {
                                        aim_x = to_hero.x / len;
                                        aim_z = to_hero.y / len;
                                }
                        }

                        draw_ranged_foe(center, foe.radius, body_h, aim_x, aim_z, detail,
                                body, core, now);
                }
                else if (bomber)
                        draw_bomber_foe(center, foe.radius, body_h, detail, body, core, now);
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

//绘制掉落物
void Renderer::draw_drops(vector<drop>& list) const
{
        //可视区裁剪（掉落物数量可达数百，先按视野剔除）
        const vec2& focus = view::focus();
        float cull_w = view::visible_half_width() + 40.0f;
        float cull_h = view::visible_half_height() + 40.0f;

        float now = static_cast<float>(GetTime());

        for (drop& d : list)
        {
                //已回收槽位跳过
                if (!d.valid())
                        continue;

                if (fabs(d.pos.x - focus.x) > cull_w || fabs(d.pos.y - focus.y) > cull_h)
                        continue;

                //档位决定颜色：小经验青绿、中经验金、大经验品红
                Color body = color_drop_small;
                if (d.kind == drop_kind::medium)
                        body = color_drop_medium;
                else if (d.kind == drop_kind::large)
                        body = color_drop_large;

                //上下浮动（相位掺入横坐标，使成片掉落物此起彼伏而非整体呼吸）
                float y = setting::drop_render_height
                        + sinf(now * setting::drop_float_speed + d.pos.x * 0.07f)
                        * setting::drop_float_amp;

                //半径按掉落半径派生：看起来多大与实际拾取判定成同一比例
                float radius = d.radius * setting::drop_octa_radius_scale;

                //贴地光池：让"这里有东西可捡"在俯视下也一眼可见
                BeginBlendMode(BLEND_ADDITIVE);
                draw_ground_pool(d.pos, d.radius * 2.0f, fade_glow(body, 0.20f));
                EndBlendMode();

                //本体：竖直菱形八面体，绕竖直轴自转
                octahedron_draw(drop_octa, Vector3{ d.pos.x, y, d.pos.y }, radius, d.spin,
                        1.0f, body);
        }
}

//绘制首领本体
void Renderer::draw_boss_foe(Vector2 center, float radius, float body_h, bool detail,
        float now) const
{
        //体半径与体高的简写
        float R = radius;
        float H = body_h;

        //核心：最宽半径与向上下收尖的距离（竖直长八面体）
        float core_r = R * setting::boss_core_radius_scale;
        float core_tip = core_r * setting::boss_core_elongation;
        //核心中心高度：由收尖距离上推，保证下尖落在贴地之上
        float core_y = core_tip + H * 0.10f;

        /*
        三层嵌套核心：由外到内逐层收缩并转亮
        <1>外层近黑紫（剪影厚重），内层转青紫，形成"外壳包着一团能量"的层次
        <2>每层都是同一枚竖直八面体网格按比例缩小绘制，逐面明暗让核心有体积感
        <3>逐层收缩比例取 boss_core_layer_scale，收敛快于线性，故内层很小而集中
        */
        float layer_r = core_r;
        Color layer_color = color_boss;

        for (int layer = 0; layer < 3; layer++)
        {
                octahedron_draw(boss_core_mesh(), Vector3{ center.x, core_y, center.y },
                        layer_r, 0.0f, 1.0f, layer_color);

                //外层棱线（达到建模精度门限时）：亮青描边把"外壳 / 内核"的层次勾出来
                if (layer == 0 && model_detail_get() >= setting::core_edge_min_detail)
                        octahedron_edges_draw(boss_core_mesh(),
                                Vector3{ center.x, core_y, center.y }, layer_r, 0.0f, 1.0f,
                                setting::core_edge_lift, color_boss_edge);

                layer_r *= setting::boss_core_layer_scale;
                layer_color = color_boss_core;
        }

        //核心中心的加性亮核：让"能量核心"在远距离也读得出来
        BeginBlendMode(BLEND_ADDITIVE);
        DrawSphereEx(Vector3{ center.x, core_y, center.y }, core_r * 0.8f, 6, 6,
                fade_glow(color_boss_core, 0.40f));
        EndBlendMode();

        /*
        外环晶棱：绕竖直轴均匀铺开、自核心下方向斜外上方伸出的长棱
        <1>根节点取核心下部，尖端取体半径之外，读作"张开的骨刺"
        <2>整体随缓慢自转，避免正面看时晶棱凝固成一个静止的星形
        */
        for (int i = 0; i < setting::boss_lattice_count; i++)
        {
                float az = 6.2831853f * static_cast<float>(i)
                        / static_cast<float>(setting::boss_lattice_count) + now * 0.15f;
                float dx = cosf(az);
                float dz = sinf(az);

                Vector3 root{ center.x + dx * core_r * 0.90f, core_y - core_tip * 0.30f,
                        center.y + dz * core_r * 0.90f };
                Vector3 tip{ center.x + dx * R * 1.05f, core_y + core_tip * 0.90f,
                        center.y + dz * R * 1.05f };

                DrawCylinderEx(root, tip, R * 0.090f, R * 0.020f, 4, color_boss_edge);
        }

        //悬浮环带与顶冠双角属"近看才有"的细节，远距离省下这一层图元
        if (!detail)
                return;

        //悬浮环带：水平细圆环，沿核心上下分布并随高度收窄
        for (int i = 0; i < setting::boss_halo_count; i++)
        {
                float t = static_cast<float>(i) / static_cast<float>(setting::boss_halo_count);
                float halo_y = core_y + (t - 0.5f) * core_tip * 1.60f;
                float halo_r = R * setting::boss_halo_radius_scale
                        * (1.0f - 0.18f * fabsf(t - 0.5f) * 2.0f);

                BeginBlendMode(BLEND_ADDITIVE);
                DrawCircle3D(Vector3{ center.x, halo_y, center.y }, halo_r,
                        Vector3{ 1.0f, 0.0f, 0.0f }, 90.0f, fade_glow(color_boss_edge, 0.55f));
                EndBlendMode();
        }

        //顶冠双角：自核心上部斜向上外伸出，角尖转亮品红
        for (int i = 0; i < setting::boss_horn_count; i++)
        {
                float sign = (i == 0) ? -1.0f : 1.0f;

                float dx = sign * 0.55f;
                float dz = -0.25f;
                float dy = 1.00f;
                float dn = sqrtf(dx * dx + dy * dy + dz * dz);
                dx /= dn;
                dy /= dn;
                dz /= dn;

                Vector3 root{ center.x + dx * core_r * 0.50f, core_y + core_tip * 0.90f,
                        center.y + dz * core_r * 0.50f };
                Vector3 tip{ root.x + dx * H * 0.55f, root.y + dy * H * 0.55f,
                        root.z + dz * H * 0.55f };

                DrawCylinderEx(root, tip, R * 0.16f, R * 0.02f, 4, color_boss_horn);
        }
}

//绘制 HUD
void Renderer::draw_hud(const frame_view& view) const
{
        //布局高（设计单位，恒等于设计高；HUD 纵向定位据此而来）
        float layout_h = view::layout_height();

        //---------- 左上信息面板：底板 + 左侧强调条 + 四行文本 ----------
        constexpr float panel_w = 236.0f;
        constexpr float panel_h = 132.0f;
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

        //等级（面板内第四行）
        ui_font::draw(TextFormat(text::hud_level, view.level), hud_margin + 4.0f, 108.0f,
                hud_small_size, color_text_dim);

        /*
        连击：紧贴信息面板下方，连击达到 2 层才出现
        <1>字号随层数递增（夹在上限），"越连越热"的反馈不需要额外的动画系统
        <2>首杀不显示：连击 1 与"没有连击"在观感上应当没有区别
        */
        if (view.combo >= 2)
        {
                float combo_size = hud_combo_size
                        + static_cast<float>(view.combo) * 0.35f;
                if (combo_size > hud_combo_size * 1.8f)
                        combo_size = hud_combo_size * 1.8f;

                ui_font::draw(TextFormat(text::hud_combo, view.combo), hud_margin + 4.0f, 148.0f,
                        combo_size, color_combo);
        }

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

        //---------- 左下经验条：细条 + 右对齐数值（位于生命条之上）----------
        {
                constexpr float xp_width = 260.0f;
                constexpr float xp_height = 8.0f;
                float xp_x = hud_margin;
                float xp_y = layout_h - 84.0f;

                //升级进度（分母恒为正）
                float xp_ratio = (view.xp_need > 0)
                        ? static_cast<float>(view.xp) / static_cast<float>(view.xp_need)
                        : 0.0f;
                if (xp_ratio < 0.0f)
                        xp_ratio = 0.0f;
                else if (xp_ratio > 1.0f)
                        xp_ratio = 1.0f;

                DrawRectangleRounded(Rectangle{ xp_x, xp_y, xp_width, xp_height }, 0.5f, 6,
                        color_hp_back);

                if (xp_ratio > 0.0f)
                        DrawRectangleRounded(Rectangle{ xp_x, xp_y, xp_width * xp_ratio, xp_height },
                                0.5f, 6, color_xp);

                DrawRectangleRoundedLinesEx(Rectangle{ xp_x, xp_y, xp_width, xp_height }, 0.5f, 6,
                        1.0f, color_text_dim);

                ui_font::draw_right(TextFormat(text::hud_xp, view.xp, view.xp_need),
                        xp_x + xp_width, xp_y - 24.0f, hud_hp_size, color_text_dim);
        }

        //---------- 顶部首领血条（仅首领在场时出现）----------
        if (view.boss != nullptr && view.boss->hp > 0)
        {
                const enemy& boss = *view.boss;

                constexpr float boss_bar_w = 560.0f;
                constexpr float boss_bar_h = 20.0f;
                float bar_x = (view::layout_width() - boss_bar_w) * 0.5f;
                float bar_y = 44.0f;

                //剩余比例（分母恒为正）
                float ratio = (boss.max_hp > 0)
                        ? static_cast<float>(boss.hp) / static_cast<float>(boss.max_hp)
                        : 0.0f;
                if (ratio < 0.0f)
                        ratio = 0.0f;
                else if (ratio > 1.0f)
                        ratio = 1.0f;

                DrawRectangleRounded(Rectangle{ bar_x, bar_y, boss_bar_w, boss_bar_h }, 0.4f, 6,
                        color_boss_hp_back);

                float fill_w = boss_bar_w * ratio;
                if (fill_w > 0.0f)
                        DrawRectangleRounded(Rectangle{ bar_x, bar_y, fill_w, boss_bar_h }, 0.4f, 6,
                                color_boss_hp);

                //阶段分界刻度：按阶段数等分，便于对照"还剩几个阶段"
                for (int i = 1; i < setting::boss_phase_count; i++)
                {
                        float tick_x = bar_x + boss_bar_w * (static_cast<float>(i)
                                / static_cast<float>(setting::boss_phase_count));
                        DrawLineV(Vector2{ tick_x, bar_y + 2.0f },
                                Vector2{ tick_x, bar_y + boss_bar_h - 2.0f },
                                Color{ 0, 0, 0, 140 });
                }

                DrawRectangleRoundedLinesEx(Rectangle{ bar_x, bar_y, boss_bar_w, boss_bar_h }, 0.4f,
                        6, 2.0f, color_boss_edge);

                //阶段文字（血条之上居中）
                float center_x = view::layout_width() * 0.5f;
                ui_font::draw_center(TextFormat(text::hud_boss_phase, boss.phase + 1), center_x,
                        bar_y - 24.0f, hud_hp_size, color_boss_edge);

                //名称（血条之下居中）
                ui_font::draw_center(text::hud_boss, center_x, bar_y + boss_bar_h + 6.0f,
                        hud_small_size, color_text);
        }

        //---------- 右下角小地图（受设置项 render.minimap 控制）----------
        if (config::get().render.minimap)
                draw_minimap(view);
}

//绘制右下角小地图
void Renderer::draw_minimap(const frame_view& view) const
{
        //标记所需的数据缺一即不画（无头与主菜单都不会走到这里，属兜底）
        if (view.hero == nullptr || view.enemies == nullptr)
                return;

        float w = setting::minimap_width;
        float h = setting::minimap_height;
        float x = view::layout_width() - w - setting::minimap_margin;
        float y = view::layout_height() - h - setting::minimap_margin;

        //底板与边框
        DrawRectangleRounded(Rectangle{ x, y, w, h }, 0.10f, 4, color_minimap_back);
        DrawRectangleRoundedLinesEx(Rectangle{ x, y, w, h }, 0.10f, 4, 1.5f, color_minimap_edge);

        //世界坐标 → 小地图坐标（地图以原点为中心、四边对称，故整体线性映射即可）
        float sx = w / (setting::map_half_width * 2.0f);
        float sy = h / (setting::map_half_height * 2.0f);

        auto to_map = [&](const vec2& p) -> Vector2
        {
                return Vector2{ x + (p.x + setting::map_half_width) * sx,
                        y + (p.y + setting::map_half_height) * sy };
        };

        /*
        敌人标记：按类型取色与大小（首领最醒目）
        <1>不按可视区裁剪：小地图的价值恰恰在于显示"画面之外还有什么"
        <2>每帧至多与敌人数量同阶的矩形绘制，属可接受开销
        */
        for (enemy& foe : *view.enemies)
        {
                if (!foe.valid())
                        continue;

                Vector2 p = to_map(foe.pos);

                float size = setting::minimap_blip_size;
                Color tone = color_minimap_foe;

                if (foe.kind == enemy_kind::boss)
                {
                        size *= 2.6f;
                        tone = color_boss_core;
                }
                else if (foe.kind == enemy_kind::elite)
                {
                        size *= 1.8f;
                        tone = color_elite_core;
                }
                else if (foe.kind == enemy_kind::ranged)
                        tone = color_ranged_core;
                else if (foe.kind == enemy_kind::bomber)
                        tone = color_bomber_core;

                DrawRectangle(static_cast<int>(p.x - size), static_cast<int>(p.y - size),
                        static_cast<int>(size * 2.0f), static_cast<int>(size * 2.0f), tone);
        }

        //玩家标记：亮白方点，画在全部敌人标记之上（混战时也必须一眼找到自己）
        Vector2 self = to_map(view.hero->pos);
        DrawRectangle(static_cast<int>(self.x - 3.0f), static_cast<int>(self.y - 3.0f), 6, 6,
                color_text);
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