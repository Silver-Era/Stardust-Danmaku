#include "实体.h"

/*
实体实现

对象池使用要点（引擎文档硬事实）：
<1>build() 内部 objects.push_back({}) 可能触发扩容，使既有引用失效——
   故所有"遍历中生成"一律改为"遍历中收集、遍历后生成"
<2>unload() 不擦除容器元素，仅将对象置为无效并回收索引槽；
   经对象池 begin()/end() 取到的一律是有效对象，故遍历无需再判有效
<3>clear() 会把 ID 分配器重置到 0，与"0 = 非法 ID"哨兵冲突，本作禁用
*/

using namespace Stardust_Barrage;

//构造
Entity_Store::Entity_Store(void)
{
        //实体编号 0 保留为非法哨兵
        id_pool.set(1);
}

//重开
void Entity_Store::reset(void)
{
        //收集全部有效敌人编号（遍历中不得卸载，避免与索引回收互相干扰）
        vector<uint64_t> enemy_ids;
        for (enemy& e : enemy_pool)
                enemy_ids.push_back(e.id);
        //统一卸载
        for (uint64_t id : enemy_ids)
        {
                enemy_pool.unload(id);
                //回收实体编号
                id_pool.recycle(id);
        }

        //收集并卸载全部有效投射物
        vector<uint64_t> projectile_ids;
        for (projectile& p : projectile_pool)
                projectile_ids.push_back(p.id);
        for (uint64_t id : projectile_ids)
        {
                projectile_pool.unload(id);
                //回收实体编号
                id_pool.recycle(id);
        }

        //收集并卸载全部有效掉落物
        vector<uint64_t> drop_ids;
        for (drop& d : drop_pool)
                drop_ids.push_back(d.id);
        for (uint64_t id : drop_ids)
        {
                drop_pool.unload(id);
                //回收实体编号
                id_pool.recycle(id);
        }

        //计数归零
        enemy_alive_num = 0;
        projectile_alive_num = 0;
        drop_alive_num = 0;
        boss_alive_num = 0;

        //复位玩家（修饰与等级一并清零，回到设置给出的基础强度）
        hero_data = player{};
}

//生成敌人
uint64_t Entity_Store::spawn_enemy(const vec2& pos, const vec2& vel, enemy_kind kind,
        elite_affix affix)
{
        //分配实体编号
        std::optional<uint64_t> allocation = id_pool.get();
        //若编号分配失败
        if (!allocation.has_value())
                return 0;
        //记录实体编号
        uint64_t id = allocation.value();
        //从对象池构建敌人槽位（编号由对象池写入实体）
        enemy_pool.build(id);

        //取用可能触发容器扩容，故取得编号后再查找对象
        enemy* slot = enemy_at(id);
        if (slot == nullptr)
                return 0;

        //位置与速度
        slot->pos = pos;
        slot->vel = vel;
        slot->speed = vel.length();
        slot->flash = 0.0f;
        slot->affix = elite_affix::none;

        //按类型套用数值
        if (kind == enemy_kind::elite)
        {
                slot->kind = enemy_kind::elite;
                slot->radius = setting::elite_radius;
                slot->hp = setting::elite_hp;
                slot->contact_damage = setting::elite_contact_damage;
                slot->fire_timer = setting::elite_fire_interval;

                /*
                精英词缀：只在精英身上生效
                <1>迅捷改写速度标量（advance 每帧按该标量重算速度向量，故改标量即改速度）
                <2>狂暴改写接触伤害，弹幕发数的加成在 advance 发射时另算
                <3>护盾不改这里的任何数值，它在战斗系统的伤害结算处削减受伤
                */
                if (affix == elite_affix::swift)
                {
                        slot->speed *= setting::affix_swift_speed_mul;
                        slot->vel = slot->vel * setting::affix_swift_speed_mul;
                }
                else if (affix == elite_affix::rage)
                        slot->contact_damage = static_cast<int>(
                                static_cast<float>(slot->contact_damage)
                                * setting::affix_rage_damage_mul);

                slot->affix = affix;
        }
        else if (kind == enemy_kind::boss)
        {
                slot->kind = enemy_kind::boss;
                slot->radius = setting::boss_radius;
                slot->hp = setting::boss_hp;
                slot->contact_damage = setting::boss_contact_damage;
                slot->fire_timer = 0.0f;
                slot->phase = 0;
                slot->pattern_timer = setting::boss_pattern_interval_1;
                slot->spiral_angle = 0.0f;
        }
        else if (kind == enemy_kind::ranged)
        {
                slot->kind = enemy_kind::ranged;
                slot->radius = setting::ranged_radius;
                slot->hp = setting::ranged_hp;
                slot->contact_damage = setting::ranged_contact_damage;
                //出生即进入一个完整间隔的冷却，避免刚落地就朝玩家开火
                slot->fire_timer = setting::ranged_fire_interval;
        }
        else if (kind == enemy_kind::bomber)
        {
                slot->kind = enemy_kind::bomber;
                slot->radius = setting::bomber_radius;
                slot->hp = setting::bomber_hp;
                //自爆兵的伤害全部来自"接触即爆"，接触伤害本身记 0，
                //使战斗系统不必分辨"接触伤害"与"爆裂伤害"两条口径
                slot->contact_damage = 0;
                slot->fire_timer = 0.0f;
        }
        else
        {
                slot->kind = enemy_kind::normal;
                slot->radius = setting::normal_radius;
                slot->hp = setting::normal_hp;
                slot->contact_damage = setting::normal_contact_damage;
                slot->fire_timer = 0.0f;
        }

        //有效敌人计数递增
        enemy_alive_num++;

        //生命上限与当前生命同值（Boss 血条按比例显示，阶段划分亦据此）
        slot->max_hp = slot->hp;

        //首领在场计数（波次降速与 Boss 血条据此判定）
        if (kind == enemy_kind::boss)
                boss_alive_num++;

        return id;
}

