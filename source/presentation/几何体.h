#ifndef 星屑弹幕_几何体_H
#define 星屑弹幕_几何体_H

#include "../foundation/前置头文件包含.h"

/*
几何体
程序化生成几何网格并按网格绘制，供表现层的实体绘制复用

设计要点：
<1>本模块只做"顶点生成"与"按顶点绘制"，不读取任何游戏状态，也不依赖实体层与世界层；
   调用方把世界位置与尺寸传进来，本模块返回/绘出几何
<2>圆角立方体网格是纯数学产物（L^power 范数归一化的单位立方体表面），
   生成一次可反复使用；自转、缩放、平移都在绘制期施加，不改动网格数据本身
<3>网格以三角形列表存放（每 3 个顶点构成一个三角形），
   绘制时逐三角形调用 DrawTriangle3D——项目约定世界图层只用 raylib 公开 3D 基元，
   不引入 rlgl 底层顶点提交，以免依赖 raylib 内部头文件与版本细节
<4>放入本模块而非渲染器内部匿名命名空间的原因：几何生成是可独立验证的纯逻辑，
   需要被无头自检调用；渲染器不承载几何生成职责（见执行计划 §三.5）
*/

namespace Stardust_Barrage
{
        //圆角立方体网格（单位大小，半边长 1）
        struct rounded_cube
        {
                //三角形顶点表（每 3 个顶点构成一个三角形）
                vector<Vector3> vertices;
                //逐顶点的明暗系数（与 vertices 一一对应，用于在无光照的三维基元下做出体积感）
                vector<float> shades;
                //每面细分格数（0 表示空网格）
                int subdiv = 0;
        };

        //圆角立方体网格_构建
        //subdiv：每面细分格数，三角形总数为 6 × subdiv² × 2
        //power ：圆角指数，越大越接近纯立方体、越小越接近球；
        //        细分格数不足或圆角指数非法时返回空网格（subdiv 为 0），由调用方判空
        rounded_cube rounded_cube_build(int subdiv, float power);

        //圆角立方体_绘制
        //mesh     ：已构建的网格
        //center   ：中心位置（世界坐标，3D 的 y 为高度）
        //half_size：绘制半边长（相对网格的单位大小）
        //spin     ：绕竖直轴的自转角（弧度）
        //scale    ：整体缩放系数（用于呼吸脉动）
        //color    ：基色，各面按网格自带的明暗系数着色
        void rounded_cube_draw(const rounded_cube& mesh, Vector3 center, float half_size,
                float spin, float scale, Color color);

        //球面大圆点_取
        //以 axis_a 与 axis_b 为正交基，取半径为 radius、球心为 center 的球面上角度 angle 处的点
        //axis_a 与 axis_b 须为单位正交向量（本模块不做正交化，由调用方保证）
        Vector3 sphere_circle_point_get(Vector3 center, float radius, Vector3 axis_a,
                Vector3 axis_b, float angle);

        //圆角立方体面内点_取
        //face_index：0..5，与网格构建时的六个面一一对应（越界会被夹回 0..5）
        //su / sv  ：面内参数，取值 [-1, 1]（1 为面的边缘，0 为面心）
        //power    ：圆角指数，须与构建该网格时用的值一致，否则取到的点不在同一张表面上
        //返回：该面上的圆角表面点（单位大小，半边长 1）
        //用途：调用方据此在立方体表面绘制纹样、标记等装饰
        Vector3 rounded_cube_face_point_get(int face_index, float su, float sv, float power);

        //圆角立方体局部点_变换
        //把单位网格上的点搬到世界位置：绕竖直轴自转 → 按 half_size × scale 缩放 → 平移
        //须与 rounded_cube_draw 用同一组 center / half_size / spin / scale，
        //否则装饰与本体不在同一处、也不会同步转动
        Vector3 rounded_cube_point_transform(Vector3 unit_point, Vector3 center, float half_size,
                float spin, float scale);
}

#endif
