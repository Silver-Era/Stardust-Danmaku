#include "实体.h"

/*
实体实现

对象池使用要点（引擎文档硬事实）：
<1>build() 内部 objects.push_back({}) 可能触发扩容，使既有引用失效——
   故所有"遍历中生成"一律改为"遍历中收集、遍历后生成"
<2>unload() 不擦除容器元素，仅将对象置为无效并回收索引槽；
   故遍历时必须逐个 valid() 判定
<3>clear() 会把 ID 分配器重置到 0，与"0 = 非法 ID"哨兵冲突，本作禁用
*/

using namespace Stardust_Barrage;

//构造
Entity_Store::Entity_Store(void) = default;

//重开
void Entity_Store::reset(void)
{
        //收集全部有效敌人编号（遍历中不得卸载，避免与索引回收互相干扰）
        vector<uint64_t> enemy_ids;
        for (enemy& e : enemy_pool.data())
        {
                if (e.valid())
                        enemy_ids.push_back(e.ID());
        }
        //统一卸载
        for (uint64_t id : enemy_ids)
                enemy_pool.unload(id);

        //收集并卸载全部有效投射物
        vector<uint64_t> projectile_ids;
        for (projectile& p : projectile_pool.data())
        {
                if (p.valid())
                        projectile_ids.push_back(p.ID());
        }
        for (uint64_t id : projectile_ids)
                projectile_pool.unload(id);

        //计数归零
        enemy_alive_num = 0;
        projectile_alive_num = 0;

        //复位玩家
        hero_data = player{};
}

//生成敌人
uint64_t Entity_Store::spawn_enemy(const vec2& pos, const vec2& vel, enemy_kind kind)
{
        //从对象池取用槽位（可能复用已回收的编号）
        uint64_t id = enemy_pool.build();

        //取用可能触发容器扩容，故取得编号后再查找对象
        enemy* slot = enemy_at(id);
        if (slot == nullptr)
                return 0;

        //位置与速度
        slot->pos = pos;
        slot->vel = vel;
        slot->speed = vel.length();
        slot->flash = 0.0f;

        //按类型套用数值
        if (kind == enemy_kind::elite)
        {
                slot->kind = enemy_kind::elite;
                slot->radius = setting::elite_radius;
                slot->hp = setting::elite_hp;
                slot->contact_damage = setting::elite_contact_damage;
                slot->fire_timer = setting::elite_fire_interval;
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

        return id;
}

//生成投射物
uint64_t Entity_Store::spawn_projectile(const vec2& pos, const vec2& vel, float radius,
        int damage, float life, bullet_owner owner)
{
        //取用对象池槽位
        uint64_t id = projectile_pool.build();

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

        //有效投射物计数递增
        projectile_alive_num++;

        return id;
}

//卸载敌人
void Entity_Store::unload_enemy(uint64_t id)
{
        //编号 0 为非法哨兵，直接忽略
        if (id == 0)
                return;

        //确认存在后再卸载，避免引擎打出"目标对象不存在"告警
        if (enemy_at(id) != nullptr)
        {
                enemy_pool.unload(id);
                enemy_alive_num--;
        }
}

//卸载投射物
void Entity_Store::unload_projectile(uint64_t id)
{
        if (id == 0)
                return;

        if (projectile_at(id) != nullptr)
        {
                projectile_pool.unload(id);
                projectile_alive_num--;
        }
}

//按编号取敌人
enemy* Entity_Store::enemy_at(uint64_t id)
{
        //稳定模式下按 ID 查找为 O(1)
        auto it = enemy_pool.find(id);
        if (it == enemy_pool.end())
                return nullptr;
        //无效对象（已卸载但仍占槽）不可用
        if (!it->valid())
                return nullptr;
        return &(*it);
}

//按编号取投射物
projectile* Entity_Store::projectile_at(uint64_t id)
{
        auto it = projectile_pool.find(id);
        if (it == projectile_pool.end())
                return nullptr;
        if (!it->valid())
                return nullptr;
        return &(*it);
}

//敌人容器
vector<enemy>& Entity_Store::enemies(void)
{
        return enemy_pool.data();
}

//投射物容器
vector<projectile>& Entity_Store::projectiles(void)
{
        return projectile_pool.data();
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
        for (enemy& e : enemy_pool.data())
        {
                if (!e.valid())
                        continue;

                //朝向玩家重算方向（大小取本敌人速度标量）
                vec2 to_hero = hero_data.pos - e.pos;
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

                                //每轮独立取随机起始角，避免多只精英弹幕完全同相
                                float base_deg = static_cast<float>(rng(0, 359));
                                float step_deg = 360.0f / static_cast<float>(setting::elite_fire_count);

                                for (int k = 0; k < setting::elite_fire_count; k++)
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
        }

        //---------- 投射物 ----------
        vector<uint64_t> dead_projectiles;

        for (projectile& p : projectile_pool.data())
        {
                if (!p.valid())
                        continue;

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
                        dead_projectiles.push_back(p.ID());
        }

        for (uint64_t id : dead_projectiles)
                unload_projectile(id);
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

        for (enemy& e : enemy_pool.data())
        {
                //无效对象跳过
                if (!e.valid())
                        continue;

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