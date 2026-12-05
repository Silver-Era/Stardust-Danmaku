#include "战斗系统.h"
#include "常量表.h"

/*
战斗系统实现

两类判定：
<1>玩家弹 → 敌人：广相走四叉树区块查询（候选集小），窄相走圆-圆相交
<2>敌人接触 / 敌弹 → 玩家：玩家唯一且敌人数有上限，直接遍历即可，
   不为单点对象再走一次空间查询（无收益且增加分配开销）

伤害结算顺序：先算玩家造成的击杀，再算玩家受到的伤害，
使"同帧内先击杀逼近的敌人"成为玩家的有利判定，手感更合理
*/

using namespace Stardust_Barrage;

namespace
{
        //敌人类型 → 事件载荷字符串（订阅者据此分支）
        const char* kind_name(enemy_kind kind)
        {
                switch (kind)
                {
                case enemy_kind::boss:
                        return "boss";
                case enemy_kind::elite:
                        return "elite";
                case enemy_kind::ranged:
                        return "ranged";
                case enemy_kind::bomber:
                        return "bomber";
                default:
                        return "normal";
                }
        }

        //敌人类型 → 击杀得分
        int kind_score(enemy_kind kind)
        {
                switch (kind)
                {
                case enemy_kind::boss:
                        return setting::boss_score;
                case enemy_kind::elite:
                        return setting::elite_score;
                case enemy_kind::ranged:
                        return setting::ranged_score;
                case enemy_kind::bomber:
                        return setting::bomber_score;
                default:
                        return setting::normal_score;
                }
        }

        //受击伤害_取：护盾词缀按比例削减伤害，其余情况原值返回（下限保底为 1）
        int damage_taken_get(const enemy& target, int raw)
        {
                int value = raw;

                //护盾词缀：按常量表比例削减（"很硬但打得动"）
                if (target.kind == enemy_kind::elite && target.affix == elite_affix::shield)
                        value = static_cast<int>(static_cast<float>(value)
                                * setting::affix_shield_damage_scale);

                //保底 1 点：否则高减伤会把"命中"变成"完全无效"，手感与数值都失真
                if (value < 1)
                        value = 1;

                return value;
        }

        //本发是否已命中过该敌人（穿透弹据此避免对同一敌人重复结算）
        bool projectile_hit_before(const projectile& shot, uint32_t id)
        {
                for (int i = 0; i < shot.hit_num; i++)
                {
                        if (shot.hit_ids[i] == id)
                                return true;
                }
                return false;
        }

        //记录一次命中（容量由 weapon_hit_cap 与穿透上限共同约束，超出即不再记录）
        void projectile_record_hit(projectile& shot, uint32_t id)
        {
                if (shot.hit_num >= setting::weapon_hit_cap)
                        return;

                shot.hit_ids[shot.hit_num] = id;
                shot.hit_num++;
        }
}

//接入事件总线
Combat_System::Combat_System(SilverEngine::Event_Broker& broker)
        : node(broker, "Combat_System", vector<SilverEngine::Event>{}, nullptr)
{
        //纯发送方：不订阅任何事件，仅使用发送通道
}

//结算一帧战斗
void Combat_System::resolve(World& world, Entity_Store& store)
{
        //重置本帧窄相计数
        narrow_test_num = 0;

        //先结算玩家输出
        bullet_to_enemy(world, store);
        //再结算玩家承伤
        harm_to_player(store);
}

//上一帧窄相判定次数
int Combat_System::narrow_tests(void) const
{
        return narrow_test_num;
}

