#include "帧推进.h"
#include "常量表.h"
#include "设置数据.h"
#include "视口.h"

/*
帧推进实现
逐字对应 帧推进.h 中列出的帧序，改动请同步更新该文件说明
*/

using namespace Stardust_Barrage;

//推进一个逻辑帧
void Stardust_Barrage::advance_play_frame(World& world, Entity_Store& store,
        Weapon_System& weapon, Wave_System& wave, Boss_System& boss, Combat_System& combat,
        Progression_System& prog, Score_Board& score_board, Hud_Notice& hud,
        const vec2& move_dir, float dt)
{
        //极端卡顿（切窗口、断点）时钳制步长
        if (dt > frame_step_max)
                dt = frame_step_max;

        //----- <1> 玩家移动 -----
        player& hero = store.hero();

        if (move_dir.length_sq() > 0.0f)
                //移动速度 = 设置基础值 x 局内移速倍率（升级卡加成；设置一改下一帧即变）
                hero.pos += vec_normalize(move_dir)
                        * (config::get().combat.player_speed * hero.stats.speed_mul() * dt);

        //钳制在地图内（按半径内缩，保证本体不出界；地图以原点为中心，四边对称）
        float radius = hero.radius;
        float limit_x = setting::map_half_width - radius;
        float limit_y = setting::map_half_height - radius;
        hero.pos.x = clamp(hero.pos.x, -limit_x, limit_x);
        hero.pos.y = clamp(hero.pos.y, -limit_y, limit_y);

        //相机跟随：玩家未靠近地图边缘时相机焦点即玩家本身（玩家恒居屏幕中心），
        //贴边后焦点被地图边界拦住，玩家随之离开屏幕中心——视角锁定即在此取消
        //注意：必须在波次投放之前调用，投放要按"本帧相机可见区"决定出生位置
        view::follow(hero.pos);

        //----- <2> 位移与计时器推进（含精英弹幕发射、越界弹丸回收、掉落物吸附）-----
        store.advance(dt);

        //----- <3> 首领阶段推进与弹幕节拍 -----
        boss.update(dt, store);

        //----- <4> 波次投放（含首领档生成）-----
        wave.update(dt, store);

        //----- <5> 武器出膛 -----
        weapon.update(store);

        //----- <6> 空间索引重建 -----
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

        //----- <7> 战斗结算 -----
        combat.resolve(world, store);

        //----- <8> 成长结算（吸收掉落 → 经验 → 升级 → 候选）-----
        prog.update(store);

        //----- <9> 连击窗口衰减（超时清零）-----
        score_board.tick(dt);

        //----- <10> 提示衰减 -----
        hud.advance(dt);
}