//生成投射物
uint64_t Entity_Store::spawn_projectile(const vec2& pos, const vec2& vel, float radius,
        int damage, float life, bullet_owner owner, int pierce, bool crit)
{
        //分配实体编号
        std::optional<uint64_t> allocation = id_pool.get();
        //若编号分配失败
        if (!allocation.has_value())
                return 0;
        //记录实体编号
        uint64_t id = allocation.value();
        //从对象池构建投射物槽位（编号由对象池写入实体）
        projectile_pool.build(id);

        //查找槽位
        projectile* slot = projectile_at(id);
        if (slot == nullptr)
                return 0;

        //写入数值
        slot->pos = pos;
        slot->vel = vel;
        slot->radius = radius;
        slot->damage = damage;
        slot->life = life;
        slot->owner = owner;
        slot->pierce = pierce;
        slot->crit = crit;

        //命中记录清零（槽位可能被复用，必须显式复位）
        slot->hit_num = 0;
        for (int i = 0; i < setting::weapon_hit_cap; i++)
                slot->hit_ids[i] = 0;

        //有效投射物计数递增
        projectile_alive_num++;

        return id;
}

//生成掉落物
uint64_t Entity_Store::spawn_drop(const vec2& pos, const vec2& vel, int value, drop_kind kind)
{
        //分配实体编号
        std::optional<uint64_t> allocation = id_pool.get();
        //若编号分配失败
        if (!allocation.has_value())
                return 0;
        //记录实体编号
        uint64_t id = allocation.value();
        //从对象池构建掉落物槽位（编号由对象池写入实体）
        drop_pool.build(id);

        //查找槽位
        drop* slot = drop_at(id);
        if (slot == nullptr)
                return 0;

        //写入数值
        slot->pos = pos;
        slot->vel = vel;
        slot->radius = setting::drop_radius;
        slot->value = value;
        slot->kind = kind;
        slot->life = setting::drop_life;
        slot->spin = 0.0f;

        //有效掉落物计数递增
        drop_alive_num++;

        return id;
}

//卸载敌人
void Entity_Store::unload_enemy(uint64_t id)
{
        //编号 0 为非法哨兵，直接忽略
        if (id == 0)
                return;

        //确认存在后再卸载，避免引擎打出"目标对象不存在"告警
        enemy* slot = enemy_at(id);
        if (slot == nullptr)
                return;

        //首领离场计数递减（须在卸载前读取类型）
        if (slot->kind == enemy_kind::boss)
                boss_alive_num--;

        enemy_pool.unload(id);
        //回收实体编号
        id_pool.recycle(id);
        enemy_alive_num--;
}

//卸载投射物
void Entity_Store::unload_projectile(uint64_t id)
{
        if (id == 0)
                return;

        if (projectile_at(id) != nullptr)
        {
                projectile_pool.unload(id);
                //回收实体编号
                id_pool.recycle(id);
                projectile_alive_num--;
        }
}

