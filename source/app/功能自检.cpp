#include "功能自检.h"
#include "公共类型.h"
#include "常量表.h"
#include "设置数据.h"
#include "世界.h"
#include "实体.h"
#include "事件总线.h"
#include "战斗系统.h"
#include "武器.h"
#include "波次系统.h"
#include "Boss系统.h"
#include "成长系统.h"
#include "帧推进.h"
#include "几何体.h"

/*
功能自检实现
每项检查自建系统实例，互不共享状态，可任意顺序执行

检查清单：
<1>world_and_entity   四叉树插入查询 + 对象池生灭 + 重开复位
<2>event_bus          事件接线、三类订阅者按载荷消费
<3>combat             广相 + 窄相命中判定、击杀事件与计分
<4>weapon             索敌朝向、冷却拦截、精英环形弹幕
<5>wave               按速率投放、跨周期难度递增、波次事件
<6>quadtree_query     四叉树查询正确性专项（正查必中 + 反查不越界）
<7>object_pool_reuse  对象池槽位复用专项（ID 复用 + 批量生灭无泄漏）
<8>geometry_check    实体几何专项（竖直八面体网格规模 / 角点位置 / 面退化 / 变换）
<9>drop_pickup       击杀掉落 → 吸附吸收 → 经验入账
<10>progression     升级判定、候选生成与去重、连升累加语义
<11>upgrade_apply   升级卡落地为局内修饰，且不污染设置中的基础值
<12>boss_phase      首领按血量推进阶段、阶段事件发布、boss 击杀与掉落
<13>enemy_kind_ext 射手瞄准投射（方向朝玩家）+ 自爆兵接触爆裂（掉血 / 离场 / 掉落）
<14>elite_affix   精英三词缀：迅捷改速度、狂暴改接触伤害与弹幕发数、护盾减伤（保底 1 点）
<15>combo         连击累加与最高连击、得分加成、窗口超时清零、清零后重新起算
<16>aim_mode      瞄准模式：自动索敌的开关火条件、鼠标自由模式无目标也开火、朝向恒为单位向量

另含 soak::run：无头压测，见文件末尾
*/

using namespace Stardust_Barrage;

namespace
{
        //世界与实体检查
        bool world_and_entity_check(void)
        {
                World world;
                Entity_Store store;

                //进入第 1 帧，使插入数据带本帧帧戳
                world.frame_begin();

                uint64_t enemy_id = store.spawn_enemy({ 100.0f, 100.0f }, { 40.0f, 0.0f },
                        enemy_kind::normal);
                uint64_t shot_id = store.spawn_projectile({ 120.0f, 100.0f }, { 600.0f, 0.0f },
                        4.0f, 10, 0.7f, bullet_owner::player);

                enemy* foe = store.enemy_at(enemy_id);
                projectile* shot = store.projectile_at(shot_id);
                if (foe == nullptr || shot == nullptr)
                        return false;

                world.insert_enemy(static_cast<uint32_t>(enemy_id), foe->pos);
                world.insert_projectile(static_cast<uint32_t>(shot_id), shot->pos);

                store.advance(0.016f);

                //在敌人原处附近查询，应能取回至少一个区块
                vector<shared_ptr<engine::Tree_Chunk_Data<chunk_entities>>> chunks;
                world.query_range({ 100.0f, 100.0f }, 40.0f, chunks);
                bool hit = !chunks.empty();
                World::release_chunks(chunks);

                //重开后对象池应清空且玩家满血
                store.reset();
                bool cleared = (store.enemy_alive() == 0) && (store.projectile_alive() == 0)
                        && (store.hero().hp == config::get().combat.player_hp);

                return hit && cleared;
        }

        //事件总线检查
        bool event_bus_check(void)
        {
                engine::Event_Broker broker;

                //三类订阅者构造即完成订阅登记
                Score_Board score_board(broker);
                Combat_Stats stats(broker);
                Hud_Notice hud(broker);

                //发送方节点：无订阅需求，接入时跳过接收入口注册
                Event_Node combat(broker, "Combat_System", vector<engine::Event>{}, nullptr);

                //精英击杀事件
                shared_ptr<engine::Event> death = combat.build_event(event_category_combat,
                        event_tag_death);
                if (death == nullptr)
                        return false;
                death->config["target_kind"] = "elite";
                death->config["score"] = setting::elite_score;
                bool sent_death = combat.send(death);

                //玩家受击事件
                shared_ptr<engine::Event> hurt = combat.build_event(event_category_combat,
                        event_tag_hurt);
                if (hurt == nullptr)
                        return false;
                hurt->config["hp"] = 84;
                bool sent_hurt = combat.send(hurt);

                //推进提示计时，验证过期淘汰不误删新提示
                hud.advance(0.016f);

                bool score_ok = (score_board.score() == setting::elite_score)
                        && (score_board.elite_killed() == 1)
                        && (score_board.normal_killed() == 0);
                bool stats_ok = (stats.kill_count() == 1) && (stats.hit_count() == 0);
                bool hud_ok = (hud.notices().size() == 2);

                return sent_death && sent_hurt && score_ok && stats_ok && hud_ok;
        }

