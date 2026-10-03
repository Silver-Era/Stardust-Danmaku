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

//接入事件总线
Combat_System::Combat_System(engine::Event_Broker& broker)
        : node(broker, "Combat_System", vector<engine::Event>{}, nullptr)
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
        vector<projectile>& bullets = store.projectiles();

        for (size_t i = 0; i < bullets.size(); i++)
        {
                projectile& shot = bullets[i];

                //跳过已回收槽位与敌弹
                if (!shot.valid() || shot.owner != bullet_owner::player)
                        continue;

                //广相：查询弹丸周围区块，搜索半径取"弹丸半径 + 最大敌人半径"
                //这样任何可能与本弹相交的敌人都不会落在查询范围之外
                vector<shared_ptr<engine::Tree_Chunk_Data<chunk_entities>>> chunks;
                world.query_range(shot.pos, shot.radius + setting::elite_radius, chunks);

                //命中目标编号（0 为非法哨兵，表示尚未命中）
                uint64_t hit_id = 0;

                for (const shared_ptr<engine::Tree_Chunk_Data<chunk_entities>>& chunk : chunks)
                {
                        if (chunk == nullptr || chunk->ptr_data == nullptr)
                                continue;

                        //区块帧戳非本帧说明是上一帧残留索引，跳过
                        if (chunk->ptr_data->stamp != world.frame_stamp())
                                continue;

                        for (uint32_t id : chunk->ptr_data->enemies)
                        {
                                enemy* target = store.enemy_at(id);
                                if (target == nullptr)
                                        continue;

                                //窄相：圆-圆相交（比较距离平方，免开方）
                                vec2 diff = target->pos - shot.pos;
                                float reach = target->radius + shot.radius;
                                narrow_test_num++;
                                if (diff.length_sq() > reach * reach)
                                        continue;

                                hit_id = id;
                                break;
                        }

                        //已命中则无需继续搜索其余区块
                        if (hit_id != 0)
                                break;
                }

                //清空本次查询的区块句柄（shared_ptr，容器清空即释放）
                World::release_chunks(chunks);

                //未命中：弹丸继续飞行
                if (hit_id == 0)
                        continue;

                enemy* target = store.enemy_at(hit_id);
                if (target == nullptr)
                        continue;

                //结算伤害与受击闪白
                target->hp -= shot.damage;
                target->flash = 0.12f;

                //发布命中事件（携带命中点，表现层据此在原地生成火花）
                publish_hit(hit_id, target->kind, shot.damage, target->pos);

                //玩家弹命中即消耗（先取伤害，卸载后不再访问该弹）
                store.unload_projectile(shot.ID());

                //生命归零：先取撤离所需数据，再回收敌人，最后发布击杀事件
                if (target->hp <= 0)
                {
                        enemy_kind kind = target->kind;
                        int gain = (kind == enemy_kind::elite) ? setting::elite_score
                                : setting::normal_score;
                        vec2 death_pos = target->pos;

                        store.unload_enemy(hit_id);
                        publish_death(hit_id, kind, gain, death_pos);
                }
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
        for (enemy& foe : store.enemies())
        {
                if (!foe.valid())
                        continue;

                //窄相：圆-圆相交
                vec2 diff = foe.pos - hero.pos;
                float reach = foe.radius + hero.radius;
                narrow_test_num++;
                if (diff.length_sq() > reach * reach)
                        continue;

                incoming += foe.contact_damage;
        }

        //---------- 敌弹伤害（命中即消耗） ----------
        vector<uint64_t> consumed;

        for (projectile& shot : store.projectiles())
        {
                if (!shot.valid() || shot.owner != bullet_owner::enemy)
                        continue;

                vec2 diff = shot.pos - hero.pos;
                float reach = shot.radius + hero.radius;
                narrow_test_num++;
                if (diff.length_sq() > reach * reach)
                        continue;

                incoming += shot.damage;
                consumed.push_back(shot.ID());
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
void Combat_System::publish_hit(uint64_t target, enemy_kind kind, int damage, const vec2& pos)
{
        shared_ptr<engine::Event> evt = node.build_event(event_category_combat, event_tag_hit);

        //引擎 build 内部 new(nothrow)，分配失败返回空指针，必须判空
        if (evt == nullptr)
                return;

        evt->config["target"] = target;
        evt->config["target_kind"] = (kind == enemy_kind::elite) ? "elite" : "normal";
        evt->config["damage"] = damage;
        evt->config["pos_x"] = pos.x;
        evt->config["pos_y"] = pos.y;

        node.send(evt);
}

//发布击杀事件
void Combat_System::publish_death(uint64_t target, enemy_kind kind, int score, const vec2& pos)
{
        shared_ptr<engine::Event> evt = node.build_event(event_category_combat, event_tag_death);
        if (evt == nullptr)
                return;

        evt->config["target"] = target;
        evt->config["target_kind"] = (kind == enemy_kind::elite) ? "elite" : "normal";
        evt->config["score"] = score;
        evt->config["pos_x"] = pos.x;
        evt->config["pos_y"] = pos.y;

        node.send(evt);
}

//发布玩家受击事件
void Combat_System::publish_hurt(int hp, int max_hp)
{
        shared_ptr<engine::Event> evt = node.build_event(event_category_combat, event_tag_hurt);
        if (evt == nullptr)
                return;

        evt->config["hp"] = hp;
        evt->config["max_hp"] = max_hp;

        node.send(evt);
}