//卸载掉落物
void Entity_Store::unload_drop(uint64_t id)
{
        if (id == 0)
                return;

        if (drop_at(id) != nullptr)
        {
                drop_pool.unload(id);
                //回收实体编号
                id_pool.recycle(id);
                drop_alive_num--;
        }
}

//按编号取敌人
enemy* Entity_Store::enemy_at(uint64_t id)
{
        //稳定模式下按 ID 查找为 O(1)
        auto it = enemy_pool.find(id);
        if (it == enemy_pool.end())
                return nullptr;
        return &(*it);
}

//按编号取投射物
projectile* Entity_Store::projectile_at(uint64_t id)
{
        auto it = projectile_pool.find(id);
        if (it == projectile_pool.end())
                return nullptr;
        return &(*it);
}

//按编号取掉落物
drop* Entity_Store::drop_at(uint64_t id)
{
        auto it = drop_pool.find(id);
        if (it == drop_pool.end())
                return nullptr;
        return &(*it);
}

//敌人容器
std::span<enemy> Entity_Store::enemies(void)
{
        return std::span<enemy>(enemy_pool.begin(), enemy_pool.end());
}

//投射物容器
std::span<projectile> Entity_Store::projectiles(void)
{
        return std::span<projectile>(projectile_pool.begin(), projectile_pool.end());
}

//掉落物容器
std::span<drop> Entity_Store::drops(void)
{
        return std::span<drop>(drop_pool.begin(), drop_pool.end());
}

//玩家
player& Entity_Store::hero(void)
{
        return hero_data;
}

//玩家（只读）
const player& Entity_Store::hero(void) const
{
        return hero_data;
}