        //战斗检查
        bool combat_check(void)
        {
                engine::Event_Broker broker;
                Score_Board score_board(broker);
                Combat_Stats stats(broker);
                Combat_System combat(broker);

                World world;
                Entity_Store store;

                //---------- 第 1 帧：一发玩家弹命中满血小兵，应只伤不死 ----------
                world.frame_begin();

                uint64_t enemy_id = store.spawn_enemy({ 400.0f, 360.0f }, { 0.0f, 0.0f },
                        enemy_kind::normal);
                uint64_t shot_id = store.spawn_projectile({ 400.0f, 360.0f }, { 0.0f, 0.0f },
                        4.0f, 10, 1.0f, bullet_owner::player);

                enemy* foe = store.enemy_at(enemy_id);
                projectile* shot = store.projectile_at(shot_id);
                if (foe == nullptr || shot == nullptr)
                        return false;

                world.insert_enemy(static_cast<uint32_t>(enemy_id), foe->pos);
                world.insert_projectile(static_cast<uint32_t>(shot_id), shot->pos);

                combat.resolve(world, store);

                bool hit_ok = (stats.hit_count() == 1) && (stats.damage_dealt() == 10)
                        && (store.enemy_alive() == 1) && (store.projectile_alive() == 0)
                        && (score_board.score() == 0) && (combat.narrow_tests() > 0);

                //---------- 第 2 帧：残血小兵再挨一发，应死亡并计分 ----------
                world.frame_begin();

                enemy* wounded = store.enemy_at(enemy_id);
                if (wounded == nullptr)
                        return false;

                wounded->hp = 5;

                uint64_t killer_id = store.spawn_projectile({ 400.0f, 360.0f }, { 0.0f, 0.0f },
                        4.0f, 10, 1.0f, bullet_owner::player);
                projectile* killer = store.projectile_at(killer_id);
                if (killer == nullptr)
                        return false;

                world.insert_enemy(static_cast<uint32_t>(enemy_id), wounded->pos);
                world.insert_projectile(static_cast<uint32_t>(killer_id), killer->pos);

                combat.resolve(world, store);

                bool death_ok = (store.enemy_alive() == 0)
                        && (score_board.score() == setting::normal_score)
                        && (score_board.normal_killed() == 1)
                        && (stats.kill_count() == 1);

                return hit_ok && death_ok;
        }

        //武器检查
        bool weapon_check(void)
        {
                engine::Event_Broker broker;
                Entity_Store store;
                Weapon_System weapon(broker);

                //玩家（开局位于地图中心 0,0）右侧 300 像素处放一只小兵（射程 420 内）
                uint64_t foe_id = store.spawn_enemy({ 300.0f, 0.0f }, { 0.0f, 0.0f },
                        enemy_kind::normal);
                if (store.enemy_at(foe_id) == nullptr)
                        return false;

                //冷却就绪，应开火且朝向 +X
                store.hero().fire_timer = 0.0f;
                weapon.update(store);

                bool aim_ok = store.hero().aim.x > 0.9f;
                bool fire_ok = (store.projectile_alive() == 1) && (weapon.shot_fired() == 1);

                //冷却未走完，再调用不应产生新弹丸
                weapon.update(store);
                bool cooldown_ok = (store.projectile_alive() == 1) && (weapon.shot_fired() == 1);

                //---------- 精英环形弹幕 ----------
                Entity_Store elite_store;
                uint64_t elite_id = elite_store.spawn_enemy({ 200.0f, 0.0f }, { 0.0f, 0.0f },
                        enemy_kind::elite);
                enemy* elite = elite_store.enemy_at(elite_id);
                if (elite == nullptr)
                        return false;

                //压到冷却临界，推进一帧即触发一轮弹幕
                elite->fire_timer = 0.0f;
                elite_store.advance(0.016f);

                bool barrage_ok = (elite_store.projectile_alive() == setting::elite_fire_count);

                return aim_ok && fire_ok && cooldown_ok && barrage_ok;
        }

        //波次检查
        bool wave_check(void)
        {
                engine::Event_Broker broker;
                Combat_Stats stats(broker);
                Wave_System wave(broker);
                Entity_Store store;

                //以真实帧步长推进（0.5 秒的大步长会因"每次 update 至多投放一只"
                //而失真），推进到 1.5 个难度周期：跨过一整档但不进入第二档
                constexpr float dt = 1.0f / 60.0f;
                int steps = static_cast<int>(setting::spawn_rate_period * 1.5f / dt);
                for (int i = 0; i < steps; i++)
                        wave.update(dt, store);

                //跨过一个完整周期 → 波次 2、速率上浮
                bool wave_ok = (wave.wave() == 2);
                bool rate_ok = (wave.spawn_rate() > config::get().difficulty.spawn_rate_base);

                //本检查中无战斗，敌人只增不减，故投放数与存活数必须严格一致
                bool spawn_ok = (wave.spawned() > 0)
                        && (store.enemy_alive() == wave.spawned())
                        && (store.enemy_alive() <= config::get().difficulty.enemy_cap);

                //波次事件应已被统计订阅者消费
                bool event_ok = (stats.wave() == 2);

                return wave_ok && rate_ok && spawn_ok && event_ok;
        }

