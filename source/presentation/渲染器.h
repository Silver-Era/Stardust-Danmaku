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
以白银纪元渲染核心绘制游玩画面，并以 Dear ImGui 绘制抬头显示（HUD）

严格约束（见执行计划"渲染层只读世界、不反向改状态"）：
<1>本模块只读实体与统计，不修改任何游戏状态，不持有任何系统对象的引用
<2>绘制所需数据由调用方以 frame_view 一次性传入，渲染器不认识 World / Event_Broker，
   保证渲染层与逻辑层单向依赖
   （唯一例外是构造时把中转站交给内部的特效模块用于"订阅"事件——订阅同样只读）
<3>文本一律取自 foundation/界面文案.h
<4>容器形参为非 const 引用而非 const 引用，原因是引擎 Object::valid() 未加 const；
   本模块以"只读约定"代替语言层面的 const 保护
<5>三维坐标映射：游戏世界 (x, y) 映射到 (x, 0, y)，地面平面为 y=0，3D 的 y 轴为高度
<6>两段绘制：draw_play 只登记三维绘制项（须在主循环内、frame_render 之前调用）；
   draw_hud 在 ImGui 帧内绘制界面层（由渲染上下文的 UI 回调调用）
*/

namespace Stardust_Barrage
{
        //一帧绘制视图（只读数据的聚合，避免超长形参表）
        struct frame_view
        {
                //玩家（玩家不入对象池，无 valid() 问题，可为 const）
                const player* hero = nullptr;
                //敌人容器
                std::span<enemy> enemies{};
                //投射物容器
                std::span<projectile> projectiles{};
                //掉落物容器
                std::span<drop> drops{};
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
                //当前连击数（0 表示无连击）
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
                void advance(float dt);
                //清空活动特效（重开一局时调用）
                void reset(void);

                //登记本帧三维绘制项（在主循环内、frame_render 之前调用）
                void draw_play(const frame_view& view);

                //在 ImGui 帧内绘制界面层（HUD / 提示 / 伤害数字 / 红闪 / 帧率）
                void draw_hud(void);

        private:
                //绘制"贴近地图边缘"的屏幕边缘警示
                void draw_edge_alert(void) const;
                //绘制贴地接地暗盘（替代渲染核心的不稳定方向光阴影）
                void draw_contact_shadows(const frame_view& view) const;
                //绘制玩家
                void draw_player(const player& hero) const;
                //绘制敌人
                void draw_enemies(const frame_view& view) const;
                //绘制投射物本体
                void draw_projectiles(std::span<projectile> list) const;
                //绘制掉落物
                void draw_drops(std::span<drop> list) const;
                //绘制首领本体
                void draw_boss_foe(const enemy& boss, float now) const;
                //绘制 HUD
                void draw_hud_panels(void) const;
                //绘制小地图
                void draw_minimap(void) const;
                //绘制滚动提示
                void draw_notices(void) const;

                //地表图层
                Terrain terrain;
                //精细化表现层
                Effects effects;
                //本帧视图（draw_play 写入、draw_hud 读取）
                frame_view current_view;
                //帧率估计（一阶平滑；供 HUD 显示，避免用单帧渲染耗时反推）
                float fps_estimate = 60.0f;
        };
}

#endif


