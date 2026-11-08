#include "几何体.h"

/*
几何体实现
纯数学模块：只生成顶点、只做局部点变换，不触碰任何渲染资源

文件组织（被依赖者在前）：
一、面法线与逐面明暗（匿名命名空间，仅供八面体构建使用）
二、竖直八面体网格构建（赤道四点 + 上下尖点，8 面 24 顶点）
三、局部点变换与球面大圆取点

明暗约定：逐面明暗系数按"面法线与固定暖光方向"的点积给出，
范围 [0.55, 1.0]，供调用方做手工明暗时直接乘到面色上
*/

using namespace Stardust_Barrage;

//========================================================================
// 一、面法线与逐面明暗
//========================================================================
namespace
{
        //三角形面法线（两边叉积；退化面返回零向量，由调用方判长度）
        Vector3 face_normal(const Vector3& a, const Vector3& b, const Vector3& c)
        {
                //两条边向量
                const Vector3 edge_ab{ b.x - a.x, b.y - a.y, b.z - a.z };
                const Vector3 edge_ac{ c.x - a.x, c.y - a.y, c.z - a.z };

                //叉积即面法线（未归一化）
                return Vector3{
                        edge_ab.y * edge_ac.z - edge_ab.z * edge_ac.y,
                        edge_ab.z * edge_ac.x - edge_ab.x * edge_ac.z,
                        edge_ab.x * edge_ac.y - edge_ab.y * edge_ac.x };
        }

        //逐面明暗系数：面法线与固定光照方向的点积映射到 [0.55, 1.0]
        float shade_of(const Vector3& a, const Vector3& b, const Vector3& c)
        {
                //面法线
                const Vector3 normal = face_normal(a, b, c);

                //法线长度（退化面返回中性明暗）
                const float length = std::sqrt(normal.x * normal.x + normal.y * normal.y
                        + normal.z * normal.z);
                if (length < 1e-6f)
                        return 1.0f;

                //固定光照方向（左上偏前，与渲染核心的暖阳主光同侧）
                const Vector3 light{ -0.35f, 0.75f, 0.56f };
                const float light_length = std::sqrt(light.x * light.x + light.y * light.y
                        + light.z * light.z);
                const float dot = (normal.x * light.x + normal.y * light.y + normal.z * light.z)
                        / (length * light_length);

                //点积 [-1,1] 映射到 [0.55, 1.0]
                const float factor = (dot + 1.0f) * 0.5f;
                return 0.55f + 0.45f * factor;
        }
}

namespace Stardust_Barrage
{
//========================================================================
// 二、竖直八面体网格构建
//========================================================================

//竖直八面体网格_构建
octahedron octahedron_build(float elongation)
{
        octahedron mesh;

        //纵长比非法（小于 1 或非有限）返回空网格，由调用方判空
        if (elongation < 1.0f || !std::isfinite(elongation))
                return mesh;

        //赤道四点（按 Y 轴俯视逆时针排列）+ 上下尖点
        mesh.corners = {
                { 1.0f, 0.0f, 0.0f },
                { 0.0f, 0.0f, 1.0f },
                { -1.0f, 0.0f, 0.0f },
                { 0.0f, 0.0f, -1.0f },
                { 0.0f, elongation, 0.0f },
                { 0.0f, -elongation, 0.0f },
        };

        //顶点表按 8 个三角面展开（每面 3 个顶点，共 24 个）
        mesh.vertices.reserve(24);
        mesh.shades.reserve(24);

        //追加一个三角面（三顶点共用同一逐面明暗系数）
        auto push_face = [&mesh](const Vector3& a, const Vector3& b, const Vector3& c)
        {
                mesh.vertices.push_back(a);
                mesh.vertices.push_back(b);
                mesh.vertices.push_back(c);
                const float shade = shade_of(a, b, c);
                mesh.shades.push_back(shade);
                mesh.shades.push_back(shade);
                mesh.shades.push_back(shade);
        };

        //上四面：尖点 → 下一赤道点 → 本赤道点（外向绕序）
        for (int equator = 0; equator < 4; equator++)
        {
                //下一赤道点下标
                const int next = (equator + 1) % 4;
                push_face(mesh.corners[4], mesh.corners[next], mesh.corners[equator]);
        }

        //下四面：底点 → 本赤道点 → 下一赤道点
        for (int equator = 0; equator < 4; equator++)
        {
                //下一赤道点下标
                const int next = (equator + 1) % 4;
                push_face(mesh.corners[5], mesh.corners[equator], mesh.corners[next]);
        }

        return mesh;
}

//========================================================================
// 三、局部点变换与球面大圆取点
//========================================================================

//竖直八面体局部点_变换
Vector3 octahedron_point_transform(Vector3 unit_point, Vector3 center, float radius,
        float spin, float scale)
{
        //绕竖直轴（Y）自转
        const float cosine = std::cos(spin);
        const float sine = std::sin(spin);
        const float rotated_x = unit_point.x * cosine + unit_point.z * sine;
        const float rotated_z = -unit_point.x * sine + unit_point.z * cosine;

        //按 半径 x 整体缩放 缩放后平移到中心
        return Vector3{
                center.x + rotated_x * radius * scale,
                center.y + unit_point.y * radius * scale,
                center.z + rotated_z * radius * scale };
}

//球面大圆点_取
Vector3 sphere_circle_point_get(Vector3 center, float radius, Vector3 axis_a,
        Vector3 axis_b, float angle)
{
        //两正交基的余弦 / 正弦组合
        const float cosine = std::cos(angle);
        const float sine = std::sin(angle);

        return Vector3{
                center.x + radius * (axis_a.x * cosine + axis_b.x * sine),
                center.y + radius * (axis_a.y * cosine + axis_b.y * sine),
                center.z + radius * (axis_a.z * cosine + axis_b.z * sine) };
}
}