        //四叉树查询正确性专项
        bool quadtree_check(void)
        {
                World world;
                Entity_Store store;

                world.frame_begin();

                //在 8x8 网格上布置敌人，间距 96 像素（大于区块边长 64，保证分属不同区块）
                constexpr int grid = 8;
                constexpr float step = 96.0f;
                constexpr float origin = 200.0f;

                vector<pair<uint32_t, vec2>> placed;

                for (int gy = 0; gy < grid; gy++)
                {
                        for (int gx = 0; gx < grid; gx++)
                        {
                                vec2 pos{ origin + static_cast<float>(gx) * step,
                                        origin + static_cast<float>(gy) * step };

                                uint64_t id = store.spawn_enemy(pos, { 0.0f, 0.0f },
                                        enemy_kind::normal);
                                if (id == 0)
                                        return false;

                                world.insert_enemy(static_cast<uint32_t>(id), pos);
                                placed.push_back({ static_cast<uint32_t>(id), pos });
                        }
                }

                //----- 正查：以每个布点为中心做亚像素查询，必须能查回该点自身 -----
                int sample = static_cast<int>(placed.size());
                if (sample > setting::self_test_sample_num)
                        sample = setting::self_test_sample_num;

                for (int i = 0; i < sample; i++)
                {
                        uint32_t want_id = placed[i].first;
                        const vec2& pos = placed[i].second;

                        vector<shared_ptr<engine::Tree_Chunk_Data<chunk_entities>>> chunks;
                        world.query_range(pos, 1.0f, chunks);

                        bool found = false;

                        for (const shared_ptr<engine::Tree_Chunk_Data<chunk_entities>>& chunk : chunks)
                        {
                                if (chunk == nullptr || chunk->ptr_data == nullptr)
                                        continue;

                                //只认本帧区块
                                if (chunk->ptr_data->stamp != world.frame_stamp())
                                        continue;

                                for (uint32_t got : chunk->ptr_data->enemies)
                                {
                                        if (got == want_id)
                                                found = true;
                                }
                        }

                        World::release_chunks(chunks);

                        if (!found)
                                return false;
                }

                //----- 反查：1 像素查询只应返回同区块的邻居，不得带出远处实体 -----
                const vec2& probe = placed.front().second;

                vector<shared_ptr<engine::Tree_Chunk_Data<chunk_entities>>> near_chunks;
                world.query_range(probe, 1.0f, near_chunks);

                //允许的最大偏差：区块边长 + 少量取整余量
                float limit = static_cast<float>(setting::tree_block_size) + 4.0f;

                for (const shared_ptr<engine::Tree_Chunk_Data<chunk_entities>>& chunk : near_chunks)
                {
                        if (chunk == nullptr || chunk->ptr_data == nullptr)
                                continue;

                        if (chunk->ptr_data->stamp != world.frame_stamp())
                                continue;

                        for (uint32_t got : chunk->ptr_data->enemies)
                        {
                                enemy* foe = store.enemy_at(got);
                                if (foe == nullptr)
                                        continue;

                                vec2 diff = foe->pos - probe;
                                if (diff.length() > limit)
                                {
                                        World::release_chunks(near_chunks);
                                        return false;
                                }
                        }
                }

                World::release_chunks(near_chunks);

                //----- 帧戳失效：推进一帧后，未重新插入的区块数据应被判定为过期 -----
                world.frame_begin();

                vector<shared_ptr<engine::Tree_Chunk_Data<chunk_entities>>> stale_chunks;
                world.query_range(probe, 1.0f, stale_chunks);

                bool stale_seen = false;

                for (const shared_ptr<engine::Tree_Chunk_Data<chunk_entities>>& chunk : stale_chunks)
                {
                        if (chunk != nullptr && chunk->ptr_data != nullptr
                                && chunk->ptr_data->stamp != world.frame_stamp())
                                stale_seen = true;
                }

                World::release_chunks(stale_chunks);

                //上一帧写入的区块必须带旧帧戳（这正是"逐帧重建"赖以成立的依据）
                return stale_seen;
        }

        //对象池槽位复用专项
        bool object_pool_reuse_check(void)
        {
                Entity_Store store;

                //三个编号互不相同且非 0（0 是非法哨兵）
                uint64_t a = store.spawn_enemy({ 0.0f, 0.0f }, { 0.0f, 0.0f }, enemy_kind::normal);
                uint64_t b = store.spawn_enemy({ 0.0f, 0.0f }, { 0.0f, 0.0f }, enemy_kind::normal);
                uint64_t c = store.spawn_enemy({ 0.0f, 0.0f }, { 0.0f, 0.0f }, enemy_kind::normal);

                bool distinct = (a != 0) && (b != 0) && (c != 0)
                        && (a != b) && (b != c) && (a != c);
                bool count_ok = (store.enemy_alive() == 3);

                //卸载中间一个：编号立即失效，计数递减
                store.unload_enemy(b);
                bool unload_ok = (store.enemy_at(b) == nullptr) && (store.enemy_alive() == 2);

                //再生成一个：引擎分配器为 LIFO，应复用刚回收的编号
                uint64_t d = store.spawn_enemy({ 0.0f, 0.0f }, { 0.0f, 0.0f }, enemy_kind::normal);
                bool reuse_ok = (d == b) && (store.enemy_at(b) != nullptr)
                        && (store.enemy_alive() == 3);

                //其余编号不受影响
                bool others_ok = (store.enemy_at(a) != nullptr) && (store.enemy_at(c) != nullptr);

                //批量生灭：生成 2000 发弹丸，计数必须精确，重置后必须归零（无泄漏）
                for (int i = 0; i < 2000; i++)
                {
                        store.spawn_projectile({ 0.0f, 0.0f }, { 0.0f, 0.0f }, 4.0f, 10, 1.0f,
                                bullet_owner::player);
                }
                bool grow_ok = (store.projectile_alive() == 2000);

                store.reset();
                bool reset_ok = (store.projectile_alive() == 0) && (store.enemy_alive() == 0);

                //重置后仍能正常生成（验证本作禁用 clear() 而用逐个 unload 的取舍成立）
                uint64_t after_reset = store.spawn_enemy({ 1.0f, 1.0f }, { 0.0f, 0.0f },
                        enemy_kind::normal);
                bool revive_ok = (after_reset != 0) && (store.enemy_at(after_reset) != nullptr);

                return distinct && count_ok && unload_ok && reuse_ok && others_ok
                        && grow_ok && reset_ok && revive_ok;
        }

