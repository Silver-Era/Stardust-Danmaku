#ifndef 星屑弹幕_成长系统_H
#define 星屑弹幕_成长系统_H

#include "前置头文件包含.h"
#include "公共类型.h"
#include "实体.h"
#include "事件总线.h"

/*
成长系统
每帧规则：吸收掉落 → 累计经验 → 升级判定 → 抽取三张候选 → 应用选择

设计要点：
<1>本模块是"局内成长规则的唯一去处"：实体层只存数据（player.stats / player.prog），
   升级判定、候选抽取、卡效果落地一律在此，实体层不得出现这些逻辑
<2>吸附与吸收分离：吸附（朝玩家靠拢的位移）在 Entity_Store::advance，
   吸收（判定 + 卸载 + 加经验）在此。前者是运动，后者是规则
<3>一次可连升多级：单帧吸收到大额经验时按 while 逐级扣减，升级次数累加而不丢弃
<4>卡效果一律写入 player.stats 的加值字段，不动 config 中的基础设置，
   故重开一局（stats 清零）即回到设置强度，而设置项本身不受升级影响
*/

namespace Stardust_Barrage
{
        //卡池容量上限（静态卡池的编译期上界；实际条目数可少于该值）
        inline constexpr int card_pool_cap = 16;
        //单次升级给出的候选数量
        inline constexpr int candidate_count = 3;

        //卡效果档位（决定写入 player_stats 的哪个字段）
        enum class card_effect
        {
                //伤害倍率加值
                damage,
                //射速倍率加值
                fire_rate,
                //移动速度倍率加值
                move_speed,
                //生命上限加值
                max_hp,
                //多重弹追加数
                multishot,
                //穿透追加数
                pierce,
                //暴击概率加值
                crit_chance,
                //暴击倍率加值
                crit_mul,
                //拾取半径倍率加值
                pickup,
                //经验获取倍率加值
                xp_gain
        };

        //一张升级卡（静态卡池条目；名称与描述直接指向界面文案表的条目，保证文案同源）
        struct upgrade_card
        {
                //卡名称
                const char* name;
                //卡描述
                const char* desc;
                //最大可选次数（避免单项无限叠加把数值推到崩坏）
                int max_stack;
                //效果档位
                card_effect effect;
                //效果数值（加值）
                float value;
        };

        //成长系统
        class Progression_System
        {
        public:
                //接入事件总线（发布升级 / 拾取事件）
                explicit Progression_System(SilverEngine::Event_Broker& broker);

                //禁止拷贝（含不可拷贝的事件节点）
                Progression_System(const Progression_System&) = delete;
                Progression_System& operator=(const Progression_System&) = delete;

                //推进一帧：吸收掉落 → 累计经验 → 升级判定 → 抽候选
                void update(Entity_Store& store);

                //复位：清空候选与卡叠加记录（玩家成长数据由 Entity_Store::reset 一并清零）
                void reset(void);

                //当前候选数量（0 表示无待选）
                int candidate_num(void) const;
                //第 index 张候选卡（越界返回 nullptr）
                const upgrade_card* candidate_info(int index) const;
                //第 index 张候选卡在卡池中的下标（越界返回 -1）
                int candidate_card(int index) const;
                //应用第 index 张候选卡（越界或当前无候选时忽略）
                void apply_pick(int index, Entity_Store& store);

                //本局累计拾取颗数
                int pickup_total(void) const;

        private:
                //吸收掉落物：命中判定 → 卸载 → 加经验（返回本帧获得的经验）
                int absorb(Entity_Store& store);
                //升级判定：经验足够则逐级扣减、等级递增、待选次数累加
                void check_level_up(Entity_Store& store);
                //若存在待选且当前无候选，则抽取若干张互不重复的候选
                void roll_candidates(Entity_Store& store);
                //升到 next_level 所需经验（含设置系数）
                int xp_need_for(int next_level) const;
                //把一张卡的效果写入玩家修饰（card_index 为其池内下标，用于记录叠加次数）
                void apply_card(int card_index, Entity_Store& store);
                //按池内下标取卡（越界返回 nullptr）
                const upgrade_card* card_of(int card_index) const;
                //静态卡池条目数
                static int pool_size(void);

                //发布升级事件
                void publish_level_up(int level, int level_up_total);
                //发布拾取事件（pos 为最近一次吸收的掉落物位置，供表现层做拾取闪光）
                void publish_pickup(int gain, int total, const vec2& pos);

                //事件节点
                Event_Node node;
                //随机数生成器（引擎层 PCG32）
                SilverEngine::Random_Generator<int64_t> rng;
                //当前候选（卡池下标，-1 表示空位）
                int candidate[candidate_count] = { -1, -1, -1 };
                //当前候选数量
                int candidate_num_ = 0;
                //各卡已选次数（按池内下标计）
                int card_stack[card_pool_cap] = {};
                //本局累计拾取颗数
                int pickup_total_ = 0;
                //最近一次吸收掉落物的位置（仅用于拾取表现的载荷）
                vec2 last_pickup_pos{};
        };
}

#endif
