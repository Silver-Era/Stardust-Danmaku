#ifndef 星屑弹幕_渲染器_H
#define 星屑弹幕_渲染器_H

#include "../foundation/前置头文件包含.h"
#include "../foundation/公共类型.h"
#include "../entity/实体.h"
#include "../communication/事件总线.h"
#include "特效.h"
#include "地形.h"
#include "几何体.h"

/*
渲染器
以 raylib 绘制游玩画面与抬头显示（HUD）

严格约束（见执行计划 §八"渲染层只读世界、不反向改状态"）：
<1>本模块只读实体与统计，不修改任何游戏状态，不持有任何系统对象的引用
<2>绘制所需数据由调用方以 frame_view 一次性传入，渲染器不认识 World / Event_Broker，
   保证渲染层与逻辑层单向依赖
   （唯一例外是构造时把中转站交给内部的特效模块用于"订阅"事件——
     订阅同样只读，不构成对逻辑层的反向调用）
<3>文本一律取自 foundation/界面文案.h，并由 presentation/字体.h 绘制（微软雅黑，含中文字形）
<4>容器形参为非 const 引用而非 const 引用，原因是引擎 Object::valid() 未加 const
   （引擎文档已记为已知缺口），无法对 const 实体判定有效性；
   本模块以"只读约定"代替语言层面的 const 保护（见下方 frame_view 说明）
<5>两套相机：世界实体走 view::camera()（2.5D 透视倾斜 Camera3D，跟随玩家），
   HUD 与提示走 view::ui_camera()（Camera2D），故界面坐标一律按 1280x720 的设计单位书写，
   窗口缩放由视口统一承担
<6>三维坐标映射：游戏世界 (x, y) 映射到 (x, 0, y)，地面平面为 y=0，3D 的 y 轴为高度；
   实体离地高度取常量表"十一、2.5D 三维相机与呈现高度"组
<7>精细化表现（光晕 / 拖尾 / 粒子 / 冲击环 / 红闪 / 震动 / 星空网格）
   集中于 presentation/特效.h，本模块只负责在正确图层调用它
*/

namespace Stardust_Barrage
{
        //一帧绘制视图（只读数据的聚合，避免超长形参表）
        //约定：所有指针指向的数据在本帧内只读，渲染器不得写入
        struct frame_view
        {
                //玩家（玩家不入对象池，无 valid() 问题，可为 const）
                const player* hero = nullptr;
                //敌人容器（形参非 const，原因见文件头注释 <4>）
                vector<enemy>* enemies = nullptr;
                //投射物容器（同上）
                vector<projectile>* projectiles = nullptr;
                //掉落物容器（同上）
                vector<drop>* drops = nullptr;
                //当前首领（无则 nullptr；供顶部血条使用）
                const enemy* boss = nullptr;
                //界面提示列表
                const vector<Hud_Notice::notice>* notices = nullptr;
                //总得分
                int score = 0;
                //当前波次
                int wave = 1;
                //累计击杀
                int kills = 0;
                //当前等级
                int level = 1;
                //当前经验与升到下一级所需经验
                int xp = 0;
                int xp_need = 0;
                //当前连击数（0 表示无连击；达到 2 层以上才在 HUD 上显示）
                int combo = 0;
                //本局最高连击
                int combo_best = 0;
        };

        //渲染器
        class Renderer
        {
        public:
                //构造并接入事件总线（供内部特效模块订阅命中 / 击杀 / 受击）
                explicit Renderer(engine::Event_Broker& broker);

                //推进表现层一帧（衰减粒子 / 冲击环 / 震动 / 红闪）
                //仅在游玩推进时调用：结算与设置浮层的冻结画面不应继续衰减
                void advance(float dt);
                //清空活动特效（重开一局时调用）
                void reset(void);

                //绘制游玩画面（含背景、特效、HUD 与提示）
                void draw_play(const frame_view& view) const;

        private:
                /*
                绘制"贴近地图边缘"的屏幕边缘警示（界面相机内）
                <1>本版次取消了地面上的显式边界线（亮线与加性光带），方位感改由
                   本警示与右下角小地图承担：只有在玩家真的靠近边界时才给提示
                <2>四边各自按"玩家距该边的余量"决定渐变的浓淡，远离时完全不绘制
                */
                void draw_edge_alert(const frame_view& view) const;
                //绘制玩家（无敌期闪烁 + 发光）
                void draw_player(const player& hero) const;
                //绘制敌人（受击闪白 + 类型化轮廓）
                //形参取整帧视图而非敌人容器：射手在驻停时需要"敌人 → 玩家"方向来摆炮管
                void draw_enemies(const frame_view& view) const;
                //绘制投射物本体（光晕与拖尾由特效模块负责）
                void draw_projectiles(vector<projectile>& list) const;
                //绘制掉落物（经验晶粒：菱形八面体 + 上下浮动 + 自转）
                void draw_drops(vector<drop>& list) const;
                //绘制首领本体（三层嵌套核心 + 外环晶棱 + 悬浮环带 + 双角）
                void draw_boss_foe(Vector2 center, float radius, float body_h, bool detail,
                        float now) const;
                //绘制 HUD（得分 / 波次 / 击杀 / 等级 / 生命条 / 首领血条 / 帧率）
                void draw_hud(const frame_view& view) const;
                /*
                绘制右下角小地图（界面相机内）
                <1>本版次取消了地面上的显式边界线，方位感由"边缘警示 + 小地图"共同承担
                <2>只画标记不画地形：小地图的职责是"敌我在哪、离边多远"，不是地形复刻
                <3>受设置项 render.minimap 控制，关掉即完全不绘制
                */
                void draw_minimap(const frame_view& view) const;
                //绘制滚动提示
                void draw_notices(const frame_view& view) const;

                //玩家竖直八面体网格（纵长比取自常量表"十三、实体几何呈现"）
                //网格只与纵长比有关，构造时构建一次，之后逐帧复用
                octahedron hero_octa;
                //掉落物菱形八面体网格（纵长比取自常量表同组）
                octahedron drop_octa;

                //地表图层（草地 / 河道 / 草丛与花朵 / 河岸碎石）
                Terrain terrain;

                //精细化表现层（光晕 / 拖尾 / 粒子 / 冲击环 / 红闪 / 震动 / 星空网格）
                Effects effects;
        };
}

#endif