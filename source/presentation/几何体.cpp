#include "几何体.h"

/*
几何体实现

<1>圆角立方体：取单位立方体表面上的点 p（其分量绝对值必有一个为 1），
   做 L^power 范数归一化 q = p / ‖p‖_power，即得"面心留在原处、棱角被圆掉"的形体。
   power 趋于无穷时退化为纯立方体，power = 2 时退化为球；
   面心点（如 (1,0,0)）的范数为 1 故不发生位移，角点（如 (1,1,1)）收缩最多，
   于是细分格数越高，圆角过渡越平滑——这正是"面数提高"在视觉上的回报
<2>三角面绕序：raylib 默认开启背面剔除并以逆时针为正面，
   故六个面的 (法向 n, 面内轴 u, 面内轴 v) 一律按 u × v = n 选取；
   此时参数平面上的逆时针回路 (u0,v0)→(u1,v0)→(u1,v1)→(u0,v1)
   恰好对应从面外侧看去的逆时针绕序，三角形不会被误剔除；
   自转与缩放都是正行列式的刚体变换，不改变绕序
<3>明暗：三维基元不带光照，纯色三角面会糊成一团没有体积感，
   故按各面法向与一个固定的伪光向求点积，换算成逐顶点的明暗系数，
   绘制时用它缩放基色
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
                //立方体的一个面：法向与两个面内轴（满足 u × v = n）
                struct cube_face
                {
                        //面法向
                        Vector3 normal;
                        //面内第一轴
                        Vector3 axis_u;
                        //面内第二轴
                        Vector3 axis_v;
                };

                //六个面。面内轴的选取只影响参数化方向，不影响形体
                constexpr cube_face cube_faces[6] = {
                        { { 1.0f, 0.0f, 0.0f }, { 0.0f, 0.0f, -1.0f }, { 0.0f, 1.0f, 0.0f } },
                        { { -1.0f, 0.0f, 0.0f }, { 0.0f, 0.0f, 1.0f }, { 0.0f, 1.0f, 0.0f } },
                        { { 0.0f, 1.0f, 0.0f }, { 0.0f, 0.0f, 1.0f }, { 1.0f, 0.0f, 0.0f } },
                        { { 0.0f, -1.0f, 0.0f }, { 1.0f, 0.0f, 0.0f }, { 0.0f, 0.0f, 1.0f } },
                        { { 0.0f, 0.0f, 1.0f }, { 1.0f, 0.0f, 0.0f }, { 0.0f, 1.0f, 0.0f } },
                        { { 0.0f, 0.0f, -1.0f }, { -1.0f, 0.0f, 0.0f }, { 0.0f, 1.0f, 0.0f } }
                };

                //伪光照方向（单位向量，指向左上前方）
                constexpr Vector3 face_light{ 0.36f, 0.86f, 0.36f };

                //明暗系数下限：暗面不会全黑，避免立方体丢失轮廓
                //取值偏低是刻意的：玩家改用银白金属材质后，面与面之间需要有足够亮度差才不像一整块平色
                constexpr float shade_floor = 0.45f;
                //明暗系数随受光量增长的幅度（受光面最亮为 floor + range）
                constexpr float shade_range = 0.55f;

                //面内参数点_取：p = n + u * su + v * sv
                inline Vector3 face_point_get(const cube_face& face, float su, float sv)
                {
                        return Vector3{ face.normal.x + face.axis_u.x * su + face.axis_v.x * sv,
                                face.normal.y + face.axis_u.y * su + face.axis_v.y * sv,
                                face.normal.z + face.axis_u.z * su + face.axis_v.z * sv };
                }

                //圆角化_取：L^power 范数归一化
                inline Vector3 round_point_get(Vector3 p, float power)
                {
                        float norm = powf(powf(fabsf(p.x), power) + powf(fabsf(p.y), power)
                                + powf(fabsf(p.z), power), 1.0f / power);

                        //范数过小时无法归一化（理论上不会出现，仅作兜底）
                        if (norm < 1e-6f)
                                return Vector3{ 0.0f, 0.0f, 0.0f };

                        return Vector3{ p.x / norm, p.y / norm, p.z / norm };
                }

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
        }

        //圆角立方体网格_构建
        rounded_cube rounded_cube_build(int subdiv, float power)
        {
                rounded_cube mesh;

                //细分格数不足或圆角指数非法时不生成，交由调用方判空
                if (subdiv < 1 || power < 1.0f)
                        return mesh;

                mesh.subdiv = subdiv;

                //每面 subdiv² 个格、每格两个三角形、每三角形三个顶点
                size_t tri_per_face = static_cast<size_t>(subdiv) * subdiv * 2;
                mesh.vertices.reserve(tri_per_face * 3 * 6);
                mesh.shades.reserve(tri_per_face * 3 * 6);

                for (int face_index = 0; face_index < 6; face_index++)
                {
                        const cube_face& face = cube_faces[face_index];

                        //该面的明暗系数：法向与伪光向的点积越大越亮
                        float lit = face.normal.x * face_light.x + face.normal.y * face_light.y
                                + face.normal.z * face_light.z;
                        float shade = shade_floor + (lit > 0.0f ? shade_range * lit : 0.0f);

                        for (int i = 0; i < subdiv; i++)
                        {
                                for (int j = 0; j < subdiv; j++)
                                {
                                        //格子在 [-1, 1] 参数空间中的四个角
                                        float su0 = -1.0f + 2.0f * i / subdiv;
                                        float su1 = -1.0f + 2.0f * (i + 1) / subdiv;
                                        float sv0 = -1.0f + 2.0f * j / subdiv;
                                        float sv1 = -1.0f + 2.0f * (j + 1) / subdiv;

                                        Vector3 p00 = round_point_get(
                                                face_point_get(face, su0, sv0), power);
                                        Vector3 p10 = round_point_get(
                                                face_point_get(face, su1, sv0), power);
                                        Vector3 p01 = round_point_get(
                                                face_point_get(face, su0, sv1), power);
                                        Vector3 p11 = round_point_get(
                                                face_point_get(face, su1, sv1), power);

                                        //逆时针绕序的两个三角形
                                        mesh.vertices.push_back(p00);
                                        mesh.vertices.push_back(p10);
                                        mesh.vertices.push_back(p11);
                                        mesh.shades.push_back(shade);
                                        mesh.shades.push_back(shade);
                                        mesh.shades.push_back(shade);

                                        mesh.vertices.push_back(p00);
                                        mesh.vertices.push_back(p11);
                                        mesh.vertices.push_back(p01);
                                        mesh.shades.push_back(shade);
                                        mesh.shades.push_back(shade);
                                        mesh.shades.push_back(shade);
                                }
                        }
                }

                return mesh;
        }

        //圆角立方体_绘制
        void rounded_cube_draw(const rounded_cube& mesh, Vector3 center, float half_size,
                float spin, float scale, Color color)
        {
                //空网格或非法缩放不绘制
                if (mesh.vertices.size() < 3 || scale <= 0.0f)
                        return;

                float cos_spin = cosf(spin);
                float sin_spin = sinf(spin);
                float k = half_size * scale;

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

        //圆角立方体面内点_取
        Vector3 rounded_cube_face_point_get(int face_index, float su, float sv, float power)
        {
                //越界的面编号夹回合法范围：调用方笔误不应扩散成越界读
                if (face_index < 0)
                        face_index = 0;
                else if (face_index > 5)
                        face_index = 5;

                return round_point_get(face_point_get(cube_faces[face_index], su, sv), power);
        }

        //圆角立方体局部点_变换
        Vector3 rounded_cube_point_transform(Vector3 unit_point, Vector3 center, float half_size,
                float spin, float scale)
        {
                return vertex_spin_get(unit_point, center, half_size * scale, cosf(spin),
                        sinf(spin));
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
