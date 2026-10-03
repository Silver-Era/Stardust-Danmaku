#ifndef 星屑弹幕_生涯记录_H
#define 星屑弹幕_生涯记录_H

#include "../foundation/前置头文件包含.h"

/*
生涯记录
跨局保存的历史最高成绩（最高分 / 最高波次 / 最高等级 / 最高连击）

与"设置数据"的分工：
<1>设置数据存的是"玩家可调项"，会被设置界面逐项改写；
   生涯记录存的是"战绩统计"，玩家不可调，只在每局结束时按需刷新
<2>故本模块自持一份文件（assets/config/生涯记录.json），
   不走引擎的配置路由链路，避免与设置项的脏标记与方向投递互相干扰
<3>写入只在"刷新纪录"时发生（每局至多一次），不存在设置界面那种高频拖动写盘的问题

文件缺失、内容损坏、类型不符一律按"全 0"兜底，不阻断游戏启动。
*/

namespace Stardust_Barrage::career
{
        //生涯记录
        struct record
        {
                //历史最高分
                int best_score = 0;
                //历史最高波次
                int best_wave = 0;
                //历史最高等级
                int best_level = 0;
                //历史最高连击
                int best_combo = 0;
        };

        //装载生涯记录（文件缺失或解析失败时保持默认值并返回 false）
        bool load(void);

        //当前生涯记录（只读）
        const record& get(void);

        /*
        提交一局成绩：逐项取最大值，有刷新则立即落盘
        返回本局是否刷新了任意一项纪录（供结算画面显示"新纪录！"）
        */
        bool submit(int score, int wave, int level, int combo);

        //立即写回（退出前调用；本身无待写状态，只作保险）
        void flush(void);
}

#endif
