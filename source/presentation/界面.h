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
        /*
        结算数据汇总
        由应用层在玩家阵亡时组装一次，交给界面绘制；
        用结构体而非超长形参表，是为了让"结算要展示什么"这件事只有一个改动点
        */
        struct result_summary
        {
                //总得分
                int score = 0;
                //到达波次
                int wave = 1;
                //累计击杀
                int kills = 0;
                //等级
                int level = 1;
                //首领击杀数
                int boss_kills = 0;
                //本局最高连击
                int best_combo = 0;
                //存活时长（秒）
                float elapsed = 0.0f;
                //每秒伤害
                float dps = 0.0f;
                //历史最高分（已含本局刷新后的值）
                int best_score = 0;
                //本局是否刷新了任意一项生涯纪录
                bool new_record = false;
        };

        //界面
        class Screen
        {
        public:
                //构造：初始处于主菜单
                Screen(void);

                //当前阶段
                game_state state(void) const;

                //切到游玩（同时清除暂停态）
                void to_playing(void);
                //切到结算（同时清除暂停态）
                void to_over(void);
                //切回主菜单（同时清除暂停态）
                void to_menu(void);

                //是否处于暂停（游玩中被暂停）
                bool paused(void) const;
                //设置暂停态（仅在游玩阶段有意义）
                void set_paused(bool value);

                //绘制主菜单（best_score / best_wave 为生涯最高成绩，0 表示尚无记录）
                void draw_menu(int best_score, int best_wave) const;
                //绘制结算画面（叠加在冻结的游玩画面之上）
                void draw_over(const result_summary& result) const;
                //绘制暂停浮层（叠加在冻结的游玩画面之上）
                void draw_pause(void) const;

        private:
                //当前阶段
                game_state phase = game_state::menu;
                //暂停标记（仅游玩阶段有效；重开与阶段切换一律清掉）
                bool pause_flag = false;
        };
}

#endif