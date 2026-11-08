#pragma once

#include "公共类型.h"

/*
配色总表（自然色调主题）

设计原则：
<1>世界用真实世界的固有色：清透天空蓝、草地绿、水色蓝、沙滩米黄、阳光近白；
   不再整体压一层暖金或暗紫（那只是风格化着色，不是"正常世界的颜色"）
<2>角色用自然高饱和色区分阵营：橙红 / 紫 / 青绿 / 橙黄 / 深红，色相拉开而非统一加热
<3>界面用中性深灰蓝面板 + 白字 + 天蓝强调，避免与画面抢色
<4>发光只用于能量体（弹体 / 内核 / 光晕），普通材质靠固有色与明暗表达

组织：
一、世界（天空 / 雾 / 光照 / 描边）
二、地形（草地 / 河流 / 花朵 / 碎石）
三、玩家
四、敌族与词缀
五、掉落物与投射物
六、HUD
七、卡通暗部色调
八、特效
九、界面（浮点四元组，供 Dear ImGui 与 2D 界面使用）
*/

namespace Stardust_Barrage
{
        namespace palette
        {
                //================================================================
                // 一、世界
                //================================================================

                //晴朗天空（相机清屏色）
                constexpr float sky_color[3] = { 0.62f, 0.76f, 0.90f };
                //远景雾色：与天空同族，略偏白
                constexpr float fog_color[3] = { 0.74f, 0.84f, 0.92f };
                //主方向光：正午阳光，中性白略偏暖（不染金）
                constexpr float sun_color[3] = { 1.00f, 0.98f, 0.94f };
                //补光：天光蓝，从背光侧打来，暗部偏冷而非偏橙
                constexpr float fill_color[3] = { 0.62f, 0.74f, 0.92f };
                //半球环境光：天空冷蓝
                constexpr float ambient_sky[3] = { 0.62f, 0.68f, 0.76f };
                //半球环境光：地面反弹的暖土色
                constexpr float ambient_ground[3] = { 0.40f, 0.38f, 0.32f };
                //卡通描边：中性深灰（不是暖棕）
                constexpr float outline_color[3] = { 0.15f, 0.15f, 0.16f };

                //================================================================
                // 二、地形
                //================================================================

                //草地底色：自然草绿（明度压得更低，抵消受光与色调映射的提亮）
                constexpr Color grass_base{ 74, 114, 58, 255 };
                //草皮色斑：暗档（低洼湿地）
                constexpr Color grass_patch_dark{ 58, 92, 46, 255 };
                //草皮色斑：亮档（向阳坡）
                constexpr Color grass_patch_light{ 94, 134, 72, 255 };
                //草叶三档：由暗到亮
                constexpr Color blade[3] = {
                        { 72, 140, 62, 255 },
                        { 104, 176, 84, 255 },
                        { 138, 206, 108, 255 },
                };
                //花朵三档：粉 / 白 / 黄
                constexpr Color flower[3] = {
                        { 255, 170, 210, 255 },
                        { 250, 248, 240, 255 },
                        { 255, 228, 140, 255 },
                };
                //花心：暖白
                constexpr Color flower_core{ 255, 250, 230, 255 };
                //河岸浅滩：沙滩米黄（压低明度，避免受光后发白）
                constexpr Color river_bank{ 148, 126, 90, 255 };
                //河面：清澈的深蓝（与草地明确区分）
                constexpr Color river{ 34, 92, 132, 255 };
                //河面流动高光：淡蓝白，低 alpha
                constexpr Color river_glow{ 190, 235, 250, 70 };
                //河岸碎石三档：灰褐
                constexpr Color pebble[3] = {
                        { 122, 114, 102, 255 },
                        { 140, 132, 120, 255 },
                        { 158, 150, 138, 255 },
                };

                //================================================================
                // 三、玩家
                //================================================================

                //玩家主体：天蓝（与草地、白粒子都拉开色相，靠颜色而不是亮度被认出来）
                constexpr Color hero_body{ 96, 176, 250, 255 };
                //玩家内核：明亮金（唯一的暖色锚点）
                constexpr Color hero_core{ 255, 168, 48, 255 };
                //瞄准提示：淡金
                constexpr Color hero_aim{ 255, 214, 120, 255 };

                //================================================================
                // 四、敌族与词缀
                //================================================================

