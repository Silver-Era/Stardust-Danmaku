#ifndef 星屑弹幕_事件总线_H
#define 星屑弹幕_事件总线_H

#include "../foundation/前置头文件包含.h"
#include "../foundation/公共类型.h"

/*
事件总线
接入引擎层 Event_Terminal + Event_Broker，并以三类订阅者消费事件

引擎事件系统接入顺序（读文档得出的硬事实，顺序错则回调不生效）：
<1>attach_handler 必须最先注册，它是 attach 的真正落点（内部转发 Event_Broker::attach）
<2>event_receiver 必须在 attach 之前注册，否则中转站保存的是"入队"包装，
   之后注册的实时回调不会自动更新
<3>acl_key_gen 必须在任何需要密钥的操作之前调用，否则终端全程锁定并告警
<4>Event_Broker::receive 会排除发起者本人（按 sender_object 在册编号比对），
   故事件应带非空 sender_object；category 与 tag 为空的事件被直接丢弃

分工：
战斗系统只负责"发事件"，计分板/战斗统计/界面提示只负责"订阅"，
三者互不持有指针——事件的解耦价值即体现在此
*/

namespace Stardust_Barrage
{
        //========================================================================
        // 一、事件节点：一个模块与事件总线的完整接线单元
        //========================================================================

        //事件节点
        class Event_Node
        {
        public:
                //接入：注册接入动作、发送通道、接收入口，取密钥并完成订阅
                Event_Node(SilverEngine::Event_Broker& broker, const string& module_name,
                        const vector<SilverEngine::Event>& needed_events,
                        const function<void(shared_ptr<SilverEngine::Event>)>& handler);

                //禁止拷贝（终端不可拷贝，含 unique_ptr 成员）
                Event_Node(const Event_Node&) = delete;
                Event_Node& operator=(const Event_Node&) = delete;

                //构造事件（发送者即本节点模块名）
                shared_ptr<SilverEngine::Event> build_event(const string& category, const string& tag);
                //发送事件
                bool send(shared_ptr<SilverEngine::Event> evt);

                //模块名
                const string& name(void) const;

        private:
                //事件终端
                SilverEngine::Event_Terminal terminal;
                //密钥
                int64_t acl_key = 0;
                //模块名
                string module_name;
        };

        //========================================================================
        // 二、订阅者一：计分板（逻辑层，只认得分与击杀数）
        //========================================================================

        /*
        计分板
        <1>只认得分与击杀数，并按"连击"给得分加成
        <2>连击需要按时间衰减，故除事件回调外还提供 tick(dt)；
           调用点只有一处——系统层的帧推进（保证"每帧规则"仍集中在系统层）
        */
        class Score_Board
        {
        public:
                //接入事件总线
                explicit Score_Board(SilverEngine::Event_Broker& broker);

                //总得分（含连击加成）
                int score(void) const;
                //小兵击杀数
                int normal_killed(void) const;
                //精英击杀数
                int elite_killed(void) const;
                //首领击杀数
                int boss_killed(void) const;
                //当前连击数（0 表示无连击）
                int combo(void) const;
                //本局最高连击
                int combo_best(void) const;

                //推进一帧：连击窗口计时衰减，超时清零
                void tick(float dt);

                //复位
                void reset(void);

        private:
                //事件处理
                void on_event(shared_ptr<SilverEngine::Event> evt);

                //总得分
                int score_num = 0;
                //小兵击杀数
                int normal_kill_num = 0;
                //精英击杀数
                int elite_kill_num = 0;
                //首领击杀数
                int boss_kill_num = 0;
                //当前连击数
                int combo_num = 0;
                //本局最高连击
                int combo_best_num = 0;
                //连击剩余保持时间（秒；归零即连击清零）
                float combo_timer = 0.0f;

                //事件节点（必须最后声明：其构造会捕获 this 并注册回调）
                Event_Node node;
        };

        //========================================================================
        // 三、订阅者二：战斗统计（统计层，只记录数值，不参与玩法）
        //========================================================================

        //战斗统计
        class Combat_Stats
        {
        public:
                //接入事件总线
                explicit Combat_Stats(SilverEngine::Event_Broker& broker);

                //累计命中次数
                int hit_count(void) const;
                //累计造成伤害
                int damage_dealt(void) const;
                //累计击杀
                int kill_count(void) const;
                //当前波次
                int wave(void) const;
                //累计升级次数
                int level_up_count(void) const;
                //最近一次首领阶段（0 表示尚未有首领进入阶段切换）
                int boss_phase(void) const;
                //复位
                void reset(void);

        private:
                //事件处理
                void on_event(shared_ptr<SilverEngine::Event> evt);

                //累计命中次数
                int hits = 0;
                //累计伤害
                int damage = 0;
                //累计击杀
                int kills = 0;
                //当前波次
                int wave_num = 0;
                //累计升级次数
                int level_ups = 0;
                //最近一次首领阶段
                int boss_phase_num = 0;

                //事件节点（最后声明）
                Event_Node node;
        };

        //========================================================================
        // 四、订阅者三：界面提示（presentation，滚动提示文本）
        //     提示文案取自 foundation/界面文案.h，与其余界面文本同源；
        //     字形由 presentation/字体.h 统一提供（微软雅黑，含中文字形）
        //========================================================================

        //界面提示
        class Hud_Notice
        {
        public:
                //接入事件总线
                explicit Hud_Notice(SilverEngine::Event_Broker& broker);

                //提示条目
                struct notice
                {
                        //文本
                        string text{};
                        //剩余显示时间（秒）
                        float life = 0.0f;
                };

                //推进时间：淘汰过期提示
                void advance(float dt);
                //当前提示列表
                const vector<notice>& notices(void) const;
                //清空
                void clear(void);

        private:
                //事件处理
                void on_event(shared_ptr<SilverEngine::Event> evt);
                //追加提示
                void push(const string& text);

                //提示列表
                vector<notice> notice_list{};

                //事件节点（最后声明）
                Event_Node node;
        };
}

#endif