#ifndef 星屑弹幕_地形_H
#define 星屑弹幕_地形_H

#include "../foundation/前置头文件包含.h"
#include "../foundation/公共类型.h"

/*
地形
地表图层：草地底色、草皮色斑、蜿蜒河道、草丛与花朵、河岸碎石

设计要点：
<1>整图一次性生成、每帧只画可视区；河道条带合并为静态网格，植被与碎石按色调分批实例化
<2>构造时只生成布局数据；网格资源在首次绘制时惰性创建（渲染器此时已就绪）
<3>渲染器 reset() 时重新生成 —— 每局开局的地形都不一样（河道相位、植被分布）
<4>render.terrain_detail 关闭时不画草丛、花朵与碎石，只保留草地与河道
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

                //绘制地表（在实体之前）
                void draw(void);

        private:
                //一株植被：十字草由同一三角面两向实例化（双面材质）
                struct blade
                {
                        //根部位置（世界坐标）
                        vec2 pos{};
                        //朝向角（弧度）
                        float angle = 0.0f;
                        //根部宽度（世界单位）
                        float width = 4.0f;
                        //高度（3D 的 y 方向，世界单位）
                        float height = 20.0f;
                        //是否花朵（花朵另叠一颗亮心）
                        bool flower = false;
                        //色调下标（草 0..2 / 花 3..5）
                        int tone = 0;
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

                //按当前布局重建河道静态网格（浅滩 / 河面 / 水光）
                void rebuild_meshes(void);

                //绘制：底色与色斑 / 河道 / 植被 / 碎石
                void draw_ground(void);
                void draw_river(void);
                void draw_plants(void);
                void draw_pebbles(void);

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

                //河道静态网格（浅滩 / 河面 / 水光）
                SilverEngine::Mesh_Handle bank_mesh = 0;
                SilverEngine::Mesh_Handle water_mesh = 0;
                SilverEngine::Mesh_Handle glow_mesh = 0;
                //河道网格是否需要重建
                bool mesh_dirty = true;

                //河道主 / 次 / 宽度三个正弦分量的相位（每局重随机）
                float phase_main = 0.0f;
                float phase_sub = 0.0f;
                float phase_width = 0.0f;

                //随机数生成器（引擎层 PCG32，按整数类型取随机数）
                SilverEngine::Random_Generator<int64_t> rng;
        };
}

#endif
