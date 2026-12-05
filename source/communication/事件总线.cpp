#include "事件总线.h"
#include "常量表.h"
#include "界面文案.h"

/*
事件总线实现
按引擎《模块架构/事件系统.md》给出的接线顺序完成本地接线

接线顺序硬约束（顺序错则回调静默失效）：
<1>attach_handler_register 最先——Event_Terminal::attach 真正调用的就是它
<2>event_sender_register 次之——模块 send 依赖此通道
<3>event_receiver_register 再次——须先于 attach，否则中转站保存的是终端的入队包装
<4>acl_key_gen 之后——attach/send 均需密钥，未生成则全程锁定并告警
<5>attach 最后——此时接收入口已就位，登记进中转站的事件入口才是实时回调

订阅者持有节点的写法约定：Event_Node 必须是订阅者类的**最后声明成员**，
因为其构造会捕获 this 并在中转站登记回调，若先于其余成员构造，
回调一旦被立即触发就会读到未初始化字段
*/

namespace Stardust_Barrage
{
        //========================================================================
        // 一、事件节点
        //========================================================================

        //接入：注册接入动作、发送通道、接收入口，取密钥并完成订阅
        Event_Node::Event_Node(SilverEngine::Event_Broker& broker, const string& module_name,
                const vector<SilverEngine::Event>& needed_events,
                const function<void(shared_ptr<SilverEngine::Event>)>& handler)
                : module_name(module_name)
        {
                //<1>接入动作最先注册：把中转站的订阅登记接口包装成终端的接入回调
                terminal->bind(SilverEngine::Port_ID::Broker_Attacher,
                        function<void(const string&, const uint64_t&,
                                function<void(shared_ptr<SilverEngine::Event>)>)>(
                                [&broker](const string& name, const uint64_t& key,
                                        function<void(shared_ptr<SilverEngine::Event>)> receiver)
                                {
                                        //登记订阅者编号、接收入口
                                        broker.attach(name, key, receiver);
                                }));

                //<2>发送通道：模块发事件时由终端交回中转站分发
                terminal->bind(SilverEngine::Port_ID::Evt_Sender,
                        function<void(shared_ptr<SilverEngine::Event>)>(
                                [&broker](shared_ptr<SilverEngine::Event> evt)
                                {
                                        //把事件交给中转站，由其按订阅关系分发
                                        broker.receive(evt);
                                }));

                //<3>接收入口：本模块自身的实时事件处理回调
                if (handler != nullptr)
                {
                        terminal->bind(SilverEngine::Port_ID::Evt_Receiver,
                                function<void(shared_ptr<SilverEngine::Event>)>(handler));
                }

                //<4>生成密钥：必须在 attach / send 之前
                const optional<int64_t> generated = terminal.key();
                acl_key = generated.has_value() ? generated.value() : 0;

                //<5>完成接入登记：真正把模块名与接收入口写入中转站
                terminal.attach(module_name, acl_key);

                //<6>登记订阅清单：中转站按 Subscribed_Events/Add 事件建立订阅关系
                if (!needed_events.empty())
                {
                        shared_ptr<SilverEngine::Event> subscribe =
                                terminal.build("Subscribed_Events", "Add");

                        //若事件构造成功
                        if (subscribe != nullptr)
                        {
                                nlohmann::json events = nlohmann::json::array();
                                for (const SilverEngine::Event& item : needed_events)
                                {
                                        events.push_back({
                                                { "category", item.category },
                                                { "tag", item.tag } });
                                }

                                subscribe->config["object"] = module_name;
                                subscribe->config["acl_key"] = static_cast<uint64_t>(acl_key);
                                subscribe->config["subscribed_events"] = events;

                                //订阅事件不经中转站分发，直接交给其处理入口
                                broker.process(subscribe);
                        }
                }
        }

        //构造事件（发送者即本节点模块名）
        shared_ptr<SilverEngine::Event> Event_Node::build_event(const string& category, const string& tag)
        {
                //目标留空表示广播；发起者填本模块名，使中转站能排除发起者自身
                return terminal.build(module_name, string(), category, tag);
        }

        //发送事件
        bool Event_Node::send(shared_ptr<SilverEngine::Event> evt)
        {
                //经终端发送通道交给中转站
                return terminal.send(evt, acl_key);
        }

        //模块名
        const string& Event_Node::name(void) const
        {
                return module_name;
        }

        //========================================================================
        // 二、计分板
        //========================================================================

        //接入事件总线
        Score_Board::Score_Board(SilverEngine::Event_Broker& broker)
                : node(broker, "Score_Board",
                        { SilverEngine::Event("", "", event_category_combat, event_tag_death) },
                        [this](shared_ptr<SilverEngine::Event> evt) { on_event(evt); })
        {
                //订阅清单只有死亡事件：得分与击杀数均由死亡载荷给出
        }

