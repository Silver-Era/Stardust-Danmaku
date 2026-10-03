#include "几何体.h"

/*
几何体实现

<1>竖直八面体：赤道四个顶点落在单位圆上（同一高度），上下各一个尖点落在竖直轴上，
   尖点高度取 elongation（>1 即为竖直拉长）。共 8 个三角面（上四 + 下四）、6 个唯一顶点、12 条棱
<2>三角面绕序：raylib 默认开启背面剔除并以逆时针为正面，
   故每个三角面按"从体外看去逆时针"给出顶点；自转与缩放都是正行列式的刚体变换，不改变绕序
<3>明暗：三维基元不带光照，纯色三角面会糊成一团没有体积感，
   故按各面法向与一个固定的伪光向求点积，换算成逐顶点的明暗系数，
   绘制时用它缩放基色。法向在"含纵长比"的网格上现算，纵长形体的明暗同样正确
<4>绘制：项目约定世界图层只用 raylib 公开 3D 基元，故逐三角形调用 DrawTriangle3D；
   自转、缩放、平移在绘制期施加，不改动网格数据本身
<5>本文件的定义整体包在 namespace Stardust_Barrage 内，而不是靠
   "using namespace Stardust_Barrage + 直接写函数名"：using 指令只影响名字查找，
   不影响定义归属，后者会把自由函数定义到全局命名空间去，
   与头文件里的声明分家，编译通过而链接报"无法解析的外部符号"
*/

namespace Stardust_Barrage
{
        namespace
        {
                //伪光照方向（单位向量，指向左上前方）
                constexpr Vector3 face_light{ 0.36f, 0.86f, 0.36f };

                //明暗系数下限：暗面不会全黑，避免丢失轮廓
                //取值偏低是刻意的：玩家改用银白金属材质后，面与面之间需要有足够亮度差才不像一整块平色
                constexpr float shade_floor = 0.45f;
                //明暗系数随受光量增长的幅度（受光面最亮为 floor + range）
                constexpr float shade_range = 0.55f;

                //八面体八个三角面的顶点序号（指向 corners 数组）
                //上半四个与下半四个按"体外逆时针"给出
                constexpr int octa_faces[8][3] = {
                        { 0, 4, 1 }, { 1, 4, 2 }, { 2, 4, 3 }, { 3, 4, 0 },
                        { 1, 5, 0 }, { 2, 5, 1 }, { 3, 5, 2 }, { 0, 5, 3 }
                };

                /*
                八面体的十二条棱（索引指向 corners 的 6 个角点）
                赤道四条（0-1-2-3 首尾相接）+ 上尖点(4)到下四点的四条 + 下尖点(5)到下四点的四条
                */
                constexpr int octa_edges[12][2] = {
                        { 0, 1 }, { 1, 2 }, { 2, 3 }, { 3, 0 },
                        { 0, 4 }, { 1, 4 }, { 2, 4 }, { 3, 4 },
                        { 0, 5 }, { 1, 5 }, { 2, 5 }, { 3, 5 }
                };

                //顶点变换_取：绕竖直轴自转 → 按 k 缩放 → 平移到目标中心
                inline Vector3 vertex_spin_get(Vector3 v, Vector3 center, float k,
                        float cos_spin, float sin_spin)
                {
                        return Vector3{ center.x + (v.x * cos_spin - v.z * sin_spin) * k,
                                center.y + v.y * k,
                                center.z + (v.x * sin_spin + v.z * cos_spin) * k };
                }

                //明暗着色_取：按系数缩放基色的亮度，alpha 保持不变
                inline Color shade_color_get(Color base, float shade)
                {
                        //系数夹取到 [0, 1]：超过 1 用增益会溢出成纯白，反而丢失面与面的差异
                        if (shade < 0.0f)
                                shade = 0.0f;
                        else if (shade > 1.0f)
                                shade = 1.0f;

                        return Color{ static_cast<unsigned char>(base.r * shade),
                                static_cast<unsigned char>(base.g * shade),
                                static_cast<unsigned char>(base.b * shade), base.a };
                }

                //面法向_取：由三角面三顶点求单位法向（绕序为体外逆时针，法向即朝外）
                inline Vector3 face_normal_get(Vector3 a, Vector3 b, Vector3 c)
                {
                        float ux = b.x - a.x;
                        float uy = b.y - a.y;
                        float uz = b.z - a.z;
                        float wx = c.x - a.x;
                        float wy = c.y - a.y;
                        float wz = c.z - a.z;

                        float nx = uy * wz - uz * wy;
                        float ny = uz * wx - ux * wz;
                        float nz = ux * wy - uy * wx;
                        float norm = sqrtf(nx * nx + ny * ny + nz * nz);

                        //退化面（法向为零）无法定明暗，退化为上限值而非崩溃
                        if (norm < 1e-6f)
                                return Vector3{ 0.0f, 1.0f, 0.0f };

                        return Vector3{ nx / norm, ny / norm, nz / norm };
                }
        }