        //实体几何专项
        bool geometry_check(void)
        {
                constexpr float elongation = setting::hero_octa_height_scale;
                constexpr int face_count = 8;
                constexpr int corner_count = 6;

                octahedron mesh = octahedron_build(elongation);

                //----- 网格规模：8 个三角面、每面 3 个顶点、6 个唯一顶点 -----
                bool size_ok = (mesh.vertices.size() == static_cast<size_t>(face_count) * 3)
                        && (mesh.shades.size() == mesh.vertices.size())
                        && (mesh.corners.size() == corner_count);

                //----- 角点位置：赤道 4 点落在单位圆上、上下尖点落在竖直轴上 -----
                bool corner_ok = (mesh.corners.size() == corner_count);

                for (int i = 0; corner_ok && i < 4; i++)
                {
                        const Vector3& c = mesh.corners[i];
                        float r = sqrtf(c.x * c.x + c.z * c.z);

                        //赤道点半径必须为 1、高度必须为 0
                        if (fabsf(r - 1.0f) > 1e-3f || fabsf(c.y) > 1e-3f)
                                corner_ok = false;
                }

                if (corner_ok)
                {
                        const Vector3& top = mesh.corners[4];
                        const Vector3& bottom = mesh.corners[5];

                        //上尖点在 +y、下尖点在 -y，横坐标均为 0
                        if (fabsf(top.x) > 1e-3f || fabsf(top.z) > 1e-3f
                                || fabsf(top.y - elongation) > 1e-3f)
                                corner_ok = false;

                        if (fabsf(bottom.x) > 1e-3f || fabsf(bottom.z) > 1e-3f
                                || fabsf(bottom.y + elongation) > 1e-3f)
                                corner_ok = false;
                }

                //----- 每个三角面的三顶点都取自 6 个角点、互不相同、且法向非零（不退化成线段） -----
                bool face_ok = (mesh.corners.size() == corner_count);

                for (size_t t = 0; face_ok && t + 2 < mesh.vertices.size(); t += 3)
                {
                        for (int v = 0; v < 3; v++)
                        {
                                const Vector3& a = mesh.vertices[t + v];
                                bool found = false;

                                for (int c = 0; c < corner_count; c++)
                                {
                                        const Vector3& b = mesh.corners[c];
                                        if (fabsf(a.x - b.x) < 1e-4f
                                                && fabsf(a.y - b.y) < 1e-4f
                                                && fabsf(a.z - b.z) < 1e-4f)
                                                found = true;
                                }

                                if (!found)
                                        face_ok = false;
                        }

                        const Vector3& a0 = mesh.vertices[t];
                        const Vector3& a1 = mesh.vertices[t + 1];
                        const Vector3& a2 = mesh.vertices[t + 2];

                        //同一面内出现重复顶点 → 退化成线段或点
                        bool dup = (fabsf(a0.x - a1.x) < 1e-4f && fabsf(a0.y - a1.y) < 1e-4f
                                        && fabsf(a0.z - a1.z) < 1e-4f)
                                || (fabsf(a0.x - a2.x) < 1e-4f && fabsf(a0.y - a2.y) < 1e-4f
                                        && fabsf(a0.z - a2.z) < 1e-4f)
                                || (fabsf(a1.x - a2.x) < 1e-4f && fabsf(a1.y - a2.y) < 1e-4f
                                        && fabsf(a1.z - a2.z) < 1e-4f);
                        if (dup)
                                face_ok = false;

                        //法向为零 → 退化面，绘制期无法定明暗
                        float nx = (a1.y - a0.y) * (a2.z - a0.z) - (a1.z - a0.z) * (a2.y - a0.y);
                        float ny = (a1.z - a0.z) * (a2.x - a0.x) - (a1.x - a0.x) * (a2.z - a0.z);
                        float nz = (a1.x - a0.x) * (a2.y - a0.y) - (a1.y - a0.y) * (a2.x - a0.x);
                        if (sqrtf(nx * nx + ny * ny + nz * nz) < 1e-4f)
                                face_ok = false;
                }

                //----- 局部点变换：零自转、单位缩放时应退化为"按半径缩放后平移" -----
                Vector3 unit{ 0.25f, -0.5f, 0.75f };
                Vector3 origin{ 10.0f, 3.0f, -7.0f };
                Vector3 moved = octahedron_point_transform(unit, origin, 2.0f, 0.0f, 1.0f);
                bool move_ok = (fabsf(moved.x - (origin.x + unit.x * 2.0f)) < 1e-4f)
                        && (fabsf(moved.y - (origin.y + unit.y * 2.0f)) < 1e-4f)
                        && (fabsf(moved.z - (origin.z + unit.z * 2.0f)) < 1e-4f);

                //----- 球面大圆点：零角度应落在第一基轴上 -----
                Vector3 circle = sphere_circle_point_get(Vector3{ 0.0f, 0.0f, 0.0f }, 5.0f,
                        Vector3{ 1.0f, 0.0f, 0.0f }, Vector3{ 0.0f, 0.0f, 1.0f }, 0.0f);
                bool circle_ok = (fabsf(circle.x - 5.0f) < 1e-3f) && (fabsf(circle.y) < 1e-3f)
                        && (fabsf(circle.z) < 1e-3f);

                //----- 非法参数兜底：纵长比小于 1 时应返回空网格，而不是造出垃圾 -----
                bool guard_ok = octahedron_build(0.5f).vertices.empty();

                return size_ok && corner_ok && face_ok && move_ok && circle_ok && guard_ok;
        }