        //总得分
        int Score_Board::score(void) const
        {
                return score_num;
        }

        //小兵击杀数
        int Score_Board::normal_killed(void) const
        {
                return normal_kill_num;
        }

        //精英击杀数
        int Score_Board::elite_killed(void) const
        {
                return elite_kill_num;
        }

        //首领击杀数
        int Score_Board::boss_killed(void) const
        {
                return boss_kill_num;
        }

        //当前连击数
        int Score_Board::combo(void) const
        {
                return combo_num;
        }

        //本局最高连击
        int Score_Board::combo_best(void) const
        {
                return combo_best_num;
        }

        //推进一帧：连击窗口计时衰减
        void Score_Board::tick(float dt)
        {
                //无连击时无需计时
                if (combo_num <= 0)
                        return;

                combo_timer -= dt;

                //窗口到期即连击清零（下一次击杀将重新从 1 起算）
                if (combo_timer <= 0.0f)
                {
                        combo_timer = 0.0f;
                        combo_num = 0;
                }
        }

        //复位
        void Score_Board::reset(void)
        {
                score_num = 0;
                normal_kill_num = 0;
                elite_kill_num = 0;
                boss_kill_num = 0;
                combo_num = 0;
                combo_best_num = 0;
                combo_timer = 0.0f;
        }

        //事件处理
        void Score_Board::on_event(shared_ptr<SilverEngine::Event> evt)
        {
                //空事件与空载荷一律忽略
                if (evt == nullptr || !evt->config.is_object())
                        return;

                //死亡事件：按得分字段累加，并按目标类型区分击杀计数
                if (evt->tag == event_tag_death)
                {
                        /*
                        连击：每次击杀先累加连击并重置窗口，再按连击层数给得分加成
                        <1>首杀时连击为 1，加成倍率恰为 1.0（不改变单杀的得分口径）
                        <2>层数计入加成时夹到 combo_bonus_cap，避免长连把得分推到失真的量级
                        */
                        combo_num++;
                        if (combo_num > combo_best_num)
                                combo_best_num = combo_num;
                        combo_timer = setting::combo_window;

                        int bonus_stack = combo_num - 1;
                        if (bonus_stack > setting::combo_bonus_cap)
                                bonus_stack = setting::combo_bonus_cap;

                        float mul = 1.0f + static_cast<float>(bonus_stack)
                                * setting::combo_bonus_per;

                        int base = evt->config.value(event_field_score, 0);
                        score_num += static_cast<int>(lround(static_cast<double>(base) * mul));

                        //载荷未标注类型时按小兵处理
                        string kind = evt->config.value(event_field_target_kind, string("normal"));
                        if (kind == "elite")
                                elite_kill_num++;
                        else if (kind == "boss")
                                boss_kill_num++;
                        else
                                normal_kill_num++;
                }
        }

        //========================================================================
        // 三、战斗统计
        //========================================================================

        //接入事件总线
        Combat_Stats::Combat_Stats(SilverEngine::Event_Broker& broker)
                : node(broker, "Combat_Stats",
                        { SilverEngine::Event("", "", event_category_combat, event_tag_hit),
                          SilverEngine::Event("", "", event_category_combat, event_tag_death),
                          SilverEngine::Event("", "", event_category_combat, event_tag_wave),
                          SilverEngine::Event("", "", event_category_combat, event_tag_boss_phase),
                          SilverEngine::Event("", "", event_category_progression, event_tag_level_up) },
                        [this](shared_ptr<SilverEngine::Event> evt) { on_event(evt); })
        {
                //订阅命中、死亡、波次、首领阶段、升级五类事件
        }

        //累计命中次数
        int Combat_Stats::hit_count(void) const
        {
                return hits;
        }

        //累计造成伤害
        int Combat_Stats::damage_dealt(void) const
        {
                return damage;
        }

        //累计击杀
        int Combat_Stats::kill_count(void) const
        {
                return kills;
        }

        //当前波次
        int Combat_Stats::wave(void) const
        {
                return wave_num;
        }

        //累计升级次数
        int Combat_Stats::level_up_count(void) const
        {
                return level_ups;
        }

        //最近一次首领阶段
        int Combat_Stats::boss_phase(void) const
        {
                return boss_phase_num;
        }

        //复位
        void Combat_Stats::reset(void)
        {
                hits = 0;
                damage = 0;
                kills = 0;
                wave_num = 0;
                level_ups = 0;
                boss_phase_num = 0;
        }

