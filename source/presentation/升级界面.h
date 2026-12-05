#ifndef 星屑弹幕_升级界面_H
#define 星屑弹幕_升级界面_H

#include "../foundation/前置头文件包含.h"
#include "成长系统.h"

/*
升级界面
局内升级的"三选一"浮层

浮层语义（与设置浮层同款）：不新增游戏阶段，只在"游玩中且存在候选"时覆盖一层，
期间逻辑帧整体冻结（主循环据此决定是否推进 帧推进.cpp）。
若做成新阶段，则"从哪来、回哪去"要额外记账，反而更复杂。

坐标系（关键）：
鼠标命中一律用 GetMousePosition() 的屏幕像素坐标，故本界面直接画在屏幕像素空间，
设计单位统一乘 view::scale() 后落笔（与设置界面同款理由）。

只读纪律：
本界面只读取 Progression_System 的候选（candidate_info），不修改任何玩法状态；
被点中的下标回传给调用方，由调用方调用 apply_pick 落地。
*/

namespace Stardust_Barrage
{
        //升级界面（浮层）
        class Upgrade_Panel
        {
        public:
                //构造
                Upgrade_Panel(void) = default;

                //构建常驻控件（幂等；须在界面分层预留后调用）
                void build(void);
                //同步浮层显隐（关闭时隐藏全部控件）
                void set_visible(bool visible);

                //绘制并处理交互：返回被点中的候选下标（0 起），本次无选择返回 -1
                int draw(const Progression_System& prog);
        };
}

#endif