                //受击闪白（全兵种共用）
                constexpr Color enemy_flash{ 255, 252, 246, 255 };
                //小兵：珊瑚橙红（加深提纯，抵消色调映射的褪色）
                constexpr Color enemy_normal{ 202, 76, 50, 255 };
                constexpr Color enemy_normal_core{ 255, 196, 132, 255 };
                constexpr Color enemy_normal_band{ 240, 138, 96, 255 };
                //精英：紫罗兰
                constexpr Color enemy_elite{ 128, 72, 168, 255 };
                constexpr Color enemy_elite_core{ 198, 148, 232, 255 };
                constexpr Color enemy_elite_claw{ 214, 174, 240, 255 };
                //射手：青绿
                constexpr Color enemy_ranged{ 58, 152, 112, 255 };
                constexpr Color enemy_ranged_core{ 150, 226, 190, 255 };
                //自爆兵：橙黄
                constexpr Color enemy_bomber{ 216, 122, 40, 255 };
                constexpr Color enemy_bomber_core{ 255, 204, 132, 255 };
                //首领：深红（暗一点才压得住加性光环）
                constexpr Color enemy_boss{ 148, 48, 56, 255 };
                constexpr Color enemy_boss_core{ 255, 118, 88, 255 };
                constexpr Color enemy_boss_edge{ 255, 168, 148, 255 };
                constexpr Color enemy_boss_horn{ 220, 178, 150, 255 };
                //精英词缀环：迅捷（黄）/ 护盾（蓝）/ 狂暴（红）
                constexpr Color affix_swift{ 255, 210, 120, 255 };
                constexpr Color affix_shield{ 140, 200, 255, 255 };
                constexpr Color affix_rage{ 255, 110, 96, 255 };

                //================================================================
                // 五、掉落物与投射物
                //================================================================

                //经验碎片：绿 / 蓝 / 金（越大越暖）
                constexpr Color drop_small{ 130, 225, 150, 255 };
                constexpr Color drop_medium{ 120, 185, 245, 255 };
                constexpr Color drop_large{ 245, 196, 110, 255 };
                //玩家弹：亮黄
                constexpr Color shot_player{ 255, 222, 120, 255 };
                //敌方弹：红橙（危险语义）
                constexpr Color shot_enemy{ 255, 130, 110, 255 };

                //================================================================
                // 六、HUD
                //================================================================

                //面板底：深灰蓝半透明
                constexpr Color hud_panel{ 24, 28, 36, 190 };
                //面板描边：淡蓝灰
                constexpr Color hud_panel_line{ 120, 160, 210, 150 };
                //强调色：天蓝
                constexpr Color hud_accent{ 110, 180, 250, 255 };
                //主文字：近白
                constexpr Color hud_text{ 238, 242, 248, 255 };
                //次文字：灰蓝
                constexpr Color hud_text_dim{ 160, 172, 188, 255 };
                //条槽底
                constexpr Color hud_bar_back{ 12, 16, 22, 220 };
                //条槽描边
                constexpr Color hud_bar_line{ 120, 160, 210, 130 };
                //生命：低（红）/ 高（绿）
                constexpr Color hp_low{ 232, 86, 76, 255 };
                constexpr Color hp_high{ 104, 206, 126, 255 };
                //经验条：蓝
                constexpr Color xp{ 110, 180, 250, 255 };
                //首领血条：深红槽 + 红条 + 亮红描边
                constexpr Color boss_bar_back{ 20, 14, 16, 220 };
                constexpr Color boss_hp{ 214, 72, 72, 255 };
                constexpr Color boss_edge{ 255, 150, 140, 255 };
                //连击数：琥珀（制造正反馈，允许一处暖色）
                constexpr Color combo{ 255, 206, 110, 255 };
                //边界告警：红
                constexpr Color edge_alert{ 235, 72, 64, 255 };

                //小地图
                constexpr Color minimap_back{ 24, 28, 36, 195 };
                constexpr Color minimap_edge{ 120, 160, 210, 150 };
                constexpr Color minimap_foe{ 232, 104, 72, 255 };
                constexpr Color minimap_elite{ 166, 110, 196, 255 };
                constexpr Color minimap_ranged{ 92, 190, 150, 255 };
                constexpr Color minimap_bomber{ 238, 156, 64, 255 };
                constexpr Color minimap_boss{ 214, 72, 72, 255 };
                constexpr Color minimap_drop{ 130, 225, 150, 255 };
                constexpr Color minimap_hero{ 250, 250, 246, 255 };

                //================================================================
                // 七、卡通暗部色调（material_get 的 tint 为 0~1 浮点三元组）
                //================================================================

                //普通材质暗部：冷灰蓝（受天光影响）
                constexpr float tint_body[3] = { 0.30f, 0.32f, 0.38f };
                //能量核心暗部：暖棕
                constexpr float tint_core[3] = { 0.36f, 0.30f, 0.24f };
                //精英暗部：紫灰
                constexpr float tint_elite[3] = { 0.30f, 0.26f, 0.38f };

                //================================================================
                // 八、特效
                //================================================================

