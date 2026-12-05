#include "前置头文件包含.h"
#include "公共类型.h"
#include "常量表.h"
#include "设置数据.h"
#include "世界.h"
#include "实体.h"
#include "事件总线.h"
#include "配置装载.h"
#include "生涯记录.h"
#include "战斗系统.h"
#include "武器.h"
#include "波次系统.h"
#include "Boss系统.h"
#include "成长系统.h"
#include "帧推进.h"
#include "渲染器.h"
#include "界面.h"
#include "设置界面.h"
#include "升级界面.h"
#include "功能自检.h"
#include "视口.h"
#include "界面文案.h"
#include "渲染上下文.h"

/*
主调函数
全工程唯一入口，三种运行方式：

<1>星屑弹幕.exe                 开窗口游玩
<2>星屑弹幕.exe --self-test     无头自检（逻辑正确性）
<3>星屑弹幕.exe --soak <秒>     无头压测（性能指标取数）

逻辑帧序不在此处，而在 帧推进.cpp —— 窗口主循环与无头压测必须走同一份帧序。

窗口与界面：
<1>渲染上下文负责渲染器与原生 UI 的创建 / 帧推进
<2>三维绘制项由渲染器在主循环内登记，界面层在每帧构建 UI 节点后随同帧绘制
<3>键鼠输入由渲染上下文的 SDL 事件回调采集（按键沿在消费后清除）

输入按键：
WASD / 方向键  移动
回车 / 空格    主菜单开始、结算重开
R              结算重开
ESC            主菜单 / 游玩中呼出设置浮层；结算返回主菜单
P              游玩中暂停 / 继续
*/

using namespace Stardust_Barrage;

namespace
{
        //界面会话状态（UI 回调读取；主循环写入）
        struct Ui_State
        {
                //界面对象
                Screen* screen = nullptr;
                Settings_Panel* settings = nullptr;
                Upgrade_Panel* upgrade = nullptr;
                Renderer* renderer = nullptr;
                Progression_System* prog = nullptr;

                //当前阶段与浮层
                game_state state = game_state::menu;
                bool paused = false;
                bool settings_visible = false;
                bool upgrade_visible = false;

                //结算快照
                result_summary result{};

                //界面产生的待处理动作
                settings_action pending_settings = settings_action::none;
                int pending_pick = -1;
                bool quit_requested = false;
        };

        //当前界面会话（UI 回调经此取数据）
        Ui_State* g_ui = nullptr;

        //读取移动输入（返回未归一化的方向分量）
        vec2 read_move_input(void)
        {
                vec2 dir{ 0.0f, 0.0f };

                //水平：A/左 为负，D/右 为正
                if (render_ctx::key_down(SDL_SCANCODE_A) || render_ctx::key_down(SDL_SCANCODE_LEFT))
                        dir.x -= 1.0f;
                if (render_ctx::key_down(SDL_SCANCODE_D) || render_ctx::key_down(SDL_SCANCODE_RIGHT))
                        dir.x += 1.0f;

                //垂直：W/上 为负（屏幕纵坐标向下为正），S/下 为正
                if (render_ctx::key_down(SDL_SCANCODE_W) || render_ctx::key_down(SDL_SCANCODE_UP))
                        dir.y -= 1.0f;
                if (render_ctx::key_down(SDL_SCANCODE_S) || render_ctx::key_down(SDL_SCANCODE_DOWN))
                        dir.y += 1.0f;

                return dir;
        }

        //是否为"确认"按键（开始 / 重开）
        bool confirm_pressed(void)
        {
                return render_ctx::key_pressed(SDL_SCANCODE_RETURN)
                        || render_ctx::key_pressed(SDL_SCANCODE_KP_ENTER)
                        || render_ctx::key_pressed(SDL_SCANCODE_SPACE);
        }

        //设置界面与升级界面都是常驻交互层，需在首帧一并构建
        void ui_frame(void)
        {
                Ui_State& ui = *g_ui;

                //首次构建常驻交互层并预留 HUD 分层（保证浮层始终在 HUD 之上）
                if (render_ctx::ui_layers_begin())
                {
                        ui.settings->build();
                        ui.upgrade->build();
                        render_ctx::ui_layers_end();
                }
                //销毁上一帧的 HUD 节点
                render_ctx::ui_frame_begin();

                if (ui.state == game_state::menu)
                {
                        //主菜单（整屏底色由界面自身铺满）
                        ui.screen->draw_menu(career::get().best_score, career::get().best_wave);
                }
                else
                {
                        //游玩 / 结算：HUD 与提示
                        ui.renderer->draw_hud();

                        if (ui.state == game_state::over)
                                ui.screen->draw_over(ui.result);

                        if (ui.state == game_state::playing && ui.paused)
                                ui.screen->draw_pause();
                }

                //设置浮层（可叠加在任何阶段之上）
                ui.settings->set_visible(ui.settings_visible);
                if (ui.settings_visible)
                {
                        const settings_action action = ui.settings->draw();
                        if (action != settings_action::none)
                                ui.pending_settings = action;
                }

                //升级浮层（优先级最高）
                ui.upgrade->set_visible(ui.upgrade_visible);
                if (ui.upgrade_visible)
                {
                        const int pick = ui.upgrade->draw(*ui.prog);
                        if (pick >= 0)
                                ui.pending_pick = pick;
                }
        }
}