        //掉落拾取检查：击杀 → 掉落物入池 → 吸附吸收 → 经验入账
        bool drop_pickup_check(void)
        {
                engine::Event_Broker broker;
                Progression_System prog(broker);
                Combat_System combat(broker);

                World world;
                Entity_Store store;

                //第 1 帧：残血小兵被玩家弹击杀，战斗系统应在击杀点生成掉落物
                world.frame_begin();

                uint64_t foe_id = store.spawn_enemy({ 60.0f, 0.0f }, { 0.0f, 0.0f },
                        enemy_kind::normal);
                enemy* foe = store.enemy_at(foe_id);
                if (foe == nullptr)
                        return false;
                foe->hp = 1;

                uint64_t shot_id = store.spawn_projectile({ 60.0f, 0.0f }, { 0.0f, 0.0f },
                        4.0f, 10, 1.0f, bullet_owner::player);
                projectile* shot = store.projectile_at(shot_id);
                if (shot == nullptr)
                        return false;

                world.insert_enemy(static_cast<uint32_t>(foe_id), foe->pos);
                world.insert_projectile(static_cast<uint32_t>(shot_id), shot->pos);

                combat.resolve(world, store);

                //击杀应恰好掉落 normal_drop_count 颗
                bool spawned_ok = (store.drop_alive() == setting::normal_drop_count);

                //推进若干帧：掉落物对玩家吸附（实体层）并被吸收（成长系统）
                int xp_before = store.hero().prog.xp;
                for (int i = 0; i < 90 && store.drop_alive() > 0; i++)
                {
                        store.advance(1.0f / 60.0f);
                        prog.update(store);
                }

                bool absorbed_ok = (store.drop_alive() == 0);
                bool xp_ok = (store.hero().prog.xp > xp_before) || (store.hero().prog.level > 1);

                return spawned_ok && absorbed_ok && xp_ok;
        }

        //升级检查：单级升级的候选生成、候选互不重复、连升多次的累加语义
        bool progression_check(void)
        {
                engine::Event_Broker broker;

                //---------- 恰好升 1 级 ----------
                Progression_System prog(broker);
                Entity_Store store;

                progression& p = store.hero().prog;
                p.xp_need = 6;
                p.xp = 6;

                prog.update(store);

                bool one_ok = (p.level == 2) && (p.pending_picks == 1)
                        && (prog.candidate_num() == candidate_count);

                //候选必须互不重复（同一轮不应出现两张相同的卡）
                bool distinct_ok = true;
                for (int i = 0; i < prog.candidate_num(); i++)
                {
                        for (int j = i + 1; j < prog.candidate_num(); j++)
                        {
                                if (prog.candidate_card(i) == prog.candidate_card(j))
                                        distinct_ok = false;
                        }
                }

                //---------- 连升多级：升级次数累加而不丢弃 ----------
                Progression_System prog_multi(broker);
                Entity_Store store_multi;

                progression& q = store_multi.hero().prog;
                q.xp = 100000;

                prog_multi.update(store_multi);

                //待选次数必须等于"已升的级数"（自 1 级起，每升一级加一次）
                bool multi_ok = (q.level >= 3) && (q.pending_picks == q.level - 1)
                        && (q.level_up_total == q.level - 1);

                return one_ok && distinct_ok && multi_ok;
        }

        //卡效果落地检查：应用候选卡改的是"局内修饰"，不得改动设置中的基础值
        bool upgrade_apply_check(void)
        {
                engine::Event_Broker broker;
                Progression_System prog(broker);
                Entity_Store store;

                progression& p = store.hero().prog;
                p.xp_need = 6;
                p.xp = 6;

                prog.update(store);

                if (prog.candidate_num() != candidate_count)
                        return false;

                //设置中的基础伤害在整个过程中不得被升级改动
                int damage_before = config::get().combat.weapon_damage;

                prog.apply_pick(0, store);

                bool consumed_ok = (p.pending_picks == 0) && (prog.candidate_num() == 0);
                bool setting_ok = (config::get().combat.weapon_damage == damage_before);

                //应用后至少有一项局内修饰发生变化
                const player_stats& s = store.hero().stats;
                bool modified = (s.damage_mul_add > 0.0f) || (s.fire_rate_mul_add > 0.0f)
                        || (s.speed_mul_add > 0.0f) || (s.max_hp_add > 0)
                        || (s.bullet_count_add > 0) || (s.pierce_add > 0)
                        || (s.crit_chance > 0.0f) || (s.crit_mul_add > 0.0f)
                        || (s.pickup_radius_mul_add > 0.0f) || (s.xp_gain_mul_add > 0.0f);

                return consumed_ok && setting_ok && modified;
        }

