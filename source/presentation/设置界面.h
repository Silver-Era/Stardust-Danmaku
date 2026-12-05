#ifndef 星屑弹幕_设置界面_H
#define 星屑弹幕_设置界面_H

#include "../foundation/前置头文件包含.h"

/*
设置界面
以浮层形式呈现的五组设置面板（难度 / 战斗 / 渲染 / 窗口 / 成长，共 25 项）

浮层语义（而非新增游戏阶段）：
面板可在主菜单、游玩、结算三处任意呼出，呼出期间"原阶段不变"，
只是把逻辑帧整体冻结（主循环据 visible() 决定是否推进 帧推进.cpp）。
若做成第四种 game_state，则"从哪来、回哪去"要额外记账，反而更复杂。

坐标系（关键）：
面板由引擎原生 UI 绘制，窗口位置与尺寸按"设计单位 × 缩放系数"换算为屏幕像素；
缩放系数取"界面缩放 / 按宽装得下 / 按高装得下"三者最小值，保证窄窗口下面板完整可见。

实时生效与持久化：
面板每帧取一份 config::get() 的副本交给控件改写，
帧末与原件比对，有差异才 config::replace + config::mark_dirty，
故"改动下一帧生效、约 0.4 秒后落盘"，且未改动时不做任何多余工作。

窗口类设置（全屏 / 分辨率）需要立刻作用于操作系统窗口：
为避免在绘制中途重建窗口，本模块只登记待办，由调用方在帧末调用 view::apply_window()。
*/

namespace Stardust_Barrage
{
        //设置界面产生的动作
        enum class settings_action
        {
                //无动作
                none,
                //返回游戏（关闭浮层）
                resume,
                //返回主菜单
                menu,
                //退出游戏
                quit
        };

        //设置界面（浮层）
        class Settings_Panel
        {
        public:
                //构造
                Settings_Panel(void);

                //打开 / 关闭
                void open(void);
                void close(void);
                //是否处于打开状态
                bool visible(void) const;

                //构建常驻控件（幂等；须在界面分层预留后调用）
                void build(void);
                //同步浮层显隐（关闭时隐藏全部控件）
                void set_visible(bool visible);

                //绘制并处理交互，返回本次产生的界面动作
                settings_action draw(void);

                //本次交互是否改动了窗口类设置（由调用方在帧末应用）
                bool window_pending(void) const;
                //清空窗口待办标记
                void clear_window_pending(void);

        private:
                //是否打开
                bool shown = false;
                //是否存在待应用的窗口设置改动
                bool window_dirty = false;
        };
}

#endif