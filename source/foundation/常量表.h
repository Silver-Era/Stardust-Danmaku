#ifndef 星屑弹幕_常量表_H
#define 星屑弹幕_常量表_H

#include "前置头文件包含.h"

/*
常量表
全部"固定"数值集中于此，便于统一查阅

设计说明：
<1>本表只保留"不随设置变化"的固定值：设计分辨率、地图尺寸、四叉树参数、字体基准字号等；
   可在设置界面调整的项（刷怪速率、玩家速度与生命、武器射速与伤害、敌人上限、精英概率、
   屏幕震动、粒子与拖尾、帧率显示、分辨率、全屏、视野缩放）统一存放于
   foundation/设置数据.h，运行时可改并下一帧生效
<2>界面布局一律以"设计单位"表达（设计分辨率 1280x720），
   实际屏幕像素 = 设计单位 x 视口缩放（见 foundation/视口.h），
   故常量表内不出现任何与真实窗口像素相关的数值
<3>地图尺寸取设计尺寸的 5 倍：玩家在屏幕中央被跟随，
   只有接近地图边界时相机才会停住并让玩家离开屏幕中心

调参目标（由 --soak 无头压测复验，取设置默认值）：
峰值同屏投射物 >= 400、峰值同屏敌人 >= 150。
设定该目标的用意是让四叉树与对象池成为"必需品"而非"装饰品"：
若同屏只有数十个实体，全量两两判定在 60 帧下也是零成本，
空间分区与对象池就没有存在的必要。
*/

namespace Stardust_Barrage::setting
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
        //    可调项（移动速度、生命上限）见 foundation/设置数据.h
        //========================================================================

        //玩家半径
        inline constexpr float player_radius = 12.0f;
        //玩家受击无敌时长（秒）
        inline constexpr float player_invuln_time = 0.45f;

        //========================================================================
        // 四、玩家武器
        //    可调项（射击间隔、单发伤害）见 foundation/设置数据.h
        //========================================================================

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
        //    可调项（刷怪速率、难度增长、精英概率、敌人上限）见 foundation/设置数据.h
        //========================================================================

        //可视区外生成余量（像素）：敌人自画面外一个余量处走入，而非凭空出现
        inline constexpr float spawn_margin = 60.0f;
        //难度提升周期（秒）
        inline constexpr float spawn_rate_period = 12.0f;
        //刷怪速率上限（只/秒）
        inline constexpr float spawn_rate_cap = 60.0f;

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

        //========================================================================
        // 十一、2.5D 三维相机与呈现高度
        //    世界图层以"透视倾斜相机"呈现：地面为 y=0 平面，游戏 (x, y) 映射到 (x, 0, y)，
        //    3D 的 y 轴为高度。相机的离地高度与后退距离由 视口.cpp 按本组角度与
        //    "目标纵向可视半高（设计高的一半 / 视野缩放）"反解得出，故本组不出现像素量值
        //========================================================================

        //相机俯仰角（度，自水平向下）：50 度时横向可视尺度与原 2D 视角基本一致
        inline constexpr float camera_pitch_deg = 50.0f;
        //相机纵向视场角（度）：取较小视场角以抑制透视畸变，保证弹幕可读性
        inline constexpr float camera_fov_deg = 45.0f;

        //玩家球心离地高度（呈现用，非玩法参数）
        inline constexpr float hero_render_height = 26.0f;
        //小兵柱体高度
        inline constexpr float enemy_render_height = 20.0f;
        //精英柱体高度
        inline constexpr float elite_render_height = 32.0f;
        //弹丸球心离地高度
        inline constexpr float projectile_render_height = 16.0f;
        //粒子球心离地高度
        inline constexpr float particle_render_height = 14.0f;
        //背景星点离地高度
        inline constexpr float star_render_height = 4.0f;
        //地面光环与光池离地高度（略高于地面，避免与网格线重叠闪烁）
        inline constexpr float ground_ring_height = 1.0f;
}

#endif