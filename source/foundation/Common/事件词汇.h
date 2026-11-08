#ifndef 星屑弹幕_事件词汇_H
#define 星屑弹幕_事件词汇_H

#include "../前置头文件包含.h"

/*
事件词汇表
游戏层事件以 category + tag 定位，载荷置于 Event::config（json）；
本表集中事件类别、标签与载荷字段名，与引擎层事件常量表同构。
*/

namespace Stardust_Barrage
{
        //========================================================================
        // 一、事件类别
        //========================================================================

        //战斗事件大类
        inline constexpr const char* event_category_combat = "Combat";
        //成长事件大类（升级、拾取）
        inline constexpr const char* event_category_progression = "Progression";
        //配置事件大类（引擎 Config_Loader 固定在 "Config" 下派发）
        inline constexpr const char* event_category_config = "Config";
        //可信根目录事件大类（引擎配置加载器约定）
        inline constexpr const char* event_category_believed_root = "Believed_Root";

        //========================================================================
        // 二、事件标签
        //========================================================================

        //命中事件标签（载荷：damage / target / target_kind / crit / pos_x / pos_y / dir_x / dir_y）
        inline constexpr const char* event_tag_hit = "Hit";
        //死亡事件标签（载荷：target / target_kind / score / pos_x / pos_y）
        inline constexpr const char* event_tag_death = "Death";
        //波次事件标签（载荷：wave / rate）
        inline constexpr const char* event_tag_wave = "Wave";
        //玩家受击事件标签（载荷：hp / max_hp）
        inline constexpr const char* event_tag_hurt = "Hurt";
        //玩家出膛事件标签（载荷：pos_x / pos_y / aim_x / aim_y；表现层据此生成枪口迸发）
        inline constexpr const char* event_tag_fire = "Fire";

        //升级事件标签（载荷：level / level_up_total；表现层据此放升级光环）
        inline constexpr const char* event_tag_level_up = "LevelUp";
        //拾取事件标签（载荷：xp / total；保留给后续表现扩展）
        inline constexpr const char* event_tag_pickup = "Pickup";
        //首领出场事件标签（载荷：hp / max_hp；表现层据此做出场冲击）
        inline constexpr const char* event_tag_boss_spawn = "BossSpawn";
        //首领阶段切换事件标签（载荷：phase / hp_ratio；表现层据此做阶段扩散环）
        inline constexpr const char* event_tag_boss_phase = "BossPhase";

        //配置装载事件标签（载荷：即配置文件 JSON 本体）
        inline constexpr const char* event_tag_load = "Load";

        //========================================================================
        // 三、载荷字段名
        //========================================================================

        //可信根目录索引路径（载荷）
        inline constexpr const char* event_field_route = "route";
        //可信根目录配置路径（载荷）
        inline constexpr const char* event_field_config = "config";

        //伤害值
        inline constexpr const char* event_field_damage = "damage";
        //目标序号
        inline constexpr const char* event_field_target = "target";
        //目标种类
        inline constexpr const char* event_field_target_kind = "target_kind";
        //得分
        inline constexpr const char* event_field_score = "score";
        //世界横坐标
        inline constexpr const char* event_field_pos_x = "pos_x";
        //世界纵坐标
        inline constexpr const char* event_field_pos_y = "pos_y";
        //方向横分量
        inline constexpr const char* event_field_dir_x = "dir_x";
        //方向纵分量
        inline constexpr const char* event_field_dir_y = "dir_y";
        //暴击标记
        inline constexpr const char* event_field_crit = "crit";
        //当前生命
        inline constexpr const char* event_field_hp = "hp";
        //生命上限
        inline constexpr const char* event_field_max_hp = "max_hp";
        //波次
        inline constexpr const char* event_field_wave = "wave";
        //刷怪速率
        inline constexpr const char* event_field_rate = "rate";
        //首领阶段
        inline constexpr const char* event_field_phase = "phase";
        //首领生命比例
        inline constexpr const char* event_field_hp_ratio = "hp_ratio";
        //等级
        inline constexpr const char* event_field_level = "level";
        //累计升级次数
        inline constexpr const char* event_field_level_up_total = "level_up_total";
        //本次经验
        inline constexpr const char* event_field_xp = "xp";
        //累计经验
        inline constexpr const char* event_field_total = "total";
        //瞄准横分量
        inline constexpr const char* event_field_aim_x = "aim_x";
        //瞄准纵分量
        inline constexpr const char* event_field_aim_y = "aim_y";
}

#endif
