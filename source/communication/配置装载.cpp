#include "配置装载.h"
#include "事件总线.h"
#include "公共类型.h"
#include "设置数据.h"

/*
配置装载实现

接线顺序与 事件总线.h 所述一致（顺序错则回调静默失效）：
<1>先建本模块的 Event_Node —— 它内部依次注册 attach_handler / event_sender /
   event_receiver，最后 attach；至此本模块名已写入中转站的在册表，
   引擎侧的定向投递才有落点
<2>再建引擎 Config_Loader —— 它构造时自行生成密钥
<3>把它的终端接口接到同一台中转站上（接入动作 + 发送通道单/多两套重载）
<4>最后 act() 触发扫描

为什么发送通道要注册两套：
Config_Loader::act() 用的是 send({evt}, key) 多事件重载，
但单事件重载同样可能被将来使用，两套一并接上可避免"换条路就哑掉"。

编码说明：
配置文件路径含中文，std::filesystem::path 与 std::string 互转时会走本地编码，
故对外输出路径一律经 u8string 中转，保证控制台看到的是可读中文而非乱码。
*/

namespace Stardust_Barrage::config
{
        namespace
        {
                //本模块在中转站中的名字（必须与 assets/config/route/设置路由.json 的 module 字段一致）
                constexpr const char* settings_module = "Stardust_Barrage_Settings";
                //配置文件相对可执行文件目录的路径（亦是路由文件里的 config_path）
                constexpr const char* settings_relative = "assets/config/设置.json";
                //延迟写回间隔（秒）：连续拖动滑条只产生一次落盘
                constexpr float write_delay = 0.4f;

                //本次装载是否真的收到配置事件
                bool received = false;
                //是否处于"已改动待写回"状态
                bool dirty = false;
                //距上次改动累计的时间（秒）
                float since_change = 0.0f;

                //配置接收节点：中转站内保存着它的回调，故须存活到程序结束
                unique_ptr<Event_Node> node_holder;

                //配置文件的绝对路径
                std::filesystem::path settings_path(void)
                {
                        return engine::Engine_Env::absolute_path_get(string(settings_relative));
                }

                //路径转可读字符串（经 u8string 中转，避免中文路径按本地编码输出成乱码）
                string path_to_text(const std::filesystem::path& value)
                {
                        u8string text = value.u8string();
                        return string(reinterpret_cast<const char*>(text.data()), text.size());
                }

                //JSON → 设置（缺字段与类型不符一律沿用默认值）
                settings parse(const nlohmann::json& source)
                {
                        settings out{};

                        //难度组
                        if (source.contains("difficulty") && source["difficulty"].is_object())
                        {
                                const nlohmann::json& group = source["difficulty"];
                                out.difficulty.spawn_rate_base = group.value("spawn_rate_base",
                                        out.difficulty.spawn_rate_base);
                                out.difficulty.spawn_rate_growth = group.value("spawn_rate_growth",
                                        out.difficulty.spawn_rate_growth);
                                out.difficulty.elite_chance = group.value("elite_chance",
                                        out.difficulty.elite_chance);
                                out.difficulty.enemy_cap = group.value("enemy_cap",
                                        out.difficulty.enemy_cap);
                        }

                        //战斗组
                        if (source.contains("combat") && source["combat"].is_object())
                        {
                                const nlohmann::json& group = source["combat"];
                                out.combat.player_speed = group.value("player_speed",
                                        out.combat.player_speed);
                                out.combat.player_hp = group.value("player_hp", out.combat.player_hp);
                                out.combat.weapon_cooldown = group.value("weapon_cooldown",
                                        out.combat.weapon_cooldown);
                                out.combat.weapon_damage = group.value("weapon_damage",
                                        out.combat.weapon_damage);
                        }

                        //渲染组
                        if (source.contains("render") && source["render"].is_object())
                        {
                                const nlohmann::json& group = source["render"];
                                out.render.screen_shake = group.value("screen_shake",
                                        out.render.screen_shake);
                                out.render.bullet_trail = group.value("bullet_trail",
                                        out.render.bullet_trail);
                                out.render.hit_particle = group.value("hit_particle",
                                        out.render.hit_particle);
                                out.render.show_fps = group.value("show_fps", out.render.show_fps);
                                out.render.terrain_detail = group.value("terrain_detail",
                                        out.render.terrain_detail);
                        }

                        //窗口组
                        if (source.contains("window") && source["window"].is_object())
                        {
                                const nlohmann::json& group = source["window"];
                                out.window.fullscreen = group.value("fullscreen",
                                        out.window.fullscreen);
                                out.window.resolution_index = group.value("resolution_index",
                                        out.window.resolution_index);
                                out.window.view_zoom = group.value("view_zoom", out.window.view_zoom);
                        }

                        return out;
                }