        //事件处理
        void Combat_Stats::on_event(shared_ptr<SilverEngine::Event> evt)
        {
                //空事件与空载荷一律忽略
                if (evt == nullptr || !evt->config.is_object())
                        return;

                //命中事件：累加命中次数与实际伤害
                if (evt->tag == event_tag_hit)
                {
                        hits++;
                        damage += evt->config.value(event_field_damage, 0);
                }
                //死亡事件：累加击杀数
                else if (evt->tag == event_tag_death)
                        kills++;
                //波次事件：记录当前波次编号
                else if (evt->tag == event_tag_wave)
                        wave_num = evt->config.value(event_field_wave, 0);
                //首领阶段事件：记录阶段号（+1 使 0 保持"尚未切换"语义）
                else if (evt->tag == event_tag_boss_phase)
                        boss_phase_num = evt->config.value(event_field_phase, 0) + 1;
                //升级事件：累加升级次数
                else if (evt->tag == event_tag_level_up)
                        level_ups++;
        }

        //========================================================================
        // 四、界面提示
        //========================================================================

        //接入事件总线
        Hud_Notice::Hud_Notice(SilverEngine::Event_Broker& broker)
                : node(broker, "Hud_Notice",
                        { SilverEngine::Event("", "", event_category_combat, event_tag_death),
                          SilverEngine::Event("", "", event_category_combat, event_tag_wave),
                          SilverEngine::Event("", "", event_category_combat, event_tag_hurt),
                          SilverEngine::Event("", "", event_category_combat, event_tag_boss_spawn),
                          SilverEngine::Event("", "", event_category_combat, event_tag_boss_phase),
                          SilverEngine::Event("", "", event_category_progression, event_tag_level_up) },
                        [this](shared_ptr<SilverEngine::Event> evt) { on_event(evt); })
        {
                //订阅死亡、波次、受击、首领出场、首领阶段、升级六类事件
        }

        //推进时间：淘汰过期提示
        void Hud_Notice::advance(float dt)
        {
                //逐条倒计时
                for (notice& item : notice_list)
                        item.life -= dt;

                //移除已过期的提示
                erase_if(notice_list, [](const notice& item) { return item.life <= 0.0f; });
        }

        //当前提示列表
        const vector<Hud_Notice::notice>& Hud_Notice::notices(void) const
        {
                return notice_list;
        }

        //清空
        void Hud_Notice::clear(void)
        {
                notice_list.clear();
        }

        //事件处理
        void Hud_Notice::on_event(shared_ptr<SilverEngine::Event> evt)
        {
                //空事件与空载荷一律忽略
                if (evt == nullptr || !evt->config.is_object())
                        return;

                //死亡事件：仅精英与首领给提示，小兵击杀过于频繁不打扰玩家
                if (evt->tag == event_tag_death)
                {
                        string kind = evt->config.value(event_field_target_kind, string("normal"));
                        if (kind == "elite")
                                push(text::notice_elite_down);
                        else if (kind == "boss")
                                push(text::notice_boss_down);
                }
                //波次事件：提示新一波来袭
                else if (evt->tag == event_tag_wave)
                {
                        char buffer[128];
                        std::snprintf(buffer, sizeof(buffer), text::notice_wave,
                                static_cast<int>(evt->config.value(event_field_wave, 0)));
                        push(buffer);
                }
                //受击事件：提示剩余生命
                else if (evt->tag == event_tag_hurt)
                {
                        char buffer[128];
                        std::snprintf(buffer, sizeof(buffer), text::notice_hurt,
                                static_cast<int>(evt->config.value(event_field_hp, 0)));
                        push(buffer);
                }
                //首领出场：提示并作为"硬仗开始"的信号
                else if (evt->tag == event_tag_boss_spawn)
                {
                        push(text::notice_boss_spawn);
                }
                //首领阶段切换：提示进入第几阶段（阶段号 0 起，显示用 +1）
                else if (evt->tag == event_tag_boss_phase)
                {
                        char buffer[128];
                        std::snprintf(buffer, sizeof(buffer), text::notice_boss_phase,
                                static_cast<int>(evt->config.value(event_field_phase, 0)) + 1);
                        push(buffer);
                }
                //升级事件：提示当前等级
                else if (evt->tag == event_tag_level_up)
                {
                        char buffer[128];
                        std::snprintf(buffer, sizeof(buffer), text::notice_level_up,
                                static_cast<int>(evt->config.value(event_field_level, 1)));
                        push(buffer);
                }
        }

        //追加提示
        void Hud_Notice::push(const string& text)
        {
                //同文案已存在则仅刷新计时，避免短时间刷屏
                for (notice& item : notice_list)
                {
                        if (item.text == text)
                        {
                                item.life = setting::notice_life;
                                return;
                        }
                }

                //新提示置于列表首（最新在上），超出上限则丢弃最旧一条
                notice_list.insert(notice_list.begin(), notice{ text, setting::notice_life });
                if (static_cast<int>(notice_list.size()) > setting::notice_cap)
                        notice_list.pop_back();
        }
}