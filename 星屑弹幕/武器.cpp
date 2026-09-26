#include "武器.h"

/*
武器实现
*/

using namespace Gluttonous_Snake;

//构造
Weapon_System::Weapon_System(void) = default;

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

        //出膛：弹丸存活时长取"射程 / 弹速"，使弹丸恰在射程边缘消散
        store.spawn_projectile(hero.pos, hero.aim * setting::weapon_bullet_speed,
                setting::weapon_bullet_radius, setting::weapon_damage,
                setting::weapon_range / setting::weapon_bullet_speed,
                bullet_owner::player);

        //重置冷却
        hero.fire_timer = setting::weapon_cooldown;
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