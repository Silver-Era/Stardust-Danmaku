#ifndef 星屑弹幕_地形_H
#define 星屑弹幕_地形_H

#include "../foundation/前置头文件包含.h"
#include "../foundation/公共类型.h"

/*
地形
地表图层：草地底色、草皮色斑、蜿蜒河道、草丛与花朵、河岸碎石

为什么独立成文件：
地表是"整图一次性生成、每帧只画可视区"的静数据，与 特效.h 里那批
"事件驱动、随时生灭"的活动元素（粒子 / 冲击环 / 震动）生命周期完全不同；
分开放置也避免特效模块继续膨胀。

生成时机：
<1>构造时生成一次（进主菜单时地表就已经在了）
<2>渲染器 reset() 时重新生成 —— 每局开局的地形都不一样（河道相位、草皮色斑与植被分布）

绘制位置（由渲染器调用）：
相机内、背景之后：背景星空网格之上仍是地表，故网格线会成为浮在草地上的参考线。

性能：
全图植被过万，全量绘制会直接压垮帧率，故 draw() 内部按可视区做 AABB 裁剪，
只绘制相机附近的一小片（余量见常量表 terrain_cull_margin）。

开关：
render.terrain_detail 关闭时不画草丛、花朵与碎石，只保留草地与河道
（草地与河构成"地表是否成立"的底线，不随开关消失）。
*/

namespace Stardust_Barrage
{
        //地表
        class Terrain
        {
        public:
                Terrain(void);

                //重新生成整张地图的地表布局（每局开局调用）
                void regenerate(void);

                //绘制地表（须在 BeginMode3D 之内，且位于背景之后、实体之前）
                void draw(void) const;

        private:
                //一株植被：以单个三角面表达（草叶或花瓣）
                struct blade
                {
                        //根部位置（世界坐标）
                        vec2 pos{};
                        //朝向角（弧度）：叶面向该方向倾斜
                        float angle = 0.0f;
                        //根部宽度（世界单位）
                        float width = 4.0f;
                        //高度（3D 的 y 方向，世界单位）
                        float height = 20.0f;
                        //是否花朵（花朵另叠一颗亮心）
                        bool flower = false;
                        //颜色
                        Color color{ 0, 0, 0, 0 };
                };

                //河道中心线采样点
                struct river_node
                {
                        //中心 x（世界坐标）
                        float center_x = 0.0f;
                        //河面半宽
                        float half_width = 0.0f;
                };

                //草皮色斑
                struct patch
                {
                        //中心（世界坐标）
                        vec2 pos{};
                        //半径
                        float radius = 100.0f;
                        //颜色
                        Color color{ 0, 0, 0, 0 };
                };

                //河岸碎石
                struct pebble
                {
                        //中心（世界坐标）
                        vec2 pos{};
                        //半径
                        float radius = 6.0f;
                };

                //[0,1) 随机浮点（引擎随机器只给整数区间，故自行换算）
                float rand01(void);
                //[lo, hi) 随机浮点
                float rand_range(float lo, float hi);

                //河道中心线的 x 坐标（z 处）
                float river_center(float z) const;
                //河道半宽（z 处）
                float river_width(float z) const;
                //第 index 个采样点的 z 坐标
                float node_z(int index) const;

                //生成：河道采样 / 草皮色斑 / 植被 / 碎石
                void build_river(void);
                void build_patches(void);
                void build_plants(void);
                void build_pebbles(void);

                //绘制：底色与色斑 / 河道 / 植被 / 碎石
                void draw_ground(void) const;
                void draw_river(void) const;
                void draw_plants(void) const;
                void draw_pebbles(void) const;
                //绘制单株植被（花朵多叠一层花心）
                void draw_blade(const blade& item) const;

                //河道中心线采样（沿世界 z 轴等步长排列）
                vector<river_node> river;
                //草皮色斑
                vector<patch> patches;
                //草丛
                vector<blade> grasses;
                //花朵
                vector<blade> flowers;
                //河岸碎石
                vector<pebble> pebbles;

                //河道主 / 次 / 宽度三个正弦分量的相位（每局重随机，故同一张图的河道走向不同）
                float phase_main = 0.0f;
                float phase_sub = 0.0f;
                float phase_width = 0.0f;

                //随机数生成器（引擎层 PCG32，按整数类型取随机数）
                engine::Random_Generator<int64_t> rng;
        };
}

#endif
