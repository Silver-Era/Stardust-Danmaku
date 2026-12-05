#include "成长系统.h"
#include "常量表.h"
#include "设置数据.h"
#include "界面文案.h"

/*
成长系统实现

卡池为编译期静态表：名称与描述直接取用 foundation/界面文案.h 的条目，
故文案只在一处定义，换文案不必改规则
*/

using namespace Stardust_Barrage;

namespace
{
        //卡池：10 张，覆盖伤害 / 射速 / 移速 / 生命 / 多重弹 / 穿透 / 暴击 / 拾取 / 经验
        const upgrade_card card_pool[] = {
                { text::card_damage_name, text::card_damage_desc, 8, card_effect::damage, 0.15f },
                { text::card_fire_rate_name, text::card_fire_rate_desc, 8, card_effect::fire_rate, 0.15f },
                { text::card_move_speed_name, text::card_move_speed_desc, 5, card_effect::move_speed, 0.10f },
                { text::card_max_hp_name, text::card_max_hp_desc, 8, card_effect::max_hp, 25.0f },
                { text::card_multishot_name, text::card_multishot_desc, 4, card_effect::multishot, 1.0f },
                { text::card_pierce_name, text::card_pierce_desc, 3, card_effect::pierce, 1.0f },
                { text::card_crit_chance_name, text::card_crit_chance_desc, 6, card_effect::crit_chance, 0.08f },
                { text::card_crit_mul_name, text::card_crit_mul_desc, 5, card_effect::crit_mul, 0.20f },
                { text::card_pickup_name, text::card_pickup_desc, 4, card_effect::pickup, 0.30f },
                { text::card_xp_gain_name, text::card_xp_gain_desc, 5, card_effect::xp_gain, 0.20f }
        };

        //卡池实际条目数（不得越过编译期上界）
        constexpr int card_pool_count = static_cast<int>(sizeof(card_pool) / sizeof(card_pool[0]));
        static_assert(card_pool_count <= card_pool_cap, "卡池条目数超过 card_pool_cap，请上调该上界");
}

//接入事件总线
Progression_System::Progression_System(SilverEngine::Event_Broker& broker)
        : node(broker, "Progression_System", vector<SilverEngine::Event>{}, nullptr)
{
        //只发布事件，不订阅任何事件
}

//推进一帧
void Progression_System::update(Entity_Store& store)
{
        player& hero = store.hero();

        //阵亡后不再吸收与升级（结算画面不再弹升级浮层）
        if (!hero.alive)
                return;

        //<1> 吸收掉落并折算经验（含各项倍率）
        int gain = absorb(store);

        //<2> 经验入账
        if (gain > 0)
        {
                hero.prog.xp += gain;
                publish_pickup(gain, pickup_total_, last_pickup_pos);
        }

        //<3> 升级判定（可连升）
        check_level_up(store);

        //<4> 若仍有待选且当前无候选，则抽取候选供表现层展示
        roll_candidates(store);
}

//复位
void Progression_System::reset(void)
{
        candidate_num_ = 0;
        for (int i = 0; i < candidate_count; i++)
                candidate[i] = -1;
        for (int i = 0; i < card_pool_cap; i++)
                card_stack[i] = 0;
        pickup_total_ = 0;
}

//当前候选数量
int Progression_System::candidate_num(void) const
{
        return candidate_num_;
}

//第 index 张候选卡
const upgrade_card* Progression_System::candidate_info(int index) const
{
        //越界或空位返回空指针
        if (index < 0 || index >= candidate_num_)
                return nullptr;
        return card_of(candidate[index]);
}

//第 index 张候选卡在卡池中的下标
int Progression_System::candidate_card(int index) const
{
        if (index < 0 || index >= candidate_num_)
                return -1;
        return candidate[index];
}

