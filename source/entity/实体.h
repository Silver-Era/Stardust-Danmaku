#ifndef 星屑弹幕_实体_H
#define 星屑弹幕_实体_H

#include "../foundation/前置头文件包含.h"
#include "../foundation/公共类型.h"
#include "../foundation/常量表.h"
#include "../foundation/设置数据.h"
#include "成长.h"
//获取数值池
#include "Engine/EngineFoundation/src/detail/class/Number_Pool/数值池.h"

/*
实体
定义玩家、敌人、投射物三类实体，并以引擎对象池承载敌人与投射物

设计要点：
<1>敌人、投射物、掉落物仅作为普通数据结构存入引擎对象池，
   实体编号由 Entity_Store 自持的 Number_Pool 分配并写入对象
<2>编号 0 保留为非法哨兵，故 id_pool 起点设为 1；
   对象池 clear() 不回收编号，重开一局改为逐个 unload 并回收编号
<3>容器稳定性：unload 不擦除 vector 元素（仅置无效 + 回收索引槽），
   但 build 可能 push_back 触发扩容使既有迭代器/引用失效，
   故本模块统一"先按索引遍历、收集待卸载编号，遍历结束后再统一卸载"
<4>坐标原点即地图中心：地图放大后仍以 (0,0) 为中心、四边对称，
   故钳制与回收条件一律写"绝对值超过地图半宽/半高"，与相机无需再互相换算
*/

namespace Stardust_Barrage
{
        //========================================================================
        // 一、实体定义
        //========================================================================

        //玩家（不可入池，全场唯一）
        struct player
        {
                //位置（地图中心为原点，玩家自地图中心开局）
                vec2 pos{ 0.0f, 0.0f };
                //半径
                float radius = setting::player_radius;
                //当前生命（默认取设置值，故重开一局时按当时的生命上限重置）
                int hp = config::get().combat.player_hp;
                //生命上限
                int max_hp = config::get().combat.player_hp;
                //受击无敌剩余时间（秒）
                float invuln = 0.0f;
                //武器冷却剩余时间（秒）
                float fire_timer = 0.0f;
                //瞄准方向（单位向量，无目标时保持上一次朝向）
                vec2 aim{ 1.0f, 0.0f };
                //局内属性修饰（升级卡累加；基础值仍取设置，二者分离）
                player_stats stats{};
                //等级与经验
                progression prog{};
                //存活标记
                bool alive = true;
        };

        //敌人
        struct enemy
        {
                //实体编号（对象池定位键）
                uint64_t id = 0;
                //位置
                vec2 pos{};
                //速度方向与大小（像素/秒，每帧朝向玩家重算方向、大小保持不变）
                vec2 vel{};
                //移动速度标量（像素/秒）
                float speed = setting::normal_speed_min;
                //半径
                float radius = setting::normal_radius;
                //当前生命
                int hp = setting::normal_hp;
                //生命上限（Boss 血条与阶段划分据此按比例计算）
                int max_hp = setting::normal_hp;
                //接触伤害
                int contact_damage = setting::normal_contact_damage;
                //类型
                enemy_kind kind = enemy_kind::normal;
                //精英词缀（仅精英使用；0 号即无词缀）
                elite_affix affix = elite_affix::none;
                //精英弹幕冷却剩余时间（秒，仅精英使用）
                float fire_timer = setting::elite_fire_interval;
                //首领阶段号（0 起，仅首领使用；数值数据，阶段推进规则在 Boss 系统）
                int phase = 0;
                //首领弹幕节拍剩余时间（秒，仅首领使用）
                float pattern_timer = 0.0f;
                //首领弹幕螺旋累积角（弧度，仅首领使用；纯弹道参数，非规则）
                float spiral_angle = 0.0f;
                //受击闪白剩余时间（秒，纯表现）
                float flash = 0.0f;
        };

        //投射物
        struct projectile
        {
                //实体编号（对象池定位键）
                uint64_t id = 0;
                //位置
                vec2 pos{};
                //速度（像素/秒）
                vec2 vel{};
                //半径
                float radius = setting::weapon_bullet_radius;
                //伤害（生成时由调用方按设置值填入）
                int damage = 0;
                //剩余存活时间（秒）
                float life = 1.0f;
                //归属方
                bullet_owner owner = bullet_owner::player;
                //剩余穿透次数（可额外命中的敌人数；0 表示命中即消耗）
                int pierce = 0;
                //本发是否暴击（生成时掷定，表现层据此放大伤害数字）
                bool crit = false;
                //已命中过的敌人编号（穿透弹不得对同一敌人重复结算）
                uint64_t hit_ids[setting::weapon_hit_cap] = {};
                //已命中记录数
                int hit_num = 0;
        };

