#ifndef 星屑弹幕_几何体_H
#define 星屑弹幕_几何体_H

#include "../foundation/前置头文件包含.h"
#include "../foundation/公共类型.h"

/*
几何体
程序化生成几何网格数据，供表现层的实体绘制复用

设计要点：
<1>本模块只做"顶点生成"与"局部点变换"，不读取任何游戏状态，也不依赖实体层与世界层
<2>竖直八面体网格是纯数学产物（赤道四个顶点 + 上下各一个尖点），
   生成一次可反复使用；自转、缩放、平移都在变换矩阵中施加，不改动网格数据本身
<3>放入本模块而非渲染器内部匿名命名空间的原因：几何生成是可独立验证的纯逻辑，
   需要被无头自检调用；渲染器不承载几何生成职责
*/

namespace Stardust_Barrage
{
        //竖直八面体网格（单位大小：赤道半径 1，上下尖点 y = ±elongation）
        struct octahedron
        {
                //三角形顶点表（每 3 个顶点构成一个三角形，共 8 面 → 24 个顶点）
                vector<Vector3> vertices;
                //逐顶点的明暗系数（与 vertices 一一对应，用于手工明暗时的体积感）
                vector<float> shades;
                //6 个唯一顶点（赤道 4 点 + 上下尖点各 1）
                vector<Vector3> corners;
        };

        //竖直八面体网格_构建
        //elongation：上下尖点高度 ÷ 赤道半径，须不小于 1；
        //            大于 1 即为竖直拉长，等于 1 为正八面体；
        //            取值非法时返回空网格（corners 为空），由调用方判空
        octahedron octahedron_build(float elongation);

        //竖直八面体局部点_变换
        //把单位网格上的点搬到世界位置：绕竖直轴自转 → 按 radius × scale 缩放 → 平移
        Vector3 octahedron_point_transform(Vector3 unit_point, Vector3 center, float radius,
                float spin, float scale);

        //球面大圆点_取
        //以 axis_a 与 axis_b 为正交基，取半径为 radius、球心为 center 的球面上角度 angle 处的点
        //axis_a 与 axis_b 须为单位正交向量（本模块不做正交化，由调用方保证）
        Vector3 sphere_circle_point_get(Vector3 center, float radius, Vector3 axis_a,
                Vector3 axis_b, float angle);
}

#endif