int main(int argc, char** argv)
{
        //---------- 无头模式分支（不创建窗口）----------
        for (int i = 1; i < argc; i++)
        {
                string arg = argv[i];

                //逻辑正确性自检
                if (arg == "--self-test")
                        return self_test::run();

                //性能压测：后随一个可选秒数（缺省 180 秒）
                if (arg == "--soak")
                {
                        int seconds = 180;
                        if (i + 1 < argc)
                                seconds = atoi(argv[i + 1]);
                        return soak::run(seconds);
                }
        }

        //---------- 事件系统（中转站必须先于全部订阅者构造）----------
        SilverEngine::Event_Broker broker;

        //窗口模式不再保留控制台窗口（日志仍会写入，但不再遮挡游戏画面）
        FreeConsole();

        //---------- 设置与生涯记录装载 ----------
        config::load(broker);
        career::load();

        //---------- 渲染上下文与视口 ----------
        if (!render_ctx::init())
        {
                cerr << "[启动失败] 渲染器初始化失败（Vulkan / SDL3 不可用）。\n";
                return 1;
        }
        view::bind_renderer(render_ctx::renderer());
        view::init();

        //---------- 订阅者 ----------
        Score_Board score_board(broker);
        Combat_Stats stats(broker);
        Hud_Notice hud(broker);

        //---------- 游戏系统 ----------
        World world;
        Entity_Store store;
        Weapon_System weapon(broker);
        Wave_System wave(broker);
        Boss_System boss(broker);
        Combat_System combat(broker);
        Progression_System prog(broker);
        Renderer renderer(broker);
        Screen screen;
        Settings_Panel settings_panel;
        Upgrade_Panel upgrade_panel;

        //界面会话
        Ui_State ui;
        ui.screen = &screen;
        ui.settings = &settings_panel;
        ui.upgrade = &upgrade_panel;
        ui.renderer = &renderer;
        ui.prog = &prog;
        g_ui = &ui;

        //性能观测输出节拍（每秒一条）
        float obs_timer = 0.0f;

        //重开一局：逐个卸载而非 clear
        auto reset_run = [&](void)
        {
                store.reset();
                weapon.reset();
                wave.reset();
                boss.reset();
                prog.reset();
                score_board.reset();
                stats.reset();
                hud.clear();
                renderer.reset();
                obs_timer = 0.0f;
        };

        //绘制视图组装：只读聚合，渲染器与逻辑层之间唯一的数据通道
        auto make_view = [&](void) -> frame_view
        {
                frame_view view;
                view.hero = &store.hero();
                view.enemies = store.enemies();
                view.projectiles = store.projectiles();
                view.drops = store.drops();
                view.notices = &hud.notices();
                view.score = score_board.score();
                view.wave = wave.wave();
                view.kills = stats.kill_count();
                view.level = store.hero().prog.level;
                view.xp = store.hero().prog.xp;
                view.xp_need = store.hero().prog.xp_need;
                view.combo = score_board.combo();
                view.combo_best = score_board.combo_best();

                //当前首领
                for (enemy& foe : store.enemies())
                {
                        if (foe.kind == enemy_kind::boss)
                        {
                                view.boss = &foe;
                                break;
                        }
                }

                return view;
        };

        //结算数据快照
        result_summary last_result{};

        //组装结算数据：顺带提交生涯记录
        auto finish_run = [&](void)
        {
                result_summary result;
                result.score = score_board.score();
                result.wave = wave.wave();
                result.kills = stats.kill_count();
                result.level = store.hero().prog.level;
                result.boss_kills = score_board.boss_killed();
                result.best_combo = score_board.combo_best();
                result.elapsed = wave.elapsed_time();

                result.dps = (result.elapsed > 0.01f)
                        ? static_cast<float>(stats.damage_dealt()) / result.elapsed
                        : 0.0f;

                result.new_record = career::submit(result.score, result.wave, result.level,
                        result.best_combo);
                result.best_score = career::get().best_score;

                last_result = result;
        };

        while (!ui.quit_requested && !render_ctx::close_requested())
        {
                //---------- 输入位置与窗口 ----------
                view::pointer_position_set(render_ctx::mouse_x(), render_ctx::mouse_y());
                view::refresh();

                const float dt = render_ctx::dt();

                //---------- 浮层判定 ----------
                const bool upgrade_visible = (screen.state() == game_state::playing)
                        && store.hero().alive && (prog.candidate_num() > 0);

                //---------- 输入与逻辑 ----------
                if (upgrade_visible)
                {
                        //升级浮层打开：本帧不推进帧序、不响应游玩输入
                }
                else if (settings_panel.visible())
                {
                        if (render_ctx::key_pressed(SDL_SCANCODE_ESCAPE))
                                settings_panel.close();
                }
                else if (screen.state() == game_state::menu)
                {
                        //主菜单：确认键开始，ESC 呼出设置浮层
                        if (confirm_pressed())
                        {
                                reset_run();
                                screen.to_playing();
                        }
                        else if (render_ctx::key_pressed(SDL_SCANCODE_ESCAPE))
                                settings_panel.open();
                }
                else if (screen.state() == game_state::over)
                {
                        //结算：确认键或 R 重开，ESC 回主菜单
                        if (confirm_pressed() || render_ctx::key_pressed(SDL_SCANCODE_R))
                        {
                                reset_run();
                                screen.to_playing();
                        }
                        else if (render_ctx::key_pressed(SDL_SCANCODE_ESCAPE))
                                screen.to_menu();
                }
                else
                {
                        //游玩中：暂停态只响应 ESC 与 P
                        if (screen.paused())
                        {
                                if (render_ctx::key_pressed(SDL_SCANCODE_ESCAPE))
                                        screen.to_menu();
                                else if (render_ctx::key_pressed(SDL_SCANCODE_P))
                                        screen.set_paused(false);
                        }
                        else if (render_ctx::key_pressed(SDL_SCANCODE_ESCAPE))
                                settings_panel.open();
                        else if (render_ctx::key_pressed(SDL_SCANCODE_P))
                                screen.set_paused(true);
                        else
                        {
                                //游玩帧：帧序全部在 帧推进.cpp
                                advance_play_frame(world, store, weapon, wave, boss, combat, prog,
                                        score_board, hud, read_move_input(), dt);

                                //死亡判定
                                if (!store.hero().alive)
                                {
                                        screen.to_over();
                                        finish_run();
                                }

                                //性能观测
                                obs_timer += dt;
                                if (obs_timer >= 1.0f)
                                {
                                        obs_timer -= 1.0f;
                                        cout << format("[obs] enemies {} | projectiles {} | narrow {} | win {}x{} | frame {:.2f} ms\n",
                                                store.enemy_alive(), store.projectile_alive(),
                                                combat.narrow_tests(), view::width(), view::height(),
                                                render_ctx::frame_ms());
                                }
                        }
                }

                //设置延迟写回
                config::tick(dt);

                //表现层推进
                if (screen.state() != game_state::menu && !settings_panel.visible()
                        && !upgrade_visible && !screen.paused())
                        renderer.advance(dt);

                //---------- 三维绘制项登记 ----------
                if (screen.state() != game_state::menu)
                        renderer.draw_play(make_view());

                //---------- 界面状态同步 ----------
                ui.state = screen.state();
                ui.paused = screen.paused();
                ui.settings_visible = settings_panel.visible();
                ui.upgrade_visible = upgrade_visible;
                ui.result = last_result;
                ui.pending_settings = settings_action::none;
                ui.pending_pick = -1;

                //---------- 构建本帧界面（原生 UI 节点，随同帧渲染） ----------
                ui_frame();

                //---------- 推进一帧（输入锁存 / 原生 UI 交互 / 绘制） ----------
                if (!render_ctx::frame())
                        break;

                //---------- 消费界面动作 ----------
                if (ui.pending_settings == settings_action::resume)
                        settings_panel.close();
                else if (ui.pending_settings == settings_action::menu)
                {
                        settings_panel.close();
                        screen.to_menu();
                }
                else if (ui.pending_settings == settings_action::quit)
                        ui.quit_requested = true;

                if (ui.pending_pick >= 0)
                {
                        prog.apply_pick(ui.pending_pick, store);
                        ui.pending_pick = -1;
                }

                //---------- 窗口类设置改动 ----------
                if (settings_panel.window_pending())
                {
                        view::apply_window();
                        settings_panel.clear_window_pending();
                }
        }

        //退出前强制落盘
        config::flush();
        career::flush();

        //关闭渲染上下文（内部先等尽在途帧再销毁渲染器）
        render_ctx::shutdown();

        //正常退出
        return 0;
}