        //首领检查：阶段按血量推进、阶段事件发布、击杀事件带 boss 类型
        bool boss_phase_check(void)
        {
                engine::Event_Broker broker;
                Boss_System boss_sys(broker);
                Combat_Stats stats(broker);
                Score_Board score_board(broker);
                Combat_System combat(broker);

                Entity_Store store;

                //造一只满血首领（站桩：速度为零）
                uint64_t boss_id = store.spawn_enemy({ 300.0f, 0.0f }, { 0.0f, 0.0f },
                        enemy_kind::boss);
                enemy* boss = store.enemy_at(boss_id);
                if (boss == nullptr || !store.boss_present())
                        return false;

                //满血时应处于阶段 0
                bool spawn_ok = (boss->phase == 0);

                //压到六成血 → 阶段 1，且统计侧记录到阶段事件（内部存 phase+1）
                boss->hp = setting::boss_hp * 60 / 100;
                boss_sys.update(1.0f / 60.0f, store);
                bool phase1_ok = (boss->phase == 1) && (stats.boss_phase() == 2);

                //压到两成血 → 阶段 2
                boss->hp = setting::boss_hp * 20 / 100;
                boss_sys.update(1.0f / 60.0f, store);
                bool phase2_ok = (boss->phase == 2) && (stats.boss_phase() == 3);

                //阶段弹幕应已生成（每阶段切换会立即发一轮）
                bool barrage_ok = (store.projectile_alive() > 0);

                //以一发高伤玩家弹击杀首领：死亡事件应带 boss 类型并计分
                World world;
                world.frame_begin();

                uint64_t shot_id = store.spawn_projectile(boss->pos, { 0.0f, 0.0f }, 4.0f,
                        999999, 1.0f, bullet_owner::player);
                projectile* shot = store.projectile_at(shot_id);
                if (shot == nullptr)
                        return false;

                world.insert_enemy(static_cast<uint32_t>(boss_id), boss->pos);
                world.insert_projectile(static_cast<uint32_t>(shot_id), shot->pos);

                combat.resolve(world, store);

                bool kill_ok = !store.boss_present() && (score_board.boss_killed() == 1)
                        && (store.drop_alive() > 0);

                //---------- 首领档调度：推进到默认间隔档位，波次系统应自行生成一只首领 ----------
                engine::Event_Broker wave_broker;
                Wave_System wave(wave_broker);
                Entity_Store wave_store;

                int interval = config::get().progression.boss_wave_interval;
                if (interval < 1)
                        interval = 1;

                //推进到第 interval 档再多给半秒，确保跨过该档
                float need = setting::spawn_rate_period * static_cast<float>(interval) + 0.5f;
                int steps = static_cast<int>(need * 60.0f);

                bool scheduled = false;
                for (int i = 0; i < steps; i++)
                {
                        wave.update(1.0f / 60.0f, wave_store);
                        if (wave_store.boss_present())
                        {
                                scheduled = true;
                                break;
                        }
                }

                return spawn_ok && phase1_ok && phase2_ok && barrage_ok && kill_ok && scheduled;
        }

        //扩展敌人检查：射手瞄准投射 + 自爆兵接触爆裂
        bool enemy_kind_ext_check(void)
        {
                engine::Event_Broker broker;
                Combat_System combat(broker);

                //---------- 射手：冷却就绪时朝玩家打出一发瞄准弹 ----------
                Entity_Store store;
                uint64_t ranged_id = store.spawn_enemy({ 300.0f, 0.0f }, { 0.0f, 0.0f },
                        enemy_kind::ranged);
                enemy* shooter = store.enemy_at(ranged_id);
                if (shooter == nullptr)
                        return false;

                //压到冷却临界，推进一帧即打一发
                shooter->fire_timer = 0.0f;
                store.advance(1.0f / 60.0f);

                bool shot_ok = (store.projectile_alive() == 1);

                //弹道须指向玩家：玩家在原点、射手在 +X，故速度的 x 分量应为负
                bool aim_ok = false;
                for (projectile& p : store.projectiles())
                {
                        if (!p.valid())
                                continue;
                        aim_ok = (p.vel.x < 0.0f) && (p.owner == bullet_owner::enemy);
                }

                //---------- 自爆兵：贴到玩家身上即爆 ----------
                Entity_Store blast_store;
                uint64_t bomber_id = blast_store.spawn_enemy({ 0.0f, 0.0f }, { 0.0f, 0.0f },
                        enemy_kind::bomber);
                if (blast_store.enemy_at(bomber_id) == nullptr)
                        return false;

                int hp_before = blast_store.hero().hp;

                World world;
                world.frame_begin();
                world.insert_enemy(static_cast<uint32_t>(bomber_id), blast_store.hero().pos);

                combat.resolve(world, blast_store);

                //爆裂后：自爆兵离场、玩家恰好掉一次爆裂伤害、并按正常流程掉落
                bool boom_ok = (blast_store.enemy_alive() == 0)
                        && (blast_store.hero().hp == hp_before - setting::bomber_blast_damage)
                        && (blast_store.drop_alive() == setting::normal_drop_count);

                return shot_ok && aim_ok && boom_ok;
        }

