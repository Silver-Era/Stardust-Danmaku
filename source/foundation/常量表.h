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
        /*
        窗口底部为任务栏预留的纵向余量（像素）
        显示器查询只给整屏尺寸、不给可用工作区，故窗口夹取时按该值预留，
        否则窗口底部会被任务栏遮住（左下生命条与经验条被切的直接原因）
        */
        inline constexpr int window_taskbar_margin = 56;
        //窗口四周为边框预留的余量（像素）
        inline constexpr int window_edge_margin = 16;

        //地图半宽（世界单位）——取设计半宽的十六倍（面积约为旧图的十倍）
        inline constexpr float map_half_width = design_width * 0.5f * 16.0f;
        //地图半高（世界单位）——取设计半高的十六倍（面积约为旧图的十倍）
        inline constexpr float map_half_height = design_height * 0.5f * 16.0f;

        //========================================================================
        // 二、空间分区
        //========================================================================

        //四叉树最小区块边长（地图放大后仍保持该粒度：命中判定精度不变）
        inline constexpr uint64_t tree_block_size = 64;
        //四叉树初始边长（须覆盖地图尺度，否则插入与查询会反复触发扩树）
        inline constexpr uint64_t tree_min_size = 32768;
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
        //多重弹的发散全角（度）：多发弹以瞄准方向为中心在该角度内均匀散开
        inline constexpr float weapon_multishot_spread_deg = 14.0f;
        //单发弹丸最多可命中的敌人数（1 次直击 + 最多 3 次穿透，与卡池穿透上限一致）
        inline constexpr int weapon_hit_cap = 4;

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

        //精英半径（同时是碰撞半径；放大以与小怪拉开更明显的体量差）
        inline constexpr float elite_radius = 23.0f;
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
        inline constexpr float elite_render_height = 42.0f;
        //射手炮塔高度（比小兵略低：贴地架设的火力点）
        inline constexpr float ranged_render_height = 18.0f;
        //自爆兵高度（略高于小兵：竖直尖弹的形体）
        inline constexpr float bomber_render_height = 26.0f;
        //弹丸球心离地高度
        inline constexpr float projectile_render_height = 16.0f;
        //粒子球心离地高度
        inline constexpr float particle_render_height = 14.0f;
        //背景星点离地高度
        inline constexpr float star_render_height = 4.0f;
        //地面光环与光池离地高度（略高于地面，避免与网格线重叠闪烁）
        inline constexpr float ground_ring_height = 1.0f;
        //首领球心离地高度（体量最大，离地最高）
        inline constexpr float boss_render_height = 62.0f;
        //掉落物球心离地高度
        inline constexpr float drop_render_height = 10.0f;

        //========================================================================
        // 十二、地表与植被（纯呈现，不参与任何玩法判定）
        //    世界坐标 (x, y) 映射到 3D (x, 0, y)，故本组"高度"均为 3D 的 y 值。
        //    各图层由低到高分层铺开且互不共面：共面会导致深度测试抖动（闪烁）。
        //    是否绘制草丛与花朵另受设置项 render.terrain_detail 控制，
        //    草地与河道始终绘制，保证关掉细节后地表仍然成立
        //========================================================================

        //草地底色平面高度
        inline constexpr float ground_base_height = -0.60f;
        //草皮色斑高度（叠于底色之上，形成深浅不均的草皮）
        inline constexpr float ground_patch_height = -0.45f;
        //河岸浅滩高度
        inline constexpr float river_bank_height = -0.30f;
        //河面高度
        inline constexpr float river_surface_height = -0.15f;

        //河道中心线采样步长（世界单位）：越小河道越平滑，代价是铺设的条带更多
        inline constexpr float river_sample_step = 140.0f;
        //河道蜿蜒主振幅与次振幅（世界单位）——两者之和须小于地图半宽，否则河道会出图
        inline constexpr float river_bend_amplitude_main = 1400.0f;
        inline constexpr float river_bend_amplitude_sub = 700.0f;
        //河道蜿蜒主波长与次波长（世界单位）
        inline constexpr float river_bend_wavelength_main = 3600.0f;
        inline constexpr float river_bend_wavelength_sub = 1300.0f;
        //河面半宽基准与沿程波动幅度（世界单位）
        inline constexpr float river_half_width = 230.0f;
        inline constexpr float river_half_width_swing = 85.0f;
        //河岸浅滩在河面之外的额外宽度
        inline constexpr float river_bank_extra = 46.0f;
        //出生点附近允许的河道中心线最大偏移：
        //相位若随机得更远，河道就整条绕到地图边角，开局视野里一滴水都看不到，
        //故生成时据此做拒绝采样（只影响开局观感，不参与任何玩法判定）
        inline constexpr float river_birth_offset_limit = 260.0f;

        //草皮色斑数量与半径范围（世界单位）
        inline constexpr int ground_patch_count = 420;
        inline constexpr float ground_patch_radius_min = 180.0f;
        inline constexpr float ground_patch_radius_max = 640.0f;

        //植被采样网格边长（世界单位）：每格随机撒一撮植被，格小则密
        inline constexpr float vegetation_cell = 36.0f;
        //单个网格内随机生成的草株数上限（实际取 0 ~ 该值）
        inline constexpr int vegetation_grass_per_cell = 4;
        //单个网格内生成花朵的概率（百分比）
        inline constexpr int vegetation_flower_percent = 8;
        //草株高度范围（3D 的 y 方向）
        inline constexpr float grass_height_min = 16.0f;
        inline constexpr float grass_height_max = 34.0f;
        //草株根部宽度范围
        inline constexpr float grass_width_min = 3.0f;
        inline constexpr float grass_width_max = 7.0f;
        //花朵尺寸（花瓣面半径）
        inline constexpr float flower_size = 11.0f;

        //每段河道两岸的碎石数量与半径范围
        inline constexpr int river_pebble_per_segment = 3;
        inline constexpr float pebble_radius_min = 4.0f;
        inline constexpr float pebble_radius_max = 11.0f;

        //地表植被的可见性余量（世界单位）：略大于可视区半尺寸，
        //使植被在相机移动时不会于画面边缘突兀地"跳"出来
        inline constexpr float terrain_cull_margin = 140.0f;

        //========================================================================
        // 十三、实体几何呈现（纯呈现，不参与任何玩法判定）
        //    玩家为竖直八面体：赤道四个顶点 + 上下各一个尖点，共 8 个三角面、12 条棱。
        //    敌人几何的比例系数（角长 / 臂长 / 爪长 / 刺长等）由渲染器按体半径现算，
        //    因其随实体类型与尺寸变化，不属于"固定数值"，故不进本组；
        //    精英形体依据用户提供的参考图：竖直长八面体核心 + 顶部双角 + 头冠 + 肩甲
        //    + 分段棱锥臂 + 弯钩爪 + 下摆刺
        //========================================================================

        //玩家八面体赤道半径 ÷ 玩家碰撞半径
        inline constexpr float hero_octa_radius_scale = 1.15f;
        //玩家八面体上下尖点高度 ÷ 赤道半径（大于 1 即为竖直拉长）
        inline constexpr float hero_octa_height_scale = 1.60f;
        //玩家八面体绕竖直轴的自转角速度（弧度/秒）
        inline constexpr float hero_octa_spin_speed = 0.55f;
        //玩家八面体的呼吸缩放幅度（缩放系数在 1±该值之间脉动）
        inline constexpr float hero_octa_breathe = 0.045f;
        //玩家八面体棱线浮出表面的比例（避免与三角面共面而深度抖动或被完全遮挡）
        inline constexpr float hero_octa_edge_lift = 1.006f;

        //小怪球体的环数与分段数、包裹条带的数量与段数已迁至"十六、扩展玩法"
        //（按建模精度档位给出多档取值：mob_sphere_rings_by_detail 等），故本组不再保留单一值
        //包裹条带两端超出球面的比例，形成翘角
        inline constexpr float mob_band_tip_extra = 0.16f;

        //精英核心赤道半径 ÷ 体半径（收窄以显瘦长）
        inline constexpr float elite_core_radius_scale = 0.85f;
        //精英核心上下尖端距离 ÷ 赤道半径（大于 1 即为竖直拉长）
        inline constexpr float elite_core_elongation = 1.40f;

        /*
        精英各部件数量（比例系数同样由渲染器按体半径现算，不在此处固定）
        形体取自用户提供的参考图：竖直长八面体核心 + 顶部双角 + 头冠 + 肩甲 + 前伸抓握臂 + 多指前勾爪 + 下摆刺
        */
        //顶部双角的数量
        inline constexpr int elite_horn_count = 2;
        //头冠尖刺的数量（1 根主刺居中，其余为副刺）
        inline constexpr int elite_crown_spike_count = 3;
        //每侧主爪指的数量（另有一根对生拇指，不计入本数）
        inline constexpr int elite_claw_count = 3;
        //核心下方下摆尖刺的数量
        inline constexpr int elite_skirt_spike_count = 7;
        //核心表面斜向能量条的数量
        inline constexpr int elite_core_band_count = 2;

        //首领核心赤道半径 ÷ 体半径（收窄以显瘦长，与精英同语汇但更厚重）
        inline constexpr float boss_core_radius_scale = 0.62f;
        //首领核心上下尖端距离 ÷ 赤道半径
        inline constexpr float boss_core_elongation = 1.30f;
        //首领三层嵌套核心的内层收缩比例（逐层乘该值）
        inline constexpr float boss_core_layer_scale = 0.62f;
        //首领外环晶棱数量（自核心向外斜伸的长棱）
        inline constexpr int boss_lattice_count = 6;
        //首领悬浮环带数量
        inline constexpr int boss_halo_count = 3;
        //首领悬浮环带半径 ÷ 体半径
        inline constexpr float boss_halo_radius_scale = 1.32f;
        //首领双角数量
        inline constexpr int boss_horn_count = 2;

        //掉落物呈现：菱形八面体赤道半径 ÷ 掉落半径
        inline constexpr float drop_octa_radius_scale = 1.30f;
        //掉落物菱形纵长比（大于 1 即竖直拉长，读作"晶粒"）
        inline constexpr float drop_octa_height_scale = 1.60f;
        //掉落物上下浮动幅度（世界单位）
        inline constexpr float drop_float_amp = 4.0f;
        //掉落物上下浮动频率（弧度/秒）
        inline constexpr float drop_float_speed = 2.6f;

        //========================================================================
        // 十四、成长与掉落（玩法参数）
        //    升级所需经验为几何递推：need(level) = 基础值 x 增长系数^(level-1) x 设置系数。
        //    用几何而非线性，是为了让后期升级速度自然放缓，而不必额外写"经验通胀"逻辑；
        //    各倍率另受设置项（经验获取倍率 / 升级所需经验系数）缩放，二者此处不重复表达
        //========================================================================

        //升到 2 级所需经验（level=1 时的需求）
        inline constexpr float xp_need_base = 6.0f;
        //每级经验需求的几何增长系数
        inline constexpr float xp_need_growth = 1.32f;
        //等级上限（防数值与文案溢出）
        inline constexpr int level_cap = 99;

        //掉落物初始抛散速度（像素/秒）
        inline constexpr float drop_spawn_speed = 110.0f;
        //掉落物抛散速度的阻尼系数（每秒衰减比例，越大越快停下）
        inline constexpr float drop_move_damping = 2.4f;
        //掉落物初始抛散半径（像素）：同一次掉落的多颗按该半径均匀铺开
        inline constexpr float drop_scatter_radius = 20.0f;
        //掉落物半径（像素，呈现与拾取判定共用）
        inline constexpr float drop_radius = 5.0f;
        //掉落物存活时长（秒）——超时自动消失，避免战后残渣无限堆积
        inline constexpr float drop_life = 14.0f;
        //掉落物自转角速度（弧度/秒，纯呈现）
        inline constexpr float drop_spin_speed = 2.4f;
        //吸附半径（像素）：进入该范围后掉落物主动朝玩家靠拢
        inline constexpr float drop_attract_radius = 96.0f;
        //吸附速度（像素/秒）
        inline constexpr float drop_attract_speed = 460.0f;

        //小兵掉落数量与单颗经验值
        inline constexpr int normal_drop_count = 1;
        inline constexpr int normal_drop_value = 2;
        //精英掉落数量与单颗经验值
        inline constexpr int elite_drop_count = 4;
        inline constexpr int elite_drop_value = 4;
        //首领掉落数量与单颗经验值
        inline constexpr int boss_drop_count = 12;
        inline constexpr int boss_drop_value = 10;

        //========================================================================
        // 十五、首领 Boss（玩法参数）
        //    首领取"站桩弹幕塔"形态：不移动、接触伤害高、按血量三段切换弹幕模式。
        //    出现周期为难度档位间隔，运行时取设置项（默认值见本组），
        //    故本组只给出"给出场与弹幕"所需的固定数值
        //========================================================================

        //首领出现的难度档位间隔（默认值；运行时以设置项为准）
        inline constexpr int boss_wave_interval = 5;
        //首领半径
        inline constexpr float boss_radius = 54.0f;
        //首领生命
        inline constexpr int boss_hp = 3200;
        //首领移动速度（0 为站桩）
        inline constexpr float boss_speed = 0.0f;
        //首领接触伤害
        inline constexpr int boss_contact_damage = 12;
        //首领击杀得分
        inline constexpr int boss_score = 500;
        //首领阶段数（按血量均分）
        inline constexpr int boss_phase_count = 3;
        //首领出场位置与玩家的距离（像素）
        inline constexpr float boss_spawn_distance = 300.0f;
        //首领在场期间普通敌人投放速率的缩放比例（压低杂兵压力，让玩家专注破 Boss）
        inline constexpr float boss_spawn_rate_scale = 0.45f;

        //首领弹幕：半径 / 速度 / 伤害 / 存活时长
        inline constexpr float boss_bullet_radius = 6.0f;
        inline constexpr float boss_bullet_speed = 200.0f;
        inline constexpr int boss_bullet_damage = 5;
        inline constexpr float boss_bullet_life = 6.0f;

        //各阶段弹幕节拍（秒）——阶段越高越密
        inline constexpr float boss_pattern_interval_1 = 1.60f;
        inline constexpr float boss_pattern_interval_2 = 1.30f;
        inline constexpr float boss_pattern_interval_3 = 1.05f;
        //环形弹幕发数（阶段一、三）
        inline constexpr int boss_ring_count = 18;
        //扇形弹幕发数与其张角（度）
        inline constexpr int boss_fan_count = 7;
        inline constexpr float boss_fan_spread_deg = 52.0f;
        //螺旋弹幕每拍的角度偏移（度）——每拍在上一拍基础上再转该角度，形成螺旋
        inline constexpr float boss_spiral_step_deg = 17.0f;
        //双重螺旋中第二环相对第一环的角度偏移（度）
        inline constexpr float boss_double_ring_offset_deg = 11.0f;

        //========================================================================
        // 十六、扩展玩法（新敌人 / 精英词缀 / 连击 / 建模精度 / 界面辅助）
        //    本组由"全维度升级"版次引入：
        //    <1>两类新杂兵（射手 / 自爆兵）的数值与其投放权重
        //    <2>精英词缀的数值（迅捷 / 护盾 / 狂暴）
        //    <3>连击窗口与得分加成
        //    <4>建模精度档位表（由设置项 render.model_detail 取用）
        //    <5>边缘警示与小地图的设计单位尺寸
        //========================================================================

        //---------- 射手（远距离拉开身位并发射瞄准弹）----------
        //射手半径
        inline constexpr float ranged_radius = 11.0f;
        //射手生命
        inline constexpr int ranged_hp = 18;
        //射手移动速度（慢于小兵，靠弹幕而非冲撞施压）
        inline constexpr float ranged_speed = 46.0f;
        //射手接触伤害（很低：射手不以身体接触为主要威胁）
        inline constexpr int ranged_contact_damage = 2;
        //射手击杀得分
        inline constexpr int ranged_score = 25;
        //射手开火间隔（秒）
        inline constexpr float ranged_fire_interval = 2.4f;
        //射手维持的作战距离：小于该值则后退，大于该值则前进（形成"吊射"站位）
        inline constexpr float ranged_keep_distance = 250.0f;
        //射手作战距离的容差带（带宽内驻停不移动，避免前进/后退在临界点上抖动）
        inline constexpr float ranged_keep_band = 40.0f;
        //射手弹（瞄准玩家单发）
        inline constexpr float ranged_bullet_radius = 5.0f;
        inline constexpr float ranged_bullet_speed = 250.0f;
        //伤害刻意低于精英弹（单个射手每 2.4 秒才一发，但射手中期数量可观）
        inline constexpr int ranged_bullet_damage = 3;
        inline constexpr float ranged_bullet_life = 4.0f;

        //---------- 自爆兵（高速冲撞，接触即爆）----------
        //自爆兵半径
        inline constexpr float bomber_radius = 13.0f;
        //自爆兵生命（脆：以速度换生存）
        inline constexpr int bomber_hp = 26;
        //自爆兵速度（快于小兵，逼玩家优先处理，但不过快到"贴脸来不及反应"）
        inline constexpr float bomber_speed = 120.0f;
        //自爆兵击杀得分
        inline constexpr int bomber_score = 20;
        /*
        自爆兵爆裂伤害（接触玩家时结算；只走战斗系统的单一伤害口径）
        刻意低于"小兵接触伤害的数倍"而非数十点：自爆兵成群冲上来时，
        单只爆裂伤害过高会让玩家被瞬间秒杀，压测中的重开次数暴涨、同屏规模反而下降
        */
        inline constexpr int bomber_blast_damage = 8;
        //自爆兵爆裂半径（世界单位，仅用于表现层的冲击环尺寸）
        inline constexpr float bomber_blast_radius = 96.0f;
        //自爆兵爆裂的相机震动强度（屏幕像素）
        inline constexpr float bomber_blast_shake = 14.0f;
        //自爆兵外壳的纵长比（大于 1 即竖直拉长的尖弹形体）
        inline constexpr float bomber_body_elongation = 1.35f;

        //---------- 杂兵投放权重（百分比，仅在"非精英"投放时掷骰）----------
        /*
        两项权重刻意压低（合计 18%）：新敌人是为"打法变化"服务的，
        若占比过高，小兵密度与精英数量会同步被稀释，同屏规模与压测基线都会下滑
        */
        //射手占比
        inline constexpr int spawn_ranged_percent = 12;
        //自爆兵占比（与射手互斥，掷骰顺序为 先射手、再自爆兵、否则小兵）
        inline constexpr int spawn_bomber_percent = 6;

        //---------- 精英词缀 ----------
        //精英带词缀的概率（0~1）
        inline constexpr float elite_affix_chance = 0.55f;
        //"迅捷"词缀的速度倍率
        inline constexpr float affix_swift_speed_mul = 1.45f;
        //"护盾"词缀的受伤缩放（越小越硬）
        inline constexpr float affix_shield_damage_scale = 0.55f;
        //"狂暴"词缀的接触伤害倍率
        inline constexpr float affix_rage_damage_mul = 1.8f;
        //"狂暴"词缀的弹幕追加发数
        inline constexpr int affix_rage_extra_bullet = 4;

        //---------- 连击 ----------
        //连击窗口（秒）：超过该时长无击杀则连击清零
        inline constexpr float combo_window = 2.6f;
        //每层连击的得分加成比例（得分倍率 = 1 + 层数 x 本值）
        inline constexpr float combo_bonus_per = 0.06f;
        //计入加成的连击层数上限（防止长连把得分推到失真的量级）
        inline constexpr int combo_bonus_cap = 24;

        //---------- 建模精度档位（下标 = 设置项 render.model_detail 的取值）----------
        //档位数量
        inline constexpr int model_detail_levels = 3;
        //小兵球体的环数（按档位）
        inline constexpr int mob_sphere_rings_by_detail[model_detail_levels] = { 8, 12, 16 };
        //小兵球体的分段数（按档位）
        inline constexpr int mob_sphere_slices_by_detail[model_detail_levels] = { 10, 16, 24 };
        //小兵包裹条带数量（按档位）
        inline constexpr int mob_band_count_by_detail[model_detail_levels] = { 2, 4, 5 };
        //单条包裹条带的段数（按档位）
        inline constexpr int mob_band_segment_by_detail[model_detail_levels] = { 2, 4, 6 };
        //核心棱线高光生效的最低档位（达到该档位才画棱线，低档省下这批图元）
        inline constexpr int core_edge_min_detail = 1;
        //核心棱线浮出表面的比例（避免与棱锥面共面而深度抖动）
        inline constexpr float core_edge_lift = 1.03f;
        //小兵内核八面体的赤道半径 ÷ 球半径
        inline constexpr float mob_core_radius_scale = 0.46f;
        //小兵内核八面体的绕竖直轴自转角速度（弧度/秒）
        inline constexpr float mob_core_spin_speed = 1.15f;

        //---------- 边缘警示（取消地面边界线后的弱提示，设计单位）----------
        //距地图边界的警示起始距离：进入该范围后屏幕对应边出现渐变提示
        inline constexpr float edge_alert_margin = 280.0f;
        //警示渐变带的最大厚度（设计单位）
        inline constexpr float edge_alert_thickness = 30.0f;

        //---------- 小地图（HUD 右下角，设计单位）----------
        //小地图宽
        inline constexpr float minimap_width = 188.0f;
        //小地图高（与地图半宽半高成比例：地图为 5:2.8125 的扁矩形，此处取近似）
        inline constexpr float minimap_height = 106.0f;
        //小地图距屏幕右下角的边距
        inline constexpr float minimap_margin = 18.0f;
        //小地图上敌人标记的半边长
        inline constexpr float minimap_blip_size = 2.2f;
}

#endif