//运动推进
void Entity_Store::advance(float dt)
{
        //---------- 玩家 ----------
        //受击无敌时间衰减
        if (hero_data.invuln > 0.0f)
        {
                hero_data.invuln -= dt;
                if (hero_data.invuln < 0.0f)
                        hero_data.invuln = 0.0f;
        }

        //武器冷却衰减
        if (hero_data.fire_timer > 0.0f)
        {
                hero_data.fire_timer -= dt;
                if (hero_data.fire_timer < 0.0f)
                        hero_data.fire_timer = 0.0f;
        }

        //---------- 敌人 ----------
        for (enemy& e : enemy_pool)
        {
                //朝向玩家重算方向（大小取本敌人速度标量）
                vec2 to_hero = hero_data.pos - e.pos;

                if (e.kind == enemy_kind::ranged)
                {
                        /*
                        射手：维持作战距离的"吊射"站位
                        <1>远于区间上沿则前进，近于下沿则后退，区间内驻停
                        <2>区间以 ranged_keep_distance 为中心的 ±带宽给出，
                           带宽取常量表内的固定值，避免"前进-后退"在临界点上抖动
                        */
                        float dist = to_hero.length();
                        vec2 dir = vec_normalize(to_hero);

                        if (dist > setting::ranged_keep_distance
                                        + setting::ranged_keep_band)
                                e.vel = dir * e.speed;
                        else if (dist < setting::ranged_keep_distance
                                        - setting::ranged_keep_band)
                                e.vel = dir * (-e.speed);
                        else
                                e.vel = vec2{ 0.0f, 0.0f };
                }
                else
                        e.vel = vec_normalize(to_hero) * e.speed;

                //位移
                e.pos += e.vel * dt;

                //闪白衰减
                if (e.flash > 0.0f)
                {
                        e.flash -= dt;
                        if (e.flash < 0.0f)
                                e.flash = 0.0f;
                }

                //---------- 精英行为：周期性释放环形弹幕 ----------
                if (e.kind == enemy_kind::elite)
                {
                        e.fire_timer -= dt;

                        //冷却到点则发一轮
                        if (e.fire_timer <= 0.0f)
                        {
                                e.fire_timer = setting::elite_fire_interval;

                                //狂暴词缀的精英每轮多发数发，弹幕因此更密
                                int fire_count = setting::elite_fire_count;
                                if (e.affix == elite_affix::rage)
                                        fire_count += setting::affix_rage_extra_bullet;
                                if (fire_count < 1)
                                        fire_count = 1;

                                //每轮独立取随机起始角，避免多只精英弹幕完全同相
                                float base_deg = static_cast<float>(rng(0, 359));
                                float step_deg = 360.0f / static_cast<float>(fire_count);

                                for (int k = 0; k < fire_count; k++)
                                {
                                        float rad = (base_deg + step_deg * static_cast<float>(k))
                                                * (std::numbers::pi_v<float> / 180.0f);
                                        vec2 dir{ cos(rad), sin(rad) };

                                        //弹幕从敌人中心向外均匀散开
                                        spawn_projectile(e.pos, dir * setting::enemy_bullet_speed,
                                                setting::enemy_bullet_radius,
                                                setting::enemy_bullet_damage,
                                                setting::enemy_bullet_life,
                                                bullet_owner::enemy);
                                }
                        }
                }

                //---------- 射手行为：周期性发射瞄准玩家的单发弹 ----------
                if (e.kind == enemy_kind::ranged)
                {
                        e.fire_timer -= dt;

                        //冷却到点则打一发（方向朝玩家当前位置，不做提前量）
                        if (e.fire_timer <= 0.0f)
                        {
                                e.fire_timer = setting::ranged_fire_interval;

                                vec2 aim = vec_normalize(hero_data.pos - e.pos);
                                spawn_projectile(e.pos, aim * setting::ranged_bullet_speed,
                                        setting::ranged_bullet_radius,
                                        setting::ranged_bullet_damage,
                                        setting::ranged_bullet_life,
                                        bullet_owner::enemy);
                        }
                }
        }

        //---------- 投射物 ----------
        vector<uint64_t> dead_projectiles;

        for (projectile& p : projectile_pool)
        {
                //位移
                p.pos += p.vel * dt;

                //存活时间衰减
                p.life -= dt;

                //超时或飞出地图外余量即回收
                bool out_of_range = p.pos.x < -setting::map_half_width - setting::spawn_margin * 4.0f ||
                        p.pos.x > setting::map_half_width + setting::spawn_margin * 4.0f ||
                        p.pos.y < -setting::map_half_height - setting::spawn_margin * 4.0f ||
                        p.pos.y > setting::map_half_height + setting::spawn_margin * 4.0f;

                if (p.life <= 0.0f || out_of_range)
                        dead_projectiles.push_back(p.id);
        }

        for (uint64_t id : dead_projectiles)
                unload_projectile(id);

        //---------- 掉落物 ----------
        //吸附半径随拾取半径倍率放大（升级卡"拾取范围"因此同时作用于判定与吸附）
        float attract_r = setting::drop_attract_radius * hero_data.stats.pickup_radius_mul();
        float attract_r_sq = attract_r * attract_r;

        //速度阻尼系数按帧步长折算，保证不同帧率下的减速手感一致
        float damp = 1.0f - setting::drop_move_damping * dt;
        if (damp < 0.0f)
                damp = 0.0f;

        vector<uint64_t> dead_drops;

        for (drop& d : drop_pool)
        {
                //与玩家的位移
                vec2 to_hero = hero_data.pos - d.pos;

                //进入吸附范围则改为朝玩家匀速靠拢，否则按阻尼抛散速度自然停下
                if (to_hero.length_sq() < attract_r_sq)
                        d.vel = vec_normalize(to_hero) * setting::drop_attract_speed;
                else
                        d.vel = d.vel * damp;

                //位移
                d.pos += d.vel * dt;

                //自转角推进（纯呈现）
                d.spin += setting::drop_spin_speed * dt;

                //寿命衰减，超时回收
                d.life -= dt;
                if (d.life <= 0.0f)
                        dead_drops.push_back(d.id);
        }

        for (uint64_t id : dead_drops)
                unload_drop(id);
}

//索敌
bool Entity_Store::nearest_enemy(const vec2& from, float max_dist, vec2& out_dir)
{
        //最优点距离平方（避免开方）
        float best_dist_sq = max_dist * max_dist;
        //是否命中
        bool found = false;
        //最优方向
        vec2 best_dir{ 0.0f, 0.0f };

        for (enemy& e : enemy_pool)
        {
                //距离平方
                vec2 diff = e.pos - from;
                float dist_sq = diff.length_sq();

                //更近则更新
                if (dist_sq < best_dist_sq)
                {
                        best_dist_sq = dist_sq;
                        best_dir = diff;
                        found = true;
                }
        }

        //取方向单位向量
        if (found)
                out_dir = vec_normalize(best_dir);

        return found;
}

//有效敌人数量
int Entity_Store::enemy_alive(void) const
{
        return enemy_alive_num;
}

//有效投射物数量
int Entity_Store::projectile_alive(void) const
{
        return projectile_alive_num;
}

//有效掉落物数量
int Entity_Store::drop_alive(void) const
{
        return drop_alive_num;
}

//是否有首领在场
bool Entity_Store::boss_present(void) const
{
        return boss_alive_num > 0;
}