//玩家弹丸 → 敌人
void Combat_System::bullet_to_enemy(World& world, Entity_Store& store)
{
        //投射物容器引用（卸载只置无效，容器结构不变，故可安全按下标遍历）
        std::span<projectile> bullets = store.projectiles();

        for (size_t i = 0; i < bullets.size(); i++)
        {
                projectile& shot = bullets[i];

                //跳过敌弹
                if (shot.owner != bullet_owner::player)
                        continue;

                //广相：查询弹丸周围区块，搜索半径取"弹丸半径 + 最大敌人半径"
                //（首领半径大于精英，须取两者最大值，否则首领边缘命中会被漏检）
                vector<SilverEngine::Tree_Chunk_Data<chunk_entities>> chunks;
                world.query_range(shot.pos,
                        shot.radius + std::max(setting::elite_radius, setting::boss_radius), chunks);

                //本发是否已在本次结算中被消耗（非穿透命中即消耗）
                bool consumed = false;

                for (const SilverEngine::Tree_Chunk_Data<chunk_entities>& chunk : chunks)
                {
                        if (consumed)
                                break;

                        if (chunk.data == nullptr)
                                continue;

                        //区块帧戳非本帧说明是上一帧残留索引，跳过
                        if (chunk.data->stamp != world.frame_stamp())
                                continue;

                        for (uint32_t id : chunk.data->enemies)
                        {
                                if (consumed)
                                        break;

                                enemy* target = store.enemy_at(id);
                                if (target == nullptr)
                                        continue;

                                //已命中过的敌人跳过：穿透弹不得对同一敌人重复结算
                                if (projectile_hit_before(shot, id))
                                        continue;

                                //窄相：圆-圆相交（比较距离平方，免开方）
                                vec2 diff = target->pos - shot.pos;
                                float reach = target->radius + shot.radius;
                                narrow_test_num++;
                                if (diff.length_sq() > reach * reach)
                                        continue;

                                //结算伤害与受击闪白（护盾词缀在此削减实际伤害）
                                int taken = damage_taken_get(*target, shot.damage);
                                target->hp -= taken;
                                target->flash = 0.12f;

                                //记录命中（穿透弹据此跳过同一敌人）
                                projectile_record_hit(shot, id);

                                //发布命中事件（携带命中点与实际伤害，表现层据此生成火花与伤害数字）
                                publish_hit(id, target->kind, taken, target->pos,
                                        vec_normalize(shot.vel), shot.crit);

                                //生命归零：先取撤离所需数据，再回收敌人，最后发布击杀事件并生成掉落
                                if (target->hp <= 0)
                                {
                                        enemy_kind kind = target->kind;
                                        int gain = kind_score(kind);
                                        vec2 death_pos = target->pos;

                                        store.unload_enemy(id);
                                        publish_death(id, kind, gain, death_pos);

                                        //掉落物在死亡点生成：本模块只负责"生成"，吸收由成长系统裁决
                                        spawn_drops(store, kind, death_pos);
                                }

                                //穿透余量：仍有穿透则继续飞行，否则本发消耗
                                if (shot.pierce > 0)
                                        shot.pierce--;
                                else
                                {
                                        store.unload_projectile(shot.id);
                                        consumed = true;
                                }
                        }
                }

                //清空本次查询的区块句柄（shared_ptr，容器清空即释放）
                World::release_chunks(chunks);
        }
}

//敌人接触与敌弹 → 玩家
void Combat_System::harm_to_player(Entity_Store& store)
{
        player& hero = store.hero();

        //玩家已阵亡则不再结算
        if (!hero.alive)
                return;

        //本帧累计承伤（同帧多源命中合并为一次结算）
        int incoming = 0;

        //---------- 敌人接触伤害 ----------
        //自爆兵不以接触伤害计，而是"接触即爆"：先收集编号，遍历结束后统一引爆
        vector<uint64_t> bombers;

        for (enemy& foe : store.enemies())
        {
                //窄相：圆-圆相交
                vec2 diff = foe.pos - hero.pos;
                float reach = foe.radius + hero.radius;
                narrow_test_num++;
                if (diff.length_sq() > reach * reach)
                        continue;

                //自爆兵：记入爆裂名单（伤害在引爆时按爆裂值结算，接触伤害恒为 0）
                if (foe.kind == enemy_kind::bomber)
                        bombers.push_back(foe.id);
                else
                        incoming += foe.contact_damage;
        }

        /*
        自爆兵引爆：伤害入账，随后自毁并走与"被弹丸打死"完全相同的死亡流程
        <1>先收集再卸载：遍历中卸载会使容器引用失效（见 实体.h 的稳定性说明）
        <2>自毁同样计分、同样掉落，故玩家没有"必须用枪打死它才划算"的额外动机
        */
        for (uint64_t id : bombers)
        {
                enemy* unit = store.enemy_at(id);
                if (unit == nullptr)
                        continue;

                incoming += setting::bomber_blast_damage;

                vec2 boom_pos = unit->pos;
                store.unload_enemy(id);
                publish_death(id, enemy_kind::bomber, setting::bomber_score, boom_pos);
                spawn_drops(store, enemy_kind::bomber, boom_pos);
        }

        //---------- 敌弹伤害（命中即消耗） ----------
        vector<uint64_t> consumed;

        for (projectile& shot : store.projectiles())
        {
                if (shot.owner != bullet_owner::enemy)
                        continue;

                vec2 diff = shot.pos - hero.pos;
                float reach = shot.radius + hero.radius;
                narrow_test_num++;
                if (diff.length_sq() > reach * reach)
                        continue;

                incoming += shot.damage;
                consumed.push_back(shot.id);
        }

        //统一卸载本帧撞上玩家的敌弹
        for (uint64_t id : consumed)
                store.unload_projectile(id);

        //无伤害来源则结束
        if (incoming <= 0)
                return;

        //无敌时间内免疫全部伤害
        if (hero.invuln > 0.0f)
                return;

        //扣血并进入无敌
        hero.hp -= incoming;
        hero.invuln = setting::player_invuln_time;

        //生命归零则夹紧并标记阵亡
        if (hero.hp <= 0)
        {
                hero.hp = 0;
                hero.alive = false;
        }

        //发布受击事件
        publish_hurt(hero.hp, hero.max_hp);
}