        //精英词缀检查：迅捷改速度、狂暴改伤害与弹幕发数、护盾减伤
        bool elite_affix_check(void)
        {
                engine::Event_Broker broker;
                Combat_System combat(broker);

                //---------- 迅捷：速度按倍率提升 ----------
                //速度标量取自入场速度向量的长度，故此处必须给一个非零速度（与波次投放一致）
                Entity_Store swift_store;
                uint64_t swift_id = swift_store.spawn_enemy({ 400.0f, 0.0f },
                        { setting::elite_speed, 0.0f }, enemy_kind::elite, elite_affix::swift);
                enemy* swift = swift_store.enemy_at(swift_id);
                if (swift == nullptr)
                        return false;

                float expect_speed = setting::elite_speed * setting::affix_swift_speed_mul;
                bool swift_ok = fabsf(swift->speed - expect_speed) < 1e-3f;

                //---------- 狂暴：接触伤害提升 + 每轮弹幕多发 ----------
                Entity_Store rage_store;
                uint64_t rage_id = rage_store.spawn_enemy({ 300.0f, 0.0f }, { 0.0f, 0.0f },
                        enemy_kind::elite, elite_affix::rage);
                enemy* rage = rage_store.enemy_at(rage_id);
                if (rage == nullptr)
                        return false;

                int expect_contact = static_cast<int>(
                        static_cast<float>(setting::elite_contact_damage)
                        * setting::affix_rage_damage_mul);
                bool rage_damage_ok = (rage->contact_damage == expect_contact);

                rage->fire_timer = 0.0f;
                rage_store.advance(1.0f / 60.0f);
                bool rage_barrage_ok = (rage_store.projectile_alive()
                        == setting::elite_fire_count + setting::affix_rage_extra_bullet);

                //---------- 护盾：受到的伤害按比例削减（保底 1 点）----------
                Entity_Store shield_store;
                uint64_t shield_id = shield_store.spawn_enemy({ 200.0f, 0.0f }, { 0.0f, 0.0f },
                        enemy_kind::elite, elite_affix::shield);
                enemy* shield = shield_store.enemy_at(shield_id);
                if (shield == nullptr)
                        return false;

                World world;
                world.frame_begin();

                //一发 10 点伤害的玩家弹直击（用零速弹丸保证当帧必中）
                uint64_t shot_id = shield_store.spawn_projectile({ 200.0f, 0.0f }, { 0.0f, 0.0f },
                        4.0f, 10, 1.0f, bullet_owner::player);
                projectile* shot = shield_store.projectile_at(shot_id);
                if (shot == nullptr)
                        return false;

                world.insert_enemy(static_cast<uint32_t>(shield_id), shield->pos);
                world.insert_projectile(static_cast<uint32_t>(shot_id), shot->pos);

                int hp_before = shield->hp;
                combat.resolve(world, shield_store);

                int expect_taken = static_cast<int>(
                        10.0f * setting::affix_shield_damage_scale);
                if (expect_taken < 1)
                        expect_taken = 1;

                enemy* after = shield_store.enemy_at(shield_id);
                bool shield_ok = (after != nullptr) && (after->hp == hp_before - expect_taken);

                return swift_ok && rage_damage_ok && rage_barrage_ok && shield_ok;
        }

        //连击检查：连击累加、得分加成、窗口超时清零、清零后重新起算
        bool combo_check(void)
        {
                engine::Event_Broker broker;
                Score_Board board(broker);

                //发送方节点：模块名与其余检查不同，避免与订阅者名字冲突
                Event_Node sender(broker, "Selftest_Combo_Sender", vector<engine::Event>{},
                        nullptr);

                int base = setting::normal_score;

                //连发三次击杀
                for (int i = 0; i < 3; i++)
                {
                        shared_ptr<engine::Event> evt = sender.build_event(event_category_combat,
                                event_tag_death);
                        if (evt == nullptr)
                                return false;

                        evt->config["target_kind"] = "normal";
                        evt->config["score"] = base;

                        if (!sender.send(evt))
                                return false;
                }

                bool combo_ok = (board.combo() == 3) && (board.combo_best() == 3);

                //第 2、3 杀带连击加成，总分必须严格高于"三次基础分之和"
                bool bonus_ok = (board.score() > base * 3);

                //窗口到期：当前连击清零，但最高连击保留
                board.tick(setting::combo_window + 0.1f);
                bool decay_ok = (board.combo() == 0) && (board.combo_best() == 3);

                //清零后再击杀应重新从 1 起算
                shared_ptr<engine::Event> again = sender.build_event(event_category_combat,
                        event_tag_death);
                if (again == nullptr)
                        return false;
                again->config["target_kind"] = "normal";
                again->config["score"] = base;
                sender.send(again);

                bool restart_ok = (board.combo() == 1);

                return combo_ok && bonus_ok && decay_ok && restart_ok;
        }

        //瞄准模式检查：自动索敌的开关火条件 + 鼠标自由模式的开火条件
        bool aim_mode_check(void)
        {
                //先备份设置：本检查会临时改写 aim_mode，退出前必须还原
                config::settings backup = config::get();

                bool hold_ok = false;
                bool auto_ok = false;
                bool mouse_ok = false;
                bool unit_ok = false;

                //---------- 自动索敌（aim_mode = 0）----------
                {
                        engine::Event_Broker broker;
                        Entity_Store store;
                        Weapon_System weapon(broker);

                        config::settings draft = backup;
                        draft.combat.aim_mode = 0;
                        config::replace(draft);

                        //无敌人：不开火
                        store.hero().fire_timer = 0.0f;
                        weapon.update(store);
                        hold_ok = (weapon.shot_fired() == 0) && (store.projectile_alive() == 0);

                        //右侧 300 处放一只敌人：开火且朝向指向它
                        store.spawn_enemy({ 300.0f, 0.0f }, { 0.0f, 0.0f }, enemy_kind::normal);
                        store.hero().fire_timer = 0.0f;
                        weapon.update(store);
                        auto_ok = (weapon.shot_fired() == 1) && (store.hero().aim.x > 0.9f);
                }

                //---------- 鼠标自由（aim_mode = 2，无敌人也开火）----------
                {
                        engine::Event_Broker broker;
                        Entity_Store store;
                        Weapon_System weapon(broker);

                        config::settings draft = backup;
                        draft.combat.aim_mode = 2;
                        config::replace(draft);

                        store.hero().fire_timer = 0.0f;
                        weapon.update(store);
                        mouse_ok = (weapon.shot_fired() == 1) && (store.projectile_alive() == 1);

                        //朝向必须是单位向量：鼠标反解失败时也应退回合法方向，不得是零向量
                        float len = store.hero().aim.length();
                        unit_ok = (len > 0.9f) && (len < 1.1f);
                }

                //还原设置（无论成败都要还原，避免污染其余检查与压测）
                config::replace(backup);

                return hold_ok && auto_ok && mouse_ok && unit_ok;
        }
}

