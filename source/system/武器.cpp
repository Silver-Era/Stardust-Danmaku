#include "武器.h"
#include "设置数据.h"

/*
武器实现

出膛是"生成"动作，故必须发生在主循环重建世界索引之前（见 帧推进.h 的帧序约定）；
Fire 事件在出膛的同一处发布，表现层因此与弹丸出生严格同帧，不会有延迟感。
*/

using namespace Stardust_Barrage;

//接入事件总线
Weapon_System::Weapon_System(engine::Event_Broker& broker)
        : node(broker, "Weapon_System", vector<engine::event>{}, nullptr)
{
        //纯发送方：出膛时发布 Fire 事件，不订阅任何事件
}

//推进一帧
void Weapon_System::update(Entity_Store& store)
{
        player& hero = store.hero();

        //玩家阵亡则停火
        if (!hero.alive)
                return;

        //索敌：取射程内最近的敌人方向
        vec2 dir{ 0.0f, 0.0f };
        bool found = store.nearest_enemy(hero.pos, setting::weapon_range, dir);

        //命中则更新瞄准方向（无目标时保持上一次朝向待机）
        if (found)
                hero.aim = dir;

        //无目标不开火
        if (!found)
                return;

        //冷却未结束不开火
        if (hero.fire_timer > 0.0f)
                return;

        //单发伤害取当前设置值（设置一改，下一发出膛即按新值结算）
        const config::combat_setting& fight = config::get().combat;

        //出膛：弹丸存活时长取"射程 / 弹速"，使弹丸恰在射程边缘消散
        store.spawn_projectile(hero.pos, hero.aim * setting::weapon_bullet_speed,
                setting::weapon_bullet_radius, fight.weapon_damage,
                setting::weapon_range / setting::weapon_bullet_speed,
                bullet_owner::player);

        //枪口迸发：把出膛位置与朝向交给表现层（表现层只画效果，不改任何状态）
        publish_fire(hero.pos, hero.aim);

        //重置冷却
        hero.fire_timer = fight.weapon_cooldown;
        shot_num++;
}

//本局累计出膛数
int Weapon_System::shot_fired(void) const
{
        return shot_num;
}

//复位
void Weapon_System::reset(void)
{
        shot_num = 0;
}

//发布出膛事件
void Weapon_System::publish_fire(const vec2& pos, const vec2& aim)
{
        shared_ptr<engine::event> evt = node.build_event(event_category_combat, event_tag_fire);

        //引擎 build 内部 new(nothrow)，分配失败返回空指针，必须判空
        if (evt == nullptr)
                return;

        evt->config["pos_x"] = pos.x;
        evt->config["pos_y"] = pos.y;
        evt->config["aim_x"] = aim.x;
        evt->config["aim_y"] = aim.y;

        node.send(evt);
}
