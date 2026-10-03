#ifndef 星屑弹幕_帧推进_H
#define 星屑弹幕_帧推进_H

#include "前置头文件包含.h"
#include "公共类型.h"
#include "世界.h"
#include "实体.h"
#include "武器.h"
#include "波次系统.h"
#include "Boss系统.h"
#include "战斗系统.h"
#include "成长系统.h"
#include "事件总线.h"

/*
帧推进
游玩状态下"一个逻辑帧"的唯一实现

为什么单独成模块：窗口主循环（主调函数）与无头压测（功能自检的 soak 入口）
必须走完全相同的帧序——若各写一份，任何一处单独改动都会使压测数据不再代表
真实运行路径。故帧序在此集中一次，调用方只提供"本帧移动方向"与"帧步长"。

帧序（顺序不可调换，理由见下）：
<1>玩家移动 → 地图边界钳制 → view::follow 相机跟随
   —— 相机必须在投放之前定位：波次的"画面外出生点"由本帧可视区决定
<2>Entity_Store::advance：位移、玩家计时器衰减、精英弹幕发射、越界弹丸回收、掉落物吸附
   —— 本步既有"生成"也有"卸载"，必须先于空间索引重建
<3>Boss_System::update：首领阶段推进与弹幕节拍（生成）
   —— 紧随 <2>：首领的血量与阶段在位移之后即已确定，弹幕生成也须早于索引重建
<4>Wave_System::update：按速率投放敌人；命中首领档则生成首领（生成）
   —— 在 Boss 系统之后：本帧刚出生的首领不会在同一帧立刻开火，出场更干净
<5>Weapon_System::update：索敌出膛（生成）
<6>World::frame_begin + 遍历有效实体写入本帧索引
   —— 索引重建必须晚于全部生成动作，且帧戳在此之前已递增，
      上一帧残留编号借此整体失效
<7>Combat_System::resolve：四叉树广相 + 圆-圆窄相 + 发布事件（卸载）
   —— 卸载发生在索引重建之后，故本帧索引中不会出现"卸载后又复用同编号"的错配
<8>Progression_System::update：吸收掉落物 → 累计经验 → 升级判定 → 抽取候选
   —— 必须在战斗之后：本帧击杀产生的掉落物要等到下一帧才可能被吸收，
      这样"击杀 → 掉落 → 吸收"三段在同帧内不会互相踩踏
<9>Score_Board::tick：连击窗口计时衰减
   —— 计分板订阅死亡事件，而"连击超时清零"是一条随时间推进的规则，
      故调用点收敛在帧序里（帧序仍是每帧规则的唯一实现）
<10>Hud_Notice::advance：提示计时衰减

本函数不含渲染、不含阶段切换、不含输入轮询：
<1>渲染由渲染器负责（见 渲染器.h）
<2>阶段切换与输入留在主循环（使输入来源唯一，便于压测替换为脚本走位）
*/

namespace Stardust_Barrage
{
        //帧步长上限（秒）：极端卡顿（切窗口、断点）时钳制，避免实体瞬移穿过目标
        inline constexpr float frame_step_max = 0.1f;

        //推进一个逻辑帧
        void advance_play_frame(World& world, Entity_Store& store, Weapon_System& weapon,
                Wave_System& wave, Boss_System& boss, Combat_System& combat,
                Progression_System& prog, Score_Board& score_board, Hud_Notice& hud,
                const vec2& move_dir, float dt);
}

#endif