#ifndef 星屑弹幕_实体_H
#define 星屑弹幕_实体_H

#include "../foundation/前置头文件包含.h"
#include "../foundation/公共类型.h"
#include "../foundation/常量表.h"
#include "../foundation/设置数据.h"

/*
实体
定义玩家、敌人、投射物三类实体，并以引擎对象池承载敌人与投射物

设计要点：
<1>敌人与投射物派生自 engine::Object —— 引擎 Object_Pool 的模板约束
   （requires std::is_base_of_v<Object, T>），使二者可用 build/unload 复用槽位，
   避免每秒数百次投射物生灭带来的 new/delete 抖动
<2>对象池稳定性陷阱：Object_Pool::clear() 会把 ID 分配器 reset 到 0，
   而 0 是"非法实体 ID"哨兵，故本作**绝不调用 clear()**，
   重开一局改为逐个 unload 全部有效对象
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
                //存活标记
                bool alive = true;
        };

        //敌人
        struct enemy : public engine::Object
        {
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
                //接触伤害
                int contact_damage = setting::normal_contact_damage;
                //类型
                enemy_kind kind = enemy_kind::normal;
                //精英弹幕冷却剩余时间（秒，仅精英使用）
                float fire_timer = setting::elite_fire_interval;
                //受击闪白剩余时间（秒，纯表现）
                float flash = 0.0f;
        };

        //投射物
        struct projectile : public engine::Object
        {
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
        };

        //========================================================================
        // 二、实体库
        //    持有三个容器（玩家 + 敌人池 + 投射物池），对外提供生灭与遍历
        //========================================================================

        //实体库
        class Entity_Store
        {
        public:
                //构造
                Entity_Store(void);

                //重开：卸载全部有效对象并复位玩家（不调用 Object_Pool::clear）
                void reset(void);

                //生成敌人：返回对象池分配的编号
                uint64_t spawn_enemy(const vec2& pos, const vec2& vel, enemy_kind kind);
                //生成投射物：返回对象池分配的编号
                uint64_t spawn_projectile(const vec2& pos, const vec2& vel, float radius,
                        int damage, float life, bullet_owner owner);

                //卸载敌人（编号不存在时安全忽略）
                void unload_enemy(uint64_t id);
                //卸载投射物
                void unload_projectile(uint64_t id);

                //按编号取敌人（不存在返回 nullptr）
                enemy* enemy_at(uint64_t id);
                //按编号取投射物（不存在返回 nullptr）
                projectile* projectile_at(uint64_t id);

                //敌人容器（只读遍历用；不得对其增删排序）
                vector<enemy>& enemies(void);
                //投射物容器
                vector<projectile>& projectiles(void);

                //玩家
                player& hero(void);
                //玩家（只读）
                const player& hero(void) const;

                //运动推进：位移、存活时间衰减、越界回收
                void advance(float dt);

                //索敌：返回距 from 最近且在 max_dist 内的敌人方向（未命中返回 false）
                bool nearest_enemy(const vec2& from, float max_dist, vec2& out_dir);

                //有效敌人数量
                int enemy_alive(void) const;
                //有效投射物数量
                int projectile_alive(void) const;

        private:
                //敌人池
                engine::Object_Pool<enemy> enemy_pool;
                //投射物池
                engine::Object_Pool<projectile> projectile_pool;
                //随机数生成器（引擎层 PCG32，按整数类型取随机数；供精英弹幕起始角扰动使用）
                engine::Random_Generator<int64_t> rng;
                //玩家
                player hero_data{};
                //有效敌人计数
                int enemy_alive_num = 0;
                //有效投射物计数
                int projectile_alive_num = 0;
        };
}

#endif