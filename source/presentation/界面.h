#ifndef 星屑弹幕_界面_H
#define 星屑弹幕_界面_H

#include "../foundation/前置头文件包含.h"
#include "../foundation/公共类型.h"
#include "../foundation/常量表.h"

/*
界面
游戏阶段状态机与"非游玩画面"（主菜单 / 结算）的绘制

三态流转：
menu --回车或空格--> playing --玩家生命归零--> over
over --回车或空格或 R--> playing（重开）
over --ESC--> menu

约定：
<1>本模块只管"阶段"与"非游玩画面"，游玩画面由渲染器负责
<2>状态切换的判断条件（按键、生命归零）留在主循环中，
   本模块只提供状态读写与画面绘制，不做输入轮询，
   使输入来源唯一，便于将来接入手柄或重放
<3>文本取自 foundation/界面文案.h，由 presentation/字体.h 绘制；
   坐标与字号均为设计单位，缩放由 view::ui_camera() 统一承担
*/

namespace Stardust_Barrage
{
        //界面
        class Screen
        {
        public:
                //构造：初始处于主菜单
                Screen(void);

                //当前阶段
                game_state state(void) const;

                //切到游玩
                void to_playing(void);
                //切到结算
                void to_over(void);
                //切回主菜单
                void to_menu(void);

                //绘制主菜单
                void draw_menu(void) const;
                //绘制结算画面（叠加在冻结的游玩画面之上）
                void draw_over(int score, int wave, int kills, int level, int boss_kills) const;

        private:
                //当前阶段
                game_state phase = game_state::menu;
        };
}

#endif