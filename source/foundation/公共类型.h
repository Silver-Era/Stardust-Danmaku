#ifndef 星屑弹幕_公共类型_H
#define 星屑弹幕_公共类型_H

#include "前置头文件包含.h"

/*
公共类型
统一约定业务层各模块之间的数据交换格式

要点：
<1>坐标类型复用引擎层 engine::Point2 / engine::Rect2，不另行自建
<2>业务自身的浮点向量 vec2 自建（引擎坐标类型无算术运算符）
<3>四叉树载荷类型 chunk_entities 为"帧戳 + 实体编号集合"，帧戳用于惰性清空
<4>命名空间统一为 Stardust_Barrage
*/

namespace Stardust_Barrage
{
        //========================================================================
        // 零、轻量值类型（替代原 raylib 的 Vector2 / Vector3 / Color）
        //    仅承载数据，不含任何图形库语义；渲染层需要时再换算成浮点数组
        //========================================================================

        //二维向量
        struct Vector2
        {
                //横分量
                float x = 0.0f;
                //纵分量
                float y = 0.0f;
        };

        //三维向量
        struct Vector3
        {
                //横分量
                float x = 0.0f;
                //纵分量
                float y = 0.0f;
                //纵轴分量（渲染层中为高度轴）
                float z = 0.0f;
        };

        //颜色（8 位通道，语义与旧呈现层一致）
        struct Color
        {
                //红通道
                unsigned char r = 0;
                //绿通道
                unsigned char g = 0;
                //蓝通道
                unsigned char b = 0;
                //不透明度
                unsigned char a = 255;
        };

        //颜色转为渲染层用的浮点四元组（各分量归一化到 0..1）
        inline void color_to_rgba(const Color& color, float out[4])
        {
                out[0] = static_cast<float>(color.r) / 255.0f;
                out[1] = static_cast<float>(color.g) / 255.0f;
                out[2] = static_cast<float>(color.b) / 255.0f;
                out[3] = static_cast<float>(color.a) / 255.0f;
        }

        //颜色按比例淡出（乘性缩放 RGB，A 通道按比例保留）
        inline Color color_fade(const Color& base, float t)
        {
                if (t < 0.0f)
                        t = 0.0f;
                if (t > 1.0f)
                        t = 1.0f;
                return Color{
                        static_cast<unsigned char>(base.r * t),
                        static_cast<unsigned char>(base.g * t),
                        static_cast<unsigned char>(base.b * t),
                        static_cast<unsigned char>(base.a * t) };
        }

        //========================================================================
        // 一、坐标别名（复用引擎层模板）
        //    引擎四叉树的查询接口统一收 64 位坐标（Point2l / Rect2l），
        //    32 位别名保留给自检等仍按 int 处理的场合
        //========================================================================

        //引擎 32 位整数坐标
        using coord_int = engine::Point2i;
        //引擎 32 位整数矩形
        using coord_range = engine::Rect2i;
        //引擎 64 位整数坐标（四叉树查询用）
        using coord_l = engine::Point2l;
        //引擎 64 位整数矩形（四叉树范围查询用）
        using coord_range_l = engine::Rect2l;

        //========================================================================
        // 二、业务浮点向量
        //    引擎坐标类型仅有相等比较，无加减乘除，故自建轻量向量
        //========================================================================

        //二维浮点向量
        struct vec2
        {
                //横分量
                float x = 0.0f;
                //纵分量
                float y = 0.0f;

                //加法
                vec2 operator+(const vec2& other) const
                {
                        return { x + other.x, y + other.y };
                }
                //减法
                vec2 operator-(const vec2& other) const
                {
                        return { x - other.x, y - other.y };
                }
                //数乘
                vec2 operator*(float scale) const
                {
                        return { x * scale, y * scale };
                }
                //累加
                vec2& operator+=(const vec2& other)
                {
                        x += other.x;
                        y += other.y;
                        return *this;
                }
                //长度平方（避免开方，用于比较）
                float length_sq(void) const
                {
                        return x * x + y * y;
                }
                //长度
                float length(void) const
                {
                        return sqrt(x * x + y * y);
                }
        };

        //向量归一化（零向量返回零向量）
        inline vec2 vec_normalize(const vec2& v)
        {
                float len = v.length();
                if (len <= 1e-6f)
                        return { 0.0f, 0.0f };
                return { v.x / len, v.y / len };
        }

        //转为引擎 32 位整数坐标（四舍五入）
        inline coord_int vec_to_coord(const vec2& v)
        {
                return engine::point_to_int(engine::Point2d{ static_cast<double>(v.x),
                        static_cast<double>(v.y) });
        }

        //转为引擎 64 位整数坐标（四舍五入，供四叉树查询使用）
        inline coord_l vec_to_coord_l(const vec2& v)
        {
                return engine::point_to_l(engine::Point2d{ static_cast<double>(v.x),
                        static_cast<double>(v.y) });
        }

        //========================================================================
        // 三、四叉树载荷
        //    每个区块（chunk）携带本帧落入其中的实体编号
        //    stamp 为帧戳：读到非本帧的区块即视为过期数据，直接忽略；
        //    写入时若帧戳不符则先清空再写入——以此实现"无需全局清空的逐帧重建"
        //========================================================================

        //区块实体载荷
        struct chunk_entities
        {
                //本区块数据所属帧
                uint32_t stamp = 0;
                //落入本区块的敌人编号（对象池 ID）
                vector<uint32_t> enemies;
                //落入本区块的投射物编号（对象池 ID）
                vector<uint32_t> projectiles;
        };

        //========================================================================
        // 四、业务枚举
        //========================================================================

        //投射物归属方
        enum class bullet_owner
        {
                //玩家发射
                player,
                //敌人发射
                enemy
        };

        //敌人类型
        enum class enemy_kind
        {
                //小兵（冲撞型，以数量压制）
                normal,
                //精英（周期释放环形弹幕）
                elite,
                //首领（三阶段弹幕，见 Boss 系统）
                boss,
                //射手（维持距离并发射瞄准弹）
                ranged,
                //自爆兵（高速冲撞玩家，接触即爆）
                bomber
        };

        //精英词缀（仅精英使用；决定其额外特性与描边颜色）
        enum class elite_affix
        {
                //无词缀
                none,
                //迅捷：移动速度提升
                swift,
                //护盾：受到的伤害按比例削减
                shield,
                //狂暴：接触伤害提升且弹幕更密
                rage
        };

        //掉落物档位（按掉落来源分档，决定经验值基档与呈现尺寸）
        enum class drop_kind
        {
                //小兵掉落（小经验）
                small,
                //精英掉落（中经验）
                medium,
                //首领掉落（大经验）
                large
        };

        //游戏阶段
        enum class game_state
        {
                //主菜单
                menu,
                //游玩中
                playing,
                //已结束
                over
        };

        //========================================================================
        // 五、事件协议常量
        //    事件以 category + tag 定位，载荷置于 Event::config（json）
        //========================================================================

        //事件大类
        inline constexpr const char* event_category_combat = "Combat";
        //成长事件大类（升级、拾取）
        inline constexpr const char* event_category_progression = "Progression";
        //配置事件大类（引擎 Config_Loader 固定在 "Config" 下派发）
        inline constexpr const char* event_category_config = "Config";

        //命中事件标签（载荷：damage / target / target_kind）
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
}

#endif