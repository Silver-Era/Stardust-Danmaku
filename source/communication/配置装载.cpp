#include "配置装载.h"
#include "事件总线.h"
#include "公共类型.h"
#include "设置数据.h"

/*
配置装载实现

接线顺序（顺序错则回调静默失效）：
<1>先建本模块的 Event_Node —— 它内部依次注册 attach_handler / event_sender /
   event_receiver，最后 attach；至此本模块名已写入中转站的在册表，
   引擎侧的定向投递与"接收者存在性检查"才有落点
<2>再建引擎 Config_Loader（构造时自行生成密钥），并**长期持有**：
   中转站里保存着指向其终端的回调，函数返回即析构会让该指针悬空
<3>把它终端的四个接口接到同一台中转站上：
       接入动作（attach_handler）→ 中转站 attach
       发送通道（单事件 / 多事件）→ 中转站 receive
       交互通道（interactor）→ 中转站 process（新增：供接收者存在性检查）
<4>loader.attach() 完成订阅：Belived_Root·Load / Belived_Root·Unload /
   Route·load / Config·load
<5>本模块发 Belived_Root·Load 事件（载荷 {route, config}）：
   引擎随即扫描该可信根下的路由文件，并按脏标记定向投递 Config·Load

为什么需要 send / interact 两套：
引擎投递配置走"发送通道"，而投递前的"接收者是否存在"走"交互通道"，缺一则哑。

为什么装载后不析构 loader：
本作路由只有一份、只在启动时装载一次，卸载并非必需；长期持有可保证中转站内的
回调指针始终有效，也为将来"设置界面请求重载配置"留出入口。

编码说明：
配置文件路径含中文，std::filesystem::path 与 std::string 互转时会走本地编码，
故对外输出路径一律经 u8string 中转，保证控制台看到的是可读中文而非乱码。
*/

namespace Stardust_Barrage::config
{
        namespace
        {
                //本模块在中转站中的名字（必须与 assets/config/route/设置路由.json 的 object 字段一致）
                constexpr const char* settings_module = "Stardust_Barrage_Settings";
                //配置文件相对可执行文件目录的路径（亦是路由文件里的 config_path）
                constexpr const char* settings_relative = "assets/config/设置.json";
                //配置可信根——索引目录（引擎递归扫描此处找路由文件）
                constexpr const char* settings_route_dir = "assets/config/route";
                //配置可信根——配置目录（路由文件里 config_path 必须落在它之下）
                constexpr const char* settings_config_dir = "assets/config";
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
                //引擎配置加载器：中转站内保存着指向其终端的回调，故同样须存活到程序结束
                unique_ptr<engine::Config_Loader> loader_holder;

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
                                out.combat.aim_mode = group.value("aim_mode",
                                        out.combat.aim_mode);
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
                                out.render.damage_number = group.value("damage_number",
                                        out.render.damage_number);
                                out.render.fps_limit = group.value("fps_limit",
                                        out.render.fps_limit);
                                out.render.minimap = group.value("minimap", out.render.minimap);
                                out.render.model_detail = group.value("model_detail",
                                        out.render.model_detail);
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

                        //成长组
                        if (source.contains("progression") && source["progression"].is_object())
                        {
                                const nlohmann::json& group = source["progression"];
                                out.progression.xp_gain_mul = group.value("xp_gain_mul",
                                        out.progression.xp_gain_mul);
                                out.progression.xp_need_scale = group.value("xp_need_scale",
                                        out.progression.xp_need_scale);
                                out.progression.pickup_radius_mul = group.value("pickup_radius_mul",
                                        out.progression.pickup_radius_mul);
                                out.progression.boss_wave_interval = group.value("boss_wave_interval",
                                        out.progression.boss_wave_interval);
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
                                { "weapon_damage", value.combat.weapon_damage },
                                { "aim_mode", value.combat.aim_mode }
                        };

                        out["render"] = {
                                { "screen_shake", value.render.screen_shake },
                                { "bullet_trail", value.render.bullet_trail },
                                { "hit_particle", value.render.hit_particle },
                                { "show_fps", value.render.show_fps },
                                { "terrain_detail", value.render.terrain_detail },
                                { "damage_number", value.render.damage_number },
                                { "fps_limit", value.render.fps_limit },
                                { "minimap", value.render.minimap },
                                { "model_detail", value.render.model_detail }
                        };

                        out["window"] = {
                                { "fullscreen", value.window.fullscreen },
                                { "resolution_index", value.window.resolution_index },
                                { "view_zoom", value.window.view_zoom }
                        };

                        out["progression"] = {
                                { "xp_gain_mul", value.progression.xp_gain_mul },
                                { "xp_need_scale", value.progression.xp_need_scale },
                                { "pickup_radius_mul", value.progression.pickup_radius_mul },
                                { "boss_wave_interval", value.progression.boss_wave_interval }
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
                void on_config_event(shared_ptr<engine::Event> evt)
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

                //<1>本模块先在册：使引擎事件成为定向投递，直送 on_config_event，
                //并使引擎的"接收者存在性检查"能查到本模块
                node_holder = make_unique<Event_Node>(broker, settings_module,
                        vector<engine::Event>{
                                engine::Event("", "", event_category_config, event_tag_load) },
                        function<void(shared_ptr<engine::Event>)>(
                                [](shared_ptr<engine::Event> evt) { on_config_event(evt); }));

                //<2>引擎配置加载器（长期持有，见文件头说明）
                loader_holder = make_unique<engine::Config_Loader>();

                //<3>把加载器的终端接口接到本作中转站
                //接入动作：Event_Terminal::attach 的真正落点
                loader_holder->event_terminal->attach_handler_register(
                        function<void(const string&, const vector<engine::Event>&,
                                function<void(shared_ptr<engine::Event>)>)>(
                                [&broker](const string& name, const vector<engine::Event>& events,
                                        function<void(shared_ptr<engine::Event>)> entry)
                                {
                                        broker.attach(name, events, entry);
                                }));

                //发送通道（单事件）
                loader_holder->event_terminal->event_sender_register(
                        function<void(shared_ptr<engine::Event>)>(
                                [&broker](shared_ptr<engine::Event> evt)
                                {
                                        broker.receive(evt);
                                }));

                //发送通道（多事件）：引擎投递配置走的就是这一条
                loader_holder->event_terminal->event_sender_register(
                        function<void(vector<shared_ptr<engine::Event>>)>(
                                [&broker](vector<shared_ptr<engine::Event>> events)
                                {
                                        broker.receive(events);
                                }));

                //交互通道：接收者存在性检查走这一条（缺则不投递）
                loader_holder->event_terminal->event_interactor_register(
                        function<shared_ptr<engine::Event>(shared_ptr<engine::Event>)>(
                                [&broker](shared_ptr<engine::Event> evt)
                                {
                                        return broker.process(evt);
                                }));

                //<4>完成订阅登记（内部注册事件接收入口并 attach）
                loader_holder->attach();

                //<5>投递可信根：登记 assets/config 下的索引目录与配置目录，
                //引擎随即递归扫描索引目录、解析路由文件并投递配置
                shared_ptr<engine::Event> root = node_holder->build_event("Belived_Root", "Load");
                if (root != nullptr)
                {
                        root->config["route"] = string(settings_route_dir);
                        root->config["config"] = string(settings_config_dir);
                        node_holder->send(root);
                }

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