//发布命中事件
void Combat_System::publish_hit(uint64_t target, enemy_kind kind, int damage, const vec2& pos,
        const vec2& dir, bool crit)
{
        shared_ptr<SilverEngine::Event> evt = node.build_event(event_category_combat, event_tag_hit);

        //引擎 build 内部 new(nothrow)，分配失败返回空指针，必须判空
        if (evt == nullptr)
                return;

        evt->config[event_field_target] = target;
        evt->config[event_field_target_kind] = kind_name(kind);
        evt->config[event_field_damage] = damage;
        evt->config[event_field_crit] = crit ? 1 : 0;
        evt->config[event_field_pos_x] = pos.x;
        evt->config[event_field_pos_y] = pos.y;
        evt->config[event_field_dir_x] = dir.x;
        evt->config[event_field_dir_y] = dir.y;

        node.send(evt);
}

//发布击杀事件
void Combat_System::publish_death(uint64_t target, enemy_kind kind, int score, const vec2& pos)
{
        shared_ptr<SilverEngine::Event> evt = node.build_event(event_category_combat, event_tag_death);
        if (evt == nullptr)
                return;

        evt->config[event_field_target] = target;
        evt->config[event_field_target_kind] = kind_name(kind);
        evt->config[event_field_score] = score;
        evt->config[event_field_pos_x] = pos.x;
        evt->config[event_field_pos_y] = pos.y;

        node.send(evt);
}

//击杀掉落
void Combat_System::spawn_drops(Entity_Store& store, enemy_kind kind, const vec2& pos)
{
        //按类型取掉落数量、单颗经验与档位
        int count = setting::normal_drop_count;
        int value = setting::normal_drop_value;
        drop_kind dk = drop_kind::small;

        if (kind == enemy_kind::elite)
        {
                count = setting::elite_drop_count;
                value = setting::elite_drop_value;
                dk = drop_kind::medium;
        }
        else if (kind == enemy_kind::boss)
        {
                count = setting::boss_drop_count;
                value = setting::boss_drop_value;
                dk = drop_kind::large;
        }

        //同一次掉落的多颗按圆周均匀铺开并向外抛散，避免全部重叠成一颗
        for (int i = 0; i < count; i++)
        {
                float deg = 360.0f * static_cast<float>(i) / static_cast<float>(count);
                float rad = deg * (std::numbers::pi_v<float> / 180.0f);
                vec2 dir{ cos(rad), sin(rad) };

                //位置沿圆周铺开，速度沿同方向抛出（随后由实体层阻尼或吸附接管）
                vec2 drop_pos = pos + dir * setting::drop_scatter_radius;
                vec2 drop_vel = dir * setting::drop_spawn_speed;

                store.spawn_drop(drop_pos, drop_vel, value, dk);
        }
}

//发布玩家受击事件
void Combat_System::publish_hurt(int hp, int max_hp)
{
        shared_ptr<SilverEngine::Event> evt = node.build_event(event_category_combat, event_tag_hurt);
        if (evt == nullptr)
                return;

        evt->config[event_field_hp] = hp;
        evt->config[event_field_max_hp] = max_hp;

        node.send(evt);
}


