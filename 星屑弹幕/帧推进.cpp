#include "帧推进.h"
#include "常量表.h"

/*
帧推进实现
逐字对应 帧推进.h 中列出的帧序，改动请同步更新该文件说明
*/

using namespace Gluttonous_Snake;

//推进一个逻辑帧
void Gluttonous_Snake::advance_play_frame(World& world, Entity_Store& store,
        Weapon_System& weapon, Wave_System& wave, Combat_System& combat, Hud_Notice& hud,
        const vec2& move_dir, float dt)
{
        //极端卡顿（切窗口、断点）时钳制步长
        if (dt > frame_step_max)
                dt = frame_step_max;

        //----- <1> 玩家移动 -----
        player& hero = store.hero();

        if (move_dir.length_sq() > 0.0f)
                hero.pos += vec_normalize(move_dir) * (setting::player_speed * dt);

        //钳制在视口内（按半径内缩，保证本体不出画）
        float radius = hero.radius;
        if (hero.pos.x < radius)
                hero.pos.x = radius;
        if (hero.pos.x > setting::view_width - radius)
                hero.pos.x = setting::view_width - radius;
        if (hero.pos.y < radius)
                hero.pos.y = radius;
        if (hero.pos.y > setting::view_height - radius)
                hero.pos.y = setting::view_height - radius;

        //----- <2> 位移与计时器推进（含精英弹幕发射、越界弹丸回收）-----
        store.advance(dt);

        //----- <3> 波次投放 -----
        wave.update(dt, store);

        //----- <4> 武器出膛 -----
        weapon.update(store);

        //----- <5> 空间索引重建 -----
        world.frame_begin();

        for (enemy& foe : store.enemies())
        {
                if (!foe.valid())
                        continue;
                world.insert_enemy(static_cast<uint32_t>(foe.ID()), foe.pos);
        }

        for (projectile& shot : store.projectiles())
        {
                if (!shot.valid())
                        continue;
                world.insert_projectile(static_cast<uint32_t>(shot.ID()), shot.pos);
        }

        //----- <6> 战斗结算 -----
        combat.resolve(world, store);

        //----- <7> 提示衰减 -----
        hud.advance(dt);
}