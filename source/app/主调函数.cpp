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
#include "字体.h"
#include "界面文案.h"

/*
主调函数
全工程唯一入口，三种运行方式：

<1>星屑弹幕.exe                 开窗口游玩
<2>星屑弹幕.exe --self-test     无头自检（逻辑正确性）
<3>星屑弹幕.exe --soak <秒>     无头压测（性能指标取数）

逻辑帧序不在此处，而在 帧推进.cpp —— 窗口主循环与无头压测必须走同一份帧序，
否则压测数据不代表真实运行路径。

启动顺序中的两处硬约束：
<1>设置必须先于 view::init 装载，窗口类设置（全屏 / 分辨率）才能在首帧就生效
<2>界面字体必须先于设置浮层可绘制，raygui 的 GuiSetFont 依赖已加载的字体

输入按键：
WASD / 方向键  移动
回车 / 空格    主菜单开始、结算重开
R              结算重开
ESC            主菜单 / 游玩中呼出设置浮层；结算返回主菜单
               浮层打开时 ESC 关闭浮层；浮层内另有"退出游戏"选项
*/

using namespace Stardust_Barrage;

//读取移动输入（返回未归一化的方向分量）
static vec2 read_move_input(void)
{
        vec2 dir{ 0.0f, 0.0f };

        //水平：A/左 为负，D/右 为正
        if (IsKeyDown(KEY_A) || IsKeyDown(KEY_LEFT))
                dir.x -= 1.0f;
        if (IsKeyDown(KEY_D) || IsKeyDown(KEY_RIGHT))
                dir.x += 1.0f;

        //垂直：W/上 为负（屏幕纵坐标向下为正），S/下 为正
        if (IsKeyDown(KEY_W) || IsKeyDown(KEY_UP))
                dir.y -= 1.0f;
        if (IsKeyDown(KEY_S) || IsKeyDown(KEY_DOWN))
                dir.y += 1.0f;

        return dir;
}