                //设置 → JSON（键名与结构体字段同名，便于人工比对）
                nlohmann::json compose(const settings& value)
                {
                        nlohmann::json out;

                        out["difficulty"] = {
                                { "spawn_rate_base", value.difficulty.spawn_rate_base },
                                { "spawn_rate_growth", value.difficulty.spawn_rate_growth },
                                { "elite_chance", value.difficulty.elite_chance },
                                { "enemy_cap", value.difficulty.enemy_cap }
                        };

                        out["combat"] = {
                                { "player_speed", value.combat.player_speed },
                                { "player_hp", value.combat.player_hp },
                                { "weapon_cooldown", value.combat.weapon_cooldown },
                                { "weapon_damage", value.combat.weapon_damage }
                        };

                        out["render"] = {
                                { "screen_shake", value.render.screen_shake },
                                { "bullet_trail", value.render.bullet_trail },
                                { "hit_particle", value.render.hit_particle },
                                { "show_fps", value.render.show_fps },
                                { "terrain_detail", value.render.terrain_detail }
                        };

                        out["window"] = {
                                { "fullscreen", value.window.fullscreen },
                                { "resolution_index", value.window.resolution_index },
                                { "view_zoom", value.window.view_zoom }
                        };

                        return out;
                }

                //写回文件（目录不存在则补建）
                bool write_file(const settings& value)
                {
                        std::filesystem::path target = settings_path();

                        //补建目录：首次运行时 assets/config 尚不存在
                        error_code ec;
                        std::filesystem::create_directories(target.parent_path(), ec);
                        if (ec)
                        {
                                cout << format("[config] 创建配置目录失败：{}\n", ec.message());
                                return false;
                        }

                        ofstream file(target);
                        if (!file.is_open())
                        {
                                cout << format("[config] 配置写入失败：{}\n", path_to_text(target));
                                return false;
                        }

                        file << compose(value).dump(4);
                        return true;
                }

                //接收回调：只接受定向投递给本模块的 Config/Load 事件
                void on_config_event(shared_ptr<engine::event> evt)
                {
                        if (evt == nullptr || !evt->config.is_object())
                                return;
                        if (evt->target_object != settings_module)
                                return;

                        settings loaded = parse(evt->config);
                        config::replace(loaded);
                        received = true;

                        cout << format("[config] 经引擎 Config_Loader 装载：{}\n",
                                path_to_text(settings_path()));
                }

                //直接读取文件（引擎链路不可用时的退路）
                bool load_direct(void)
                {
                        std::filesystem::path target = settings_path();

                        ifstream file(target);
                        if (!file.is_open())
                        {
                                cout << format("[config] 配置文件缺失，使用默认设置（{}）\n",
                                        path_to_text(target));
                                return false;
                        }

                        nlohmann::json data;
                        try
                        {
                                file >> data;
                        }
                        catch (const std::exception& e)
                        {
                                cout << format("[config] 配置文件解析失败，使用默认设置：{}\n", e.what());
                                return false;
                        }

                        config::replace(parse(data));
                        cout << format("[config] 直接读取装载：{}\n", path_to_text(target));
                        return true;
                }
        }

        //配置文件绝对路径
        string file_path(void)
        {
                return path_to_text(settings_path());
        }

        //装载设置：先走引擎 Config_Loader，未送达则回退直接读取文件
        bool load(engine::Event_Broker& broker)
        {
                received = false;

                //<1>本模块先在册：使引擎事件成为定向投递，直送 on_config_event
                node_holder = make_unique<Event_Node>(broker, settings_module,
                        vector<engine::event>{
                                engine::event("", "", event_category_config, event_tag_load) },
                        function<void(shared_ptr<engine::event>)>(
                                [](shared_ptr<engine::event> evt) { on_config_event(evt); }));

                //<2>引擎配置加载器
                engine::Config_Loader loader;

                //<3>把加载器的终端接口接到本作中转站
                //接入动作：attach 的真正落点
                loader.event_terminal->attach_handler_register(
                        function<void(const string&, const vector<engine::event>&,
                                function<void(shared_ptr<engine::event>)>)>(
                                [&broker](const string& name, const vector<engine::event>& events,
                                        function<void(shared_ptr<engine::event>)> entry)
                                {
                                        broker.info_register(name, events, entry);
                                }));

                //发送通道（单事件）
                loader.event_terminal->event_sender_register(
                        function<void(shared_ptr<engine::event>)>(
                                [&broker](shared_ptr<engine::event> evt)
                                {
                                        broker.receive(evt);
                                }));

                //发送通道（多事件）：act() 走的就是这一条
                loader.event_terminal->event_sender_register(
                        function<void(vector<shared_ptr<engine::event>>)>(
                                [&broker](vector<shared_ptr<engine::event>> events)
                                {
                                        broker.receive(events);
                                }));

                //<4>执行扫描与派发
                loader.act();

                //引擎链路未把配置送到本模块，退为直接读取
                if (!received)
                {
                        cout << "[config] 引擎装载未送达，回退直接读取\n";
                        return load_direct();
                }

                return true;
        }

        //标记设置已改动
        void mark_dirty(void)
        {
                dirty = true;
                since_change = 0.0f;
        }

        //逐帧推进：延迟到点则写回
        void tick(float dt)
        {
                if (!dirty)
                        return;

                since_change += dt;
                if (since_change < write_delay)
                        return;

                if (write_file(config::get()))
                {
                        cout << format("[config] 设置已写回：{}\n", path_to_text(settings_path()));
                        dirty = false;
                        since_change = 0.0f;
                }
                else
                        //写失败则保持待写状态，下个周期继续尝试
                        since_change = 0.0f;
        }

        //立即写回
        void flush(void)
        {
                if (!dirty)
                        return;

                if (write_file(config::get()))
                        dirty = false;
        }
}