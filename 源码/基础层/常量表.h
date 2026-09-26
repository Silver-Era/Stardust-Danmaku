#ifndef 星屑弹幕_常量表_H
#define 星屑弹幕_常量表_H

#include "前置头文件包含.h"

/*
常量表
全部可调数值集中于此，便于统一调参

设计说明：
<1>不使用引擎层 Config_Loader / Data_Validator —— 本作参数规模仅十余项，
   为其引入配置加载与数据校验属过度工程；集中常量表即可满足调参需求
<2>界面布局一律以"设计单位"表达（设计分辨率 1280x720），
   实际屏幕像素 = 设计单位 x 视口缩放（见 基础层/视口.h），
   故常量表内不出现任何与真实窗口像素相关的数值
<3>地图尺寸取设计尺寸的 5 倍：玩家在屏幕中央被跟随，
   只有接近地图边界时相机才会停住并让玩家离开屏幕中心

调参目标（由 --soak 无头压测复验）：
峰值同屏投射物 >= 400、峰值同屏敌人 >= 150。
设定该目标的用意是让四叉树与对象池成为"必需品"而非"装饰品"：
若同屏只有数十个实体，全量两两判定在 60 帧下也是零成本，
空间分区与对象池就没有存在的必要。
*/

namespace Gluttonous_Snake::setting
{
        //========================================================================
        // 一、设计分辨率、窗口与地图
        //========================================================================

        //设计分辨率基准宽（界面布局与可视区均以此为准）
        inline constexpr int design_width = 1280;
        //设计分辨率基准高
        inline constexpr int design_height = 720;

        //初始窗口占显示器的比例（默认四分之三屏幕）
        inline constexpr float window_screen_ratio = 0.75f;
        //窗口最小宽（像素）
        inline constexpr int window_min_width = 960;
        //窗口最小高（像素）
        inline constexpr int window_min_height = 540;

        //地图半宽（世界单位）——取设计半宽的五倍
        inline constexpr float map_half_width = design_width * 0.5f * 5.0f;
        //地图半高（世界单位）——取设计半高的五倍
        inline constexpr float map_half_height = design_height * 0.5f * 5.0f;

        //========================================================================
        // 二、空间分区
        //========================================================================

        //四叉树最小区块边长（地图放大后仍保持该粒度：命中判定精度不变）
        inline constexpr uint64_t tree_block_size = 64;
        //四叉树初始边长（须覆盖地图尺度，否则插入与查询会反复触发扩树）
        inline constexpr uint64_t tree_min_size = 8192;
        //四叉树边长上限
        inline constexpr uint64_t tree_max_size = 65536;

        //========================================================================
        // 三、玩家
        //========================================================================

        //玩家半径
        inline constexpr float player_radius = 12.0f;
        //玩家移动速度（像素/秒，须显著高于敌人，否则无法拉开距离）
        inline constexpr float player_speed = 280.0f;
        //玩家初始生命
        inline constexpr int player_hp = 120;
        //玩家受击无敌时长（秒）
        inline constexpr float player_invuln_time = 0.45f;

        //========================================================================
        // 四、玩家武器
        //========================================================================

        //射击冷却（秒）
        inline constexpr float weapon_cooldown = 0.12f;
        //单发伤害
        inline constexpr int weapon_damage = 12;
        //弹速（像素/秒）
        inline constexpr float weapon_bullet_speed = 600.0f;
        //弹半径
        inline constexpr float weapon_bullet_radius = 4.0f;
        //射程（像素，决定弹丸存活时长）
        inline constexpr float weapon_range = 420.0f;

        //========================================================================
        // 五、敌人
        //========================================================================

        //小兵半径
        inline constexpr float normal_radius = 10.0f;
        //小兵生命
        inline constexpr int normal_hp = 24;
        //小兵最小速度（像素/秒）
        inline constexpr float normal_speed_min = 60.0f;
        //小兵最大速度
        inline constexpr float normal_speed_max = 110.0f;
        //小兵接触伤害（刻意压低：包围不再是秒杀，玩家须能在人群中坚持到密度成形）
        inline constexpr int normal_contact_damage = 3;
        //小兵击杀得分
        inline constexpr int normal_score = 10;

        //精英半径
        inline constexpr float elite_radius = 18.0f;
        //精英生命（够厚以持续释放弹幕，但不能厚到永不可清）
        inline constexpr int elite_hp = 160;
        //精英速度
        inline constexpr float elite_speed = 50.0f;
        //精英接触伤害
        inline constexpr int elite_contact_damage = 5;
        //精英击杀得分
        inline constexpr int elite_score = 50;
        //精英弹幕发射间隔（秒）
        inline constexpr float elite_fire_interval = 2.0f;
        //精英单次弹幕发数
        inline constexpr int elite_fire_count = 8;

        //========================================================================
        // 六、敌弹
        //========================================================================

        //敌弹半径
        inline constexpr float enemy_bullet_radius = 5.0f;
        //敌弹速度（像素/秒）
        inline constexpr float enemy_bullet_speed = 220.0f;
        //敌弹伤害
        inline constexpr int enemy_bullet_damage = 4;
        //敌弹存活时长（秒）——同屏弹量由此值与精英数量共同决定
        inline constexpr float enemy_bullet_life = 5.0f;

        //========================================================================
        // 七、刷怪与难度
        //========================================================================

        //可视区外生成余量（像素）：敌人自画面外一个余量处走入，而非凭空出现
        inline constexpr float spawn_margin = 60.0f;
        //初始刷怪速率（只/秒，须高于玩家清怪速度，密度方能累积）
        inline constexpr float spawn_rate_base = 8.0f;
        //难度提升周期（秒）
        inline constexpr float spawn_rate_period = 12.0f;
        //每周期速率增长比例
        inline constexpr float spawn_rate_growth = 0.45f;
        //刷怪速率上限（只/秒）
        inline constexpr float spawn_rate_cap = 60.0f;
        //精英出现概率（每只小兵生成时掷骰）——敌弹总量由精英数量决定
        inline constexpr float elite_chance = 0.12f;
        //同屏敌人上限（保护性能）
        inline constexpr int enemy_cap = 400;

        //========================================================================
        // 八、界面提示
        //========================================================================

        //单条提示显示时长（秒）
        inline constexpr float notice_life = 2.5f;
        //提示列表上限（超出丢弃最旧）
        inline constexpr int notice_cap = 6;

        //========================================================================
        // 九、字体
        //========================================================================

        //字体栅格化基准字号（像素）：界面最大字号为 62 设计单位，
        //此值须不小于"最大字号 x 视口缩放（屏幕高 / 720）"，否则大字号会被拉伸得发虚
        //取 128 是为了在 2K 及以上显示器（缩放系数 1.5~2.25）仍保留足够像素密度；
        //绘制时用双线性过滤，轻微上下缩放不会出现明显锯齿
        inline constexpr int font_base_size = 128;

        //========================================================================
        // 十、性能与自检
        //========================================================================

        //投射物池容量参考值（对象池为动态增长，此值仅用于自检预检）
        inline constexpr int projectile_cap = 4096;
        //自检要求的最小四叉树查询正确性样本数
        inline constexpr int self_test_sample_num = 64;
}

#endif