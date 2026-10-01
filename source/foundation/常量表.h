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
        inline constexpr float river_half_width = 150.0f;
        inline constexpr float river_half_width_swing = 55.0f;
        //河岸浅滩在河面之外的额外宽度
        inline constexpr float river_bank_extra = 46.0f;
        //出生点附近允许的河道中心线最大偏移：
        //相位若随机得更远，河道就整条绕到地图边角，开局视野里一滴水都看不到，
        //故生成时据此做拒绝采样（只影响开局观感，不参与任何玩法判定）
        inline constexpr float river_birth_offset_limit = 420.0f;

        //草皮色斑数量与半径范围（世界单位）
        inline constexpr int ground_patch_count = 96;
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
        //    玩家为高细分的圆角立方体：每面 subdiv² 个网格格、每格两个三角形，
        //    故三角形总数为 6 × subdiv² × 2，细分越高圆角越平滑、顶点开销同步上升。
        //    敌人几何的比例系数（角长 / 臂长 / 爪长 / 刺长等）由渲染器按体半径现算，
        //    因其随实体类型与尺寸变化，不属于"固定数值"，故不进本组；
        //    精英形体依据用户提供的参考图：菱形核心 + 顶部双角 + 头冠 + 肩甲
        //    + 分段棱锥臂 + 弯钩爪 + 下摆刺
        //========================================================================

        //玩家立方体每面细分格数（取 6 时为每面 72 个三角形、合计 432 个）
        inline constexpr int hero_cube_subdiv = 6;
        //玩家立方体的圆角指数：越大越接近纯立方体，越小越接近球（2 即为球）
        inline constexpr float hero_cube_round_power = 6.0f;
        //玩家立方体半边长 ÷ 玩家碰撞半径
        inline constexpr float hero_cube_half_size = 1.15f;
        //玩家立方体绕竖直轴的自转角速度（弧度/秒）
        inline constexpr float hero_cube_spin_speed = 0.55f;
        //玩家立方体的呼吸缩放幅度（缩放系数在 1±该值之间脉动）
        inline constexpr float hero_cube_breathe = 0.045f;
        //玩家立方体表面花纹的内缩比例档数（含最外档的棱线高光，故为 3）
        inline constexpr int hero_cube_pattern_ring = 3;
        /*
        花纹各档的内缩比例（沿面的参数空间，1 为贴边、0 为面心）
        <1>最外档贴近棱边，绘制时改用近白色，充作十二根棱的高光——
           金属块最典型的光学特征就在棱上，这一档同时顶替原先"外发光球壳"承担的发光轮廓职责
        <2>内侧两档为回字纹本体、面心另有菱形，配色较外档略暗，避免整块过曝成一片白
        <3>最外档取 0.97 而未贴满 1：与棱之间留一道窄缝，高光线才不会与棱本身叠成一条粗边
        */
        inline constexpr float hero_cube_pattern_ratio[hero_cube_pattern_ring] =
                { 0.97f, 0.72f, 0.46f };
        //花纹方框每边的采样段数（每档方框共 4 倍该段数）
        inline constexpr int hero_cube_pattern_segment = 3;
        //花纹浮出表面的比例（避免与三角面共面而深度抖动或被完全遮挡）
        inline constexpr float hero_cube_pattern_lift = 1.006f;

        //小怪球体的环数与分段数（两者相乘决定球面面数）
        inline constexpr int mob_sphere_rings = 8;
        inline constexpr int mob_sphere_slices = 8;
        //小怪球体外包裹条带的数量
        inline constexpr int mob_band_count = 3;
        //单条包裹条带的段数（每段一根细柱，段数越多弧线越平滑）
        inline constexpr int mob_band_segment = 4;
        //包裹条带两端超出球面的比例，形成翘角
        inline constexpr float mob_band_tip_extra = 0.16f;

        /*
        精英各部件数量（比例系数同样由渲染器按体半径现算，不在此处固定）
        形体取自用户提供的参考图：菱形核心 + 顶部双角 + 头冠 + 肩甲 + 分段棱锥臂 + 弯钩爪 + 下摆刺
        */
        //顶部双角的数量
        inline constexpr int elite_horn_count = 2;
        //头冠尖刺的数量（1 根主刺居中，其余为副刺）
        inline constexpr int elite_crown_spike_count = 3;
        //每侧主爪钩的数量（另有一根对生拇指钩，不计入本数）
        inline constexpr int elite_claw_count = 3;
        //核心下方下摆尖刺的数量
        inline constexpr int elite_skirt_spike_count = 7;
        //核心表面斜向能量条的数量
        inline constexpr int elite_core_band_count = 2;
}

#endif