//应用第 index 张候选卡
void Progression_System::apply_pick(int index, Entity_Store& store)
{
        //越界或无候选则忽略
        if (index < 0 || index >= candidate_num_)
                return;

        int card_index = candidate[index];
        if (card_of(card_index) == nullptr)
                return;

        //落地效果并记录叠加次数
        apply_card(card_index, store);

        //消耗一次待选并清空候选
        progression& prog = store.hero().prog;
        if (prog.pending_picks > 0)
                prog.pending_picks--;
        candidate_num_ = 0;
        for (int i = 0; i < candidate_count; i++)
                candidate[i] = -1;

        //若仍待选（连升多级尚未选完），立即抽取下一组：
        //否则升级浮层在"无候选"的这一帧会消失，画面闪断一次
        if (prog.pending_picks > 0)
                roll_candidates(store);
}

//本局累计拾取颗数
int Progression_System::pickup_total(void) const
{
        return pickup_total_;
}

//吸收掉落物
int Progression_System::absorb(Entity_Store& store)
{
        player& hero = store.hero();

        //拾取判定半径基准 = 玩家半径 x 卡修饰 x 设置倍率（再加掉落物自身半径）
        float reach_base = hero.radius * hero.stats.pickup_radius_mul()
                * config::get().progression.pickup_radius_mul;

        //本帧吸收的经验合计与待卸载编号
        int gain = 0;
        vector<uint64_t> taken;

        for (drop& d : store.drops())
        {
                //圆-圆相交（比较距离平方，免开方）
                float reach = reach_base + d.radius;
                vec2 diff = d.pos - hero.pos;
                if (diff.length_sq() > reach * reach)
                        continue;

                gain += d.value;
                taken.push_back(d.id);

                //记录最近一次吸收位置（供拾取表现的载荷使用）
                last_pickup_pos = d.pos;
        }

        //无吸收则结束
        if (taken.empty())
                return 0;

        //统一卸载（遍历中不卸载，避免与索引回收互相干扰）
        for (uint64_t id : taken)
                store.unload_drop(id);

        pickup_total_ += static_cast<int>(taken.size());

        //经验倍率 = 卡修饰 x 设置倍率（四舍五入，至少为 0）
        float mul = hero.stats.xp_gain_mul() * config::get().progression.xp_gain_mul;
        int final_gain = static_cast<int>(lround(static_cast<double>(gain) * mul));
        if (final_gain < 0)
                final_gain = 0;

        return final_gain;
}

//升级判定
void Progression_System::check_level_up(Entity_Store& store)
{
        progression& prog = store.hero().prog;

        //需求未初始化则补算（安全兜底：xp_need<=0 会让 while 变成死循环）
        if (prog.xp_need <= 0)
                prog.xp_need = xp_need_for(prog.level + 1);

        //逐级扣减：单帧大额经验可连升多级，升级次数累加不丢弃
        while (prog.xp >= prog.xp_need && prog.level < setting::level_cap)
        {
                prog.xp -= prog.xp_need;
                prog.level++;
                prog.level_up_total++;
                prog.pending_picks++;
                prog.xp_need = xp_need_for(prog.level + 1);

                publish_level_up(prog.level, prog.level_up_total);
        }

        //满级后经验不再累积
        if (prog.level >= setting::level_cap)
                prog.xp = 0;
}

//抽取候选
void Progression_System::roll_candidates(Entity_Store& store)
{
        //已有候选则保持（避免每帧刷新候选导致玩家看到的卡面抖动）
        if (candidate_num_ > 0)
                return;

        //无待选则不需要候选
        if (store.hero().prog.pending_picks <= 0)
                return;

        //收集尚未叠满的卡
        vector<int> eligible;
        for (int i = 0; i < pool_size(); i++)
        {
                const upgrade_card* c = card_of(i);
                if (c == nullptr)
                        continue;
                if (card_stack[i] >= c->max_stack)
                        continue;
                eligible.push_back(i);
        }

        //全部叠满则本帧不给候选
        if (eligible.empty())
                return;

        //洗牌式抽取互不重复的候选
        int n = 0;
        while (n < candidate_count && !eligible.empty())
        {
                int pick = static_cast<int>(rng(0, static_cast<int64_t>(eligible.size()) - 1));
                candidate[n] = eligible[static_cast<size_t>(pick)];
                eligible.erase(eligible.begin() + pick);
                n++;
        }
        candidate_num_ = n;
}