//运行全部检查
int Stardust_Barrage::self_test::run(void)
{
        //检查项：名称 + 函数指针
        struct item
        {
                //检查名（ASCII，避免控制台编码问题）
                const char* name;
                //检查函数
                bool (*check)(void);
        };

        const item table[] = {
                { "world_and_entity", world_and_entity_check },
                { "event_bus", event_bus_check },
                { "combat", combat_check },
                { "weapon", weapon_check },
                { "wave", wave_check },
                { "quadtree_query", quadtree_check },
                { "object_pool_reuse", object_pool_reuse_check },
                { "geometry_check", geometry_check },
                { "drop_pickup", drop_pickup_check },
                { "progression", progression_check },
                { "upgrade_apply", upgrade_apply_check },
                { "boss_phase", boss_phase_check },
                { "enemy_kind_ext", enemy_kind_ext_check },
                { "elite_affix", elite_affix_check },
                { "combo", combo_check },
                { "aim_mode", aim_mode_check }
        };

        cout << "[self-test] start\n";

        int index = 0;

        for (const item& entry : table)
        {
                index++;

                bool ok = entry.check();
                cout << format("[self-test] {:<20} {}\n", entry.name, ok ? "PASS" : "FAIL");

                //首项失败即返回其编号，便于定位
                if (!ok)
                {
                        cout << format("[self-test] FAILED at #{} {}\n", index, entry.name);
                        return index;
                }
        }

        cout << format("[self-test] all {} checks passed\n", index);
        return 0;
}

//无头压测
int Stardust_Barrage::soak::run(int seconds)
{
        //秒数非法时取缺省值
        if (seconds <= 0)
                seconds = 180;

        engine::Event_Broker broker;
        Score_Board score_board(broker);
        Combat_Stats stats(broker);
        Hud_Notice hud(broker);

        World world;
        Entity_Store store;
        Weapon_System weapon(broker);
        Wave_System wave(broker);
        Boss_System boss(broker);
        Combat_System combat(broker);
        Progression_System prog(broker);

        //固定步长：压测不依赖真实帧率（随机种子为引擎自动种子，故各轮数值略有差异）
        constexpr float dt = 1.0f / 60.0f;
        const int total_frames = seconds * 60;

        //峰值与累计统计
        int peak_enemy = 0;
        int peak_projectile = 0;
        int peak_narrow = 0;
        long long narrow_sum = 0;
        int restart_num = 0;
        float elapsed = 0.0f;

        //脚本走位：绕地图中心（原点）做椭圆巡航，避免站桩被围死
        //（压测需要持续生存以累积实体规模；走位只影响存活，不影响被测帧序）
        auto scripted_dir = [&](void) -> vec2
        {
                vec2 target{ cos(elapsed * 1.1f) * 420.0f, sin(elapsed * 1.1f) * 260.0f };
                return target - store.hero().pos;
        };

        cout << format("[soak] start {}s (fixed dt = 1/60, no window)\n", seconds);

        for (int frame = 0; frame < total_frames; frame++)
        {
                //阵亡即按正常流程重开，使压测持续运行（重开路径同时被反复验证）
                if (!store.hero().alive)
                {
                        store.reset();
                        weapon.reset();
                        wave.reset();
                        boss.reset();
                        prog.reset();
                        score_board.reset();
                        stats.reset();
                        hud.clear();
                        restart_num++;
                }

                advance_play_frame(world, store, weapon, wave, boss, combat, prog, score_board,
                        hud, scripted_dir(), dt);

                elapsed += dt;

                //峰值记录
                if (store.enemy_alive() > peak_enemy)
                        peak_enemy = store.enemy_alive();
                if (store.projectile_alive() > peak_projectile)
                        peak_projectile = store.projectile_alive();
                if (combat.narrow_tests() > peak_narrow)
                        peak_narrow = combat.narrow_tests();
                narrow_sum += combat.narrow_tests();

                //每秒一行
                if ((frame + 1) % 60 == 0)
                {
                        cout << format("[soak] t={:>3}s enemies {} | projectiles {} | narrow {} | restarts {}\n",
                                (frame + 1) / 60, store.enemy_alive(),
                                store.projectile_alive(), combat.narrow_tests(), restart_num);
                }
        }

        double avg_narrow = static_cast<double>(narrow_sum) / static_cast<double>(total_frames);

        cout << format("[soak] peak_enemies {} | peak_projectiles {} | peak_narrow {} | avg_narrow {:.1f}\n",
                peak_enemy, peak_projectile, peak_narrow, avg_narrow);

        //性能验收指标：峰值同屏投射物 >= 400
        bool ok = (peak_projectile >= 400);
        cout << format("[soak] projectile target 400 : {}\n", ok ? "PASS" : "FAIL");

        return ok ? 0 : 3;
}