        //掉落物（经验拾取物）
        struct drop
        {
                //实体编号（对象池定位键）
                uint64_t id = 0;
                //位置
                vec2 pos{};
                //速度（像素/秒）：出场时向外抛散，进入吸附范围后改为朝玩家
                vec2 vel{};
                //半径
                float radius = setting::drop_radius;
                //经验值
                int value = setting::normal_drop_value;
                //档位（决定呈现尺寸与颜色）
                drop_kind kind = drop_kind::small;
                //剩余存活时间（秒）
                float life = setting::drop_life;
                //自转角（弧度，纯呈现）
                float spin = 0.0f;
        };

        //========================================================================
        // 二、实体库
        //    持有四个容器（玩家 + 敌人池 + 投射物池 + 掉落物池），对外提供生灭与遍历
        //========================================================================

        //实体库
        class Entity_Store
        {
        public:
                //构造
                Entity_Store(void);

                //重开：卸载全部有效对象并复位玩家（不调用 Object_Pool::clear）
                void reset(void);

                //生成敌人：返回对象池分配的编号（affix 仅对精英有意义，其余类型忽略）
                uint64_t spawn_enemy(const vec2& pos, const vec2& vel, enemy_kind kind,
                        elite_affix affix = elite_affix::none);
                //生成投射物：返回对象池分配的编号（pierce 为可额外命中数，crit 为是否暴击）
                uint64_t spawn_projectile(const vec2& pos, const vec2& vel, float radius,
                        int damage, float life, bullet_owner owner, int pierce = 0,
                        bool crit = false);
                //生成掉落物：返回对象池分配的编号
                uint64_t spawn_drop(const vec2& pos, const vec2& vel, int value, drop_kind kind);

                //卸载敌人（编号不存在时安全忽略）
                void unload_enemy(uint64_t id);
                //卸载投射物
                void unload_projectile(uint64_t id);
                //卸载掉落物
                void unload_drop(uint64_t id);

                //按编号取敌人（不存在返回 nullptr）
                enemy* enemy_at(uint64_t id);
                //按编号取投射物（不存在返回 nullptr）
                projectile* projectile_at(uint64_t id);
                //按编号取掉落物（不存在返回 nullptr）
                drop* drop_at(uint64_t id);

                //敌人容器（只读遍历用；返回对象池当前有效区间的视图）
                std::span<enemy> enemies(void);
                //投射物容器
                std::span<projectile> projectiles(void);
                //掉落物容器
                std::span<drop> drops(void);

                //玩家
                player& hero(void);
                //玩家（只读）
                const player& hero(void) const;

                //运动推进：位移、存活时间衰减、越界回收、掉落物吸附
                void advance(float dt);

                //索敌：返回距 from 最近且在 max_dist 内的敌人方向（未命中返回 false）
                bool nearest_enemy(const vec2& from, float max_dist, vec2& out_dir);

                //有效敌人数量
                int enemy_alive(void) const;
                //有效投射物数量
                int projectile_alive(void) const;
                //有效掉落物数量
                int drop_alive(void) const;

                //是否有首领在场（波次降速与 Boss 血条据此判定）
                bool boss_present(void) const;

        private:
                //实体编号分配器
                SilverEngine::Number_Pool<uint64_t> id_pool;
                //敌人池
                SilverEngine::Object_Pool<enemy> enemy_pool
                {
                        [](enemy& item) -> uint64_t& { return item.id; }
                };
                //投射物池
                SilverEngine::Object_Pool<projectile> projectile_pool
                {
                        [](projectile& item) -> uint64_t& { return item.id; }
                };
                //掉落物池
                SilverEngine::Object_Pool<drop> drop_pool
                {
                        [](drop& item) -> uint64_t& { return item.id; }
                };
                //随机数生成器（引擎层 PCG32，按整数类型取随机数；供精英弹幕起始角扰动使用）
                SilverEngine::Random_Generator<int64_t> rng;
                //玩家
                player hero_data{};
                //有效敌人计数
                int enemy_alive_num = 0;
                //有效投射物计数
                int projectile_alive_num = 0;
                //有效掉落物计数
                int drop_alive_num = 0;
                //在场首领计数（Boss 为站桩单只，正常取值为 0 或 1）
                int boss_alive_num = 0;
        };
}

#endif