//升到 next_level 所需经验
int Progression_System::xp_need_for(int next_level) const
{
        //指数自 0 起：1 -> 2 级取基础值，之后按几何增长
        float exponent = static_cast<float>(next_level - 2);
        float base = setting::xp_need_base * pow(setting::xp_need_growth, exponent)
                * config::get().progression.xp_need_scale;

        int need = static_cast<int>(lround(static_cast<double>(base)));
        if (need < 1)
                need = 1;

        return need;
}

//应用一张卡
void Progression_System::apply_card(int card_index, Entity_Store& store)
{
        const upgrade_card* c = card_of(card_index);
        if (c == nullptr)
                return;

        player& hero = store.hero();

        switch (c->effect)
        {
        case card_effect::damage:
                hero.stats.damage_mul_add += c->value;
                break;
        case card_effect::fire_rate:
                hero.stats.fire_rate_mul_add += c->value;
                break;
        case card_effect::move_speed:
                hero.stats.speed_mul_add += c->value;
                break;
        case card_effect::max_hp:
        {
                int add = static_cast<int>(lround(static_cast<double>(c->value)));
                hero.stats.max_hp_add += add;
                //上限与当前生命同步抬升：升级同时回一份等量生命，正反馈更直观
                hero.max_hp += add;
                hero.hp += add;
                break;
        }
        case card_effect::multishot:
                hero.stats.bullet_count_add += static_cast<int>(lround(static_cast<double>(c->value)));
                break;
        case card_effect::pierce:
                hero.stats.pierce_add += static_cast<int>(lround(static_cast<double>(c->value)));
                break;
        case card_effect::crit_chance:
                hero.stats.crit_chance += c->value;
                //概率夹到 [0,1]
                if (hero.stats.crit_chance > 1.0f)
                        hero.stats.crit_chance = 1.0f;
                if (hero.stats.crit_chance < 0.0f)
                        hero.stats.crit_chance = 0.0f;
                break;
        case card_effect::crit_mul:
                hero.stats.crit_mul_add += c->value;
                break;
        case card_effect::pickup:
                hero.stats.pickup_radius_mul_add += c->value;
                break;
        case card_effect::xp_gain:
                hero.stats.xp_gain_mul_add += c->value;
                break;
        default:
                break;
        }

        //记录叠加次数（供上限判定）
        if (card_index >= 0 && card_index < card_pool_cap)
                card_stack[card_index]++;
}

//按池内下标取卡
const upgrade_card* Progression_System::card_of(int card_index) const
{
        if (card_index < 0 || card_index >= pool_size())
                return nullptr;
        return &card_pool[card_index];
}

//静态卡池条目数
int Progression_System::pool_size(void)
{
        return card_pool_count;
}

//发布升级事件
void Progression_System::publish_level_up(int level, int level_up_total)
{
        shared_ptr<SilverEngine::Event> evt = node.build_event(event_category_progression,
                event_tag_level_up);

        //引擎 build 内部 new(nothrow)，分配失败返回空指针，必须判空
        if (evt == nullptr)
                return;

        evt->config[event_field_level] = level;
        evt->config[event_field_level_up_total] = level_up_total;

        node.send(evt);
}

//发布拾取事件
void Progression_System::publish_pickup(int gain, int total, const vec2& pos)
{
        shared_ptr<SilverEngine::Event> evt = node.build_event(event_category_progression,
                event_tag_pickup);
        if (evt == nullptr)
                return;

        evt->config[event_field_xp] = gain;
        evt->config[event_field_total] = total;
        //拾取位置一并下发：表现层据此在原地放一小簇闪光
        evt->config[event_field_pos_x] = pos.x;
        evt->config[event_field_pos_y] = pos.y;

        node.send(evt);
}