//是否为"确认"按键（开始 / 重开）
static bool confirm_pressed(void)
{
        return IsKeyPressed(KEY_ENTER) || IsKeyPressed(KEY_KP_ENTER)
                || IsKeyPressed(KEY_SPACE);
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
        engine::Event_Broker broker;

        //---------- 设置装载 ----------
        //先于建窗与视口初始化：窗口类设置（全屏 / 分辨率）要在首帧就被采纳
        config::load(broker);

        //---------- 生涯记录装载 ----------
        //与设置同目录的独立文件，只读一次；刷新纪录时由结算处即时落盘
        career::load();

        //---------- 窗口 ----------
        //可缩放 + 垂直同步 + 4 倍多重采样：窗口大小自适应与圆/线基元的抗锯齿
        SetConfigFlags(FLAG_WINDOW_RESIZABLE | FLAG_VSYNC_HINT | FLAG_MSAA_4X_HINT);

        //先按设计分辨率建窗，随后由 view::init 按已装载的设置调整并居中
        InitWindow(setting::design_width, setting::design_height, text::game_title);

        //禁用 raylib 默认退出键（ESC）：ESC 在本作中另有语义（呼出设置 / 返回菜单），
        //若保留默认行为，按 ESC 会直接关窗，与界面约定冲突
        SetExitKey(KEY_NULL);

        //视口：按设置决定窗口尺寸并居中，随后加载界面字体
        view::init();
        ui_font::load();

        //逻辑帧率上限（与垂直同步互为兜底；实际值每帧现取设置，见主循环）
        SetTargetFPS(config::get().render.fps_limit);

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

        //性能观测输出节拍（每秒一条）
        float obs_timer = 0.0f;

        //主菜单"退出游戏"（浮层内）与窗口关闭共用的退出标记
        bool quit_requested = false;

        //重开一局：逐个卸载而非 clear（clear 会把 ID 分配器重置到 0，
        //与"0 = 非法 ID"哨兵冲突，详见 实体.h 说明）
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
                view.enemies = &store.enemies();
                view.projectiles = &store.projectiles();
                view.drops = &store.drops();
                view.notices = &hud.notices();
                view.score = score_board.score();
                view.wave = wave.wave();
                view.kills = stats.kill_count();
                view.level = store.hero().prog.level;
                view.xp = store.hero().prog.xp;
                view.xp_need = store.hero().prog.xp_need;
                view.combo = score_board.combo();
                view.combo_best = score_board.combo_best();

                //当前首领（无则保持 nullptr，顶部血条据此决定是否显示）
                for (enemy& foe : store.enemies())
                {
                        if (foe.valid() && foe.kind == enemy_kind::boss)
                        {
                                view.boss = &foe;
                                break;
                        }
                }

                return view;
        };

        //结算数据快照：玩家阵亡时组装一次，结算画面的每一帧都读这一份（数值不再随局面变化）
        result_summary last_result{};

        //组装结算数据：顺带提交生涯记录并取回"是否刷新纪录"与最新最高分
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

                //每秒伤害：时长过短（开局即亡）时不给除零，直接记 0
                result.dps = (result.elapsed > 0.01f)
                        ? static_cast<float>(stats.damage_dealt()) / result.elapsed
                        : 0.0f;

                //提交生涯记录：有刷新才落盘
                result.new_record = career::submit(result.score, result.wave, result.level,
                        result.best_combo);
                result.best_score = career::get().best_score;

                last_result = result;
        };

        while (!quit_requested && !WindowShouldClose())
        {
                //---------- 窗口尺寸自适应 ----------
                //每帧检查一次实际尺寸（内部判定是否真的变化），
                //拖动边缘或最大化后，缩放系数与相机随之更新
                view::refresh();

                //帧率上限每帧现取：设置界面一改，下一帧即生效（无需重启）
                SetTargetFPS(config::get().render.fps_limit);

                //---------- 浮层优先级链 ----------
                //升级浮层优先级最高：游玩中、玩家存活且存在候选时弹出。
                //候选由成长系统在升级判定后抽取，故候选数 > 0 即等价于"有待选"。
                //弹出期间整帧冻结；设置浮层在升级浮层不显示时才可能打开，二者同帧互斥
                bool upgrade_visible = (screen.state() == game_state::playing)
                        && store.hero().alive && (prog.candidate_num() > 0);

                //---------- 输入与逻辑 ----------
                //浮层打开时整帧冻结：既不推进帧序，也不响应游玩输入，
                //仅由浮层自身处理交互（升级浮层在绘制段处理点击）
                if (upgrade_visible)
                {
                        //升级浮层打开：本帧不推进帧序、不响应游玩输入
                }
                else if (settings_panel.visible())
                {
                        if (IsKeyPressed(KEY_ESCAPE))
                                settings_panel.close();
                }
                else if (screen.state() == game_state::menu)
                {
                        //主菜单：确认键开始，ESC 呼出设置浮层
                        if (confirm_pressed())
                        {
                                //从主菜单开始一律开新局：否则上一局的残留状态
                                //（尤其是"已阵亡"的玩家）会让开局即结算
                                reset_run();
                                screen.to_playing();
                        }
                        else if (IsKeyPressed(KEY_ESCAPE))
                                settings_panel.open();
                }
                else if (screen.state() == game_state::over)
                {
                        //结算：确认键或 R 重开，ESC 回主菜单
                        if (confirm_pressed() || IsKeyPressed(KEY_R))
                        {
                                reset_run();
                                screen.to_playing();
                        }
                        else if (IsKeyPressed(KEY_ESCAPE))
                                screen.to_menu();
                }
                else
                {
                        /*
                        游玩中：
                        <1>暂停时只有 ESC（返回主菜单）与 P（继续）两件事
                        <2>未暂停时 ESC 呼出设置浮层、P 进入暂停（两者本帧都不再推进帧序）
                        */
                        if (screen.paused())
                        {
                                if (IsKeyPressed(KEY_ESCAPE))
                                        screen.to_menu();
                                else if (IsKeyPressed(KEY_P))
                                        screen.set_paused(false);
                        }
                        else if (IsKeyPressed(KEY_ESCAPE))
                                settings_panel.open();
                        else if (IsKeyPressed(KEY_P))
                                screen.set_paused(true);
                        else
                        {
                                //----- 游玩帧：帧序全部在 帧推进.cpp -----
                                float dt = GetFrameTime();

                                advance_play_frame(world, store, weapon, wave, boss, combat, prog,
                                        score_board, hud, read_move_input(), dt);

                                //死亡判定：转入结算并组装一次结算数据（顺带提交生涯记录）
                                if (!store.hero().alive)
                                {
                                        screen.to_over();
                                        finish_run();
                                }

                                //性能观测：每秒打印实体数与窄相判定量
                                obs_timer += dt;
                                if (obs_timer >= 1.0f)
                                {
                                        obs_timer -= 1.0f;
                                        cout << format("[obs] enemies {} | projectiles {} | narrow {} | win {}x{} | fps {}\n",
                                                store.enemy_alive(), store.projectile_alive(),
                                                combat.narrow_tests(), view::width(), view::height(),
                                                GetFPS());
                                }
                        }
                }

                //设置的延迟写回：无论浮层是否打开都要推进，否则关闭浮层后写不出去
                config::tick(GetFrameTime());

                //表现层推进：粒子 / 冲击环 / 震动 / 红闪衰减
                //游玩与结算都推进——否则阵亡瞬间的红闪会随冻结画面永久定格；
                //主菜单、设置浮层与暂停态下不推进，保持画面真正的静止
                if (screen.state() != game_state::menu && !settings_panel.visible()
                        && !upgrade_visible && !screen.paused())
                        renderer.advance(GetFrameTime());

                //---------- 绘制 ----------
                BeginDrawing();

                if (screen.state() == game_state::menu)
                        screen.draw_menu(career::get().best_score, career::get().best_wave);
                else
                {
                        renderer.draw_play(make_view());

                        //结算遮罩叠加在冻结的游玩画面之上（读阵亡时组装的快照）
                        if (screen.state() == game_state::over)
                                screen.draw_over(last_result);

                        //暂停浮层叠加在最上层（暂停期间下层画面保持冻结不变）
                        if (screen.state() == game_state::playing && screen.paused())
                                screen.draw_pause();
                }

                //设置浮层叠加在最上层（浮层打开时下层画面保持冻结不变）
                if (settings_panel.visible())
                {
                        settings_action act = settings_panel.draw();

                        if (act == settings_action::resume)
                                settings_panel.close();
                        else if (act == settings_action::menu)
                        {
                                settings_panel.close();
                                screen.to_menu();
                        }
                        else if (act == settings_action::quit)
                                quit_requested = true;
                }

                //升级浮层：优先级高于设置浮层，弹出期间下层画面与上一帧完全一致。
                //点中的候选由成长系统落地（本界面只回传下标，不改任何玩法状态）
                if (upgrade_visible)
                {
                        int pick = upgrade_panel.draw(prog);
                        if (pick >= 0)
                                prog.apply_pick(pick, store);
                }

                EndDrawing();

                //---------- 窗口类设置改动 ----------
                //放在帧末应用：绘制中途重建窗口会导致本帧后续绘制错位
                if (settings_panel.window_pending())
                {
                        view::apply_window();
                        settings_panel.clear_window_pending();
                }
        }

        //退出前强制落盘：延迟写回可能尚未到点，最后一刻的改动不能丢
        config::flush();

        //生涯记录的写入是"提交即落盘"，此处调用只作形状一致与将来改为延迟写回的入口
        career::flush();

        //字体纹理须在关窗之前释放（关窗后 OpenGL 上下文已销毁）
        ui_font::unload();

        CloseWindow();

        //正常退出（非自检/压测失败）
        return 0;
}