                //背景网格线：极淡灰蓝
                constexpr Color fx_grid{ 150, 168, 190, 36 };
                //背景星点：冷白
                constexpr Color fx_star{ 236, 242, 252, 255 };
                //命中火花：暖白
                constexpr Color fx_spark{ 255, 244, 214, 255 };
                //受击红闪：纯红
                constexpr Color fx_flash{ 236, 96, 88, 255 };
                //死亡爆散（与各兵种本色同族、提亮）
                constexpr Color fx_death_normal{ 250, 170, 140, 255 };
                constexpr Color fx_death_elite{ 206, 160, 236, 255 };
                constexpr Color fx_death_ranged{ 170, 236, 200, 255 };
                constexpr Color fx_death_bomber{ 255, 190, 110, 255 };
                constexpr Color fx_death_boss{ 255, 150, 130, 255 };
                //首领出场 / 阶段切换
                constexpr Color fx_boss{ 255, 170, 150, 255 };
                constexpr Color fx_boss_edge{ 255, 206, 190, 255 };
                //拾取闪光：淡绿
                constexpr Color fx_pickup{ 170, 240, 180, 255 };
                //升级光环：白
                constexpr Color fx_level{ 250, 248, 235, 255 };
                //伤害数字：白 / 暴击琥珀
                constexpr Color fx_damage{ 248, 250, 252, 255 };
                constexpr Color fx_damage_crit{ 255, 206, 120, 255 };

                //================================================================
                // 九、界面（浮点四元组）
                //================================================================

                //浮点四元组（与 ImGui / 2D 界面共用）
                struct rgba
                {
                        float r;
                        float g;
                        float b;
                        float a;
                };

                //整屏压暗
                constexpr rgba ui_dim{ 0.06f, 0.08f, 0.12f, 0.58f };
                //窗口底色：深灰蓝
                constexpr rgba ui_window{ 0.10f, 0.12f, 0.16f, 0.97f };
                //标题：近白
                constexpr rgba ui_title{ 0.93f, 0.96f, 1.00f, 1.00f };
                //分组标题 / 副标题：淡蓝
                constexpr rgba ui_group{ 0.70f, 0.83f, 0.96f, 1.00f };
                //正文：近白
                constexpr rgba ui_text{ 0.94f, 0.96f, 0.99f, 1.00f };
                //提示：灰蓝
                constexpr rgba ui_hint{ 0.64f, 0.70f, 0.79f, 1.00f };
                //边框：淡蓝灰
                constexpr rgba ui_border{ 0.45f, 0.55f, 0.68f, 0.58f };
                //控件底 / 悬停 / 激活
                constexpr rgba ui_frame{ 0.17f, 0.21f, 0.26f, 0.92f };
                constexpr rgba ui_frame_hover{ 0.25f, 0.31f, 0.39f, 0.95f };
                constexpr rgba ui_frame_active{ 0.33f, 0.41f, 0.51f, 1.00f };
                //按钮 / 悬停 / 按下
                constexpr rgba ui_button{ 0.21f, 0.27f, 0.35f, 0.95f };
                constexpr rgba ui_button_hover{ 0.37f, 0.52f, 0.70f, 1.00f };
                constexpr rgba ui_button_active{ 0.29f, 0.43f, 0.61f, 1.00f };
                //强调：天蓝
                constexpr rgba ui_accent{ 0.40f, 0.66f, 0.95f, 1.00f };
                //卡片底 / 悬停 / 描边 / 悬停描边
                constexpr rgba ui_card{ 0.13f, 0.16f, 0.21f, 0.92f };
                constexpr rgba ui_card_hover{ 0.19f, 0.24f, 0.31f, 0.95f };
                constexpr rgba ui_card_line{ 0.42f, 0.54f, 0.68f, 1.00f };
                constexpr rgba ui_card_line_hover{ 0.55f, 0.72f, 0.92f, 1.00f };
                //新纪录提示
                constexpr rgba ui_record{ 0.55f, 0.80f, 1.00f, 1.00f };

                //2D 界面（主菜单 / 结算 / 暂停）
                //主菜单渐变三段：夜幕蓝灰
                constexpr Color ui_menu_top{ 22, 27, 36, 255 };
                constexpr Color ui_menu_mid{ 15, 19, 26, 255 };
                constexpr Color ui_menu_bottom{ 10, 12, 17, 255 };
                //整屏遮罩
                constexpr Color ui_mask{ 8, 11, 16, 185 };
                //面板底（深灰蓝）
                constexpr Color ui_panel{ 18, 22, 29, 214 };
                constexpr Color ui_panel_light{ 20, 25, 33, 160 };
                //2D 文字
                constexpr Color ui_title_color{ 235, 242, 252, 255 };
                constexpr Color ui_text_color{ 236, 241, 248, 255 };
                constexpr Color ui_text_dim_color{ 158, 172, 190, 255 };
                constexpr Color ui_accent_color{ 110, 180, 250, 255 };
                constexpr Color ui_shadow_color{ 6, 9, 14, 220 };
        }
}