        //竖直八面体网格_构建
        octahedron octahedron_build(float elongation)
        {
                octahedron mesh;

                //纵长比非法时不生成，交由调用方判空
                if (elongation < 1.0f)
                        return mesh;

                //六个唯一顶点：赤道四点（逆时针）+ 上尖点 + 下尖点
                mesh.corners = {
                        Vector3{ 1.0f, 0.0f, 0.0f },
                        Vector3{ 0.0f, 0.0f, 1.0f },
                        Vector3{ -1.0f, 0.0f, 0.0f },
                        Vector3{ 0.0f, 0.0f, -1.0f },
                        Vector3{ 0.0f, elongation, 0.0f },
                        Vector3{ 0.0f, -elongation, 0.0f }
                };

                //八个三角面展开为顶点表；同一面三顶点共用一个明暗系数
                mesh.vertices.reserve(24);
                mesh.shades.reserve(24);

                for (int face = 0; face < 8; face++)
                {
                        Vector3 a = mesh.corners[octa_faces[face][0]];
                        Vector3 b = mesh.corners[octa_faces[face][1]];
                        Vector3 c = mesh.corners[octa_faces[face][2]];

                        //该面的明暗系数：法向与伪光向的点积越大越亮
                        Vector3 normal = face_normal_get(a, b, c);
                        float lit = normal.x * face_light.x + normal.y * face_light.y
                                + normal.z * face_light.z;
                        float shade = shade_floor + (lit > 0.0f ? shade_range * lit : 0.0f);

                        mesh.vertices.push_back(a);
                        mesh.vertices.push_back(b);
                        mesh.vertices.push_back(c);
                        mesh.shades.push_back(shade);
                        mesh.shades.push_back(shade);
                        mesh.shades.push_back(shade);
                }

                return mesh;
        }

        //竖直八面体_绘制
        void octahedron_draw(const octahedron& mesh, Vector3 center, float radius,
                float spin, float scale, Color color)
        {
                //空网格或非法缩放不绘制
                if (mesh.vertices.size() < 3 || scale <= 0.0f)
                        return;

                float cos_spin = cosf(spin);
                float sin_spin = sinf(spin);
                float k = radius * scale;

                //逐三角形绘制：自转与缩放在此施加，网格数据本身保持不变
                for (size_t i = 0; i + 2 < mesh.vertices.size(); i += 3)
                {
                        Vector3 a = vertex_spin_get(mesh.vertices[i], center, k,
                                cos_spin, sin_spin);
                        Vector3 b = vertex_spin_get(mesh.vertices[i + 1], center, k,
                                cos_spin, sin_spin);
                        Vector3 c = vertex_spin_get(mesh.vertices[i + 2], center, k,
                                cos_spin, sin_spin);

                        //明暗系数逐顶点同值（同一面），取首个即可
                        DrawTriangle3D(a, b, c, shade_color_get(color, mesh.shades[i]));
                }
        }

        //竖直八面体局部点_变换
        Vector3 octahedron_point_transform(Vector3 unit_point, Vector3 center, float radius,
                float spin, float scale)
        {
                return vertex_spin_get(unit_point, center, radius * scale, cosf(spin),
                        sinf(spin));
        }

        //八面体棱线_绘制
        void octahedron_edges_draw(const octahedron& mesh, Vector3 center, float radius,
                float spin, float scale, float lift, Color color)
        {
                //空网格或非法缩放不绘制（corners 不足 6 个说明网格未被正确构建）
                if (mesh.corners.size() < 6 || scale <= 0.0f)
                        return;

                //棱线端点按 radius × scale × lift 缩放：lift > 1 即浮出表面
                float k = radius * scale * lift;
                float cos_spin = cosf(spin);
                float sin_spin = sinf(spin);

                for (int e = 0; e < 12; e++)
                {
                        const Vector3& u0 = mesh.corners[octa_edges[e][0]];
                        const Vector3& u1 = mesh.corners[octa_edges[e][1]];

                        DrawLine3D(vertex_spin_get(u0, center, k, cos_spin, sin_spin),
                                vertex_spin_get(u1, center, k, cos_spin, sin_spin), color);
                }
        }

        //球面大圆点_取
        Vector3 sphere_circle_point_get(Vector3 center, float radius, Vector3 axis_a,
                Vector3 axis_b, float angle)
        {
                float cos_angle = cosf(angle);
                float sin_angle = sinf(angle);

                return Vector3{ center.x + radius * (axis_a.x * cos_angle + axis_b.x * sin_angle),
                        center.y + radius * (axis_a.y * cos_angle + axis_b.y * sin_angle),
                        center.z + radius * (axis_a.z * cos_angle + axis_b.z * sin_angle) };
        }
}
