#ifndef 星屑弹幕_渲染器_H
#define 星屑弹幕_渲染器_H

#include "../基础层/前置头文件包含.h"
#include "../基础层/公共类型.h"
#include "../实体层/实体.h"
#include "../通信层/事件总线.h"

/*
渲染器
以 raylib 绘制游玩画面与抬头显示（HUD）

严格约束（见执行计划 §八"渲染层只读世界、不反向改状态"）：
<1>本模块只读实体与统计，不修改任何游戏状态，不持有任何系统对象的引用
<2>绘制所需数据由调用方以 frame_view 一次性传入，渲染器不认识 World / Event_Broker，
   保证渲染层与逻辑层单向依赖
<3>文本一律取自 基础层/界面文案.h，并由 表现层/字体.h 绘制（微软雅黑，含中文字形）
<4>容器形参为非 const 引用而非 const 引用，原因是引擎 Object::valid() 未加 const
   （引擎文档已记为已知缺口），无法对 const 实体判定有效性；
   本模块以"只读约定"代替语言层面的 const 保护（见下方 frame_view 说明）
<5>两套相机：世界实体走 view::camera()（跟随玩家），HUD 与提示走 view::ui_camera()，
   故界面坐标一律按 1280x720 的设计单位书写，窗口缩放由视口统一承担
*/

namespace Gluttonous_Snake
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
                //界面提示列表
                const vector<Hud_Notice::notice>* notices = nullptr;
                //总得分
                int score = 0;
                //当前波次
                int wave = 1;
                //累计击杀
                int kills = 0;
        };

        //渲染器
        class Renderer
        {
        public:
                //构造
                Renderer(void);

                //绘制游玩画面（含 HUD 与提示）
                void draw_play(const frame_view& view) const;

        private:
                //绘制地图边界（世界坐标；供玩家判断"离边缘还有多远"）
                void draw_map_border(void) const;
                //绘制玩家（无敌期闪烁）
                void draw_player(const player& hero) const;
                //绘制敌人（受击闪白）
                void draw_enemies(vector<enemy>& list) const;
                //绘制投射物（按归属着色）
                void draw_projectiles(vector<projectile>& list) const;
                //绘制 HUD（得分 / 波次 / 击杀 / 生命条 / 帧率）
                void draw_hud(const frame_view& view) const;
                //绘制滚动提示
                void draw_notices(const frame_view& view) const;
        };
}

#endif