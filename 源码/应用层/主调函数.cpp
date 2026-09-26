#include "前置头文件包含.h"
#include "公共类型.h"
#include "常量表.h"
#include "世界.h"
#include "实体.h"
#include "事件总线.h"
#include "战斗系统.h"
#include "武器.h"
#include "波次系统.h"
#include "帧推进.h"
#include "渲染器.h"
#include "界面.h"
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

输入按键：
WASD / 方向键  移动
回车 / 空格    主菜单开始、结算重开
R              结算重开
ESC            结算返回主菜单、主菜单退出
*/

using namespace Gluttonous_Snake;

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

        //---------- 窗口 ----------
        //可缩放 + 垂直同步：窗口大小自适应机制的前置条件
        SetConfigFlags(FLAG_WINDOW_RESIZABLE | FLAG_VSYNC_HINT);

        //先按设计分辨率建窗，随后由 view::init 按显示器四分之三尺寸调整并居中
        InitWindow(setting::design_width, setting::design_height, text::game_title);

        //禁用 raylib 默认退出键（ESC）：ESC 在本作中另有语义（返回 / 退出菜单项），
        //若保留默认行为，按 ESC 会直接关窗，与界面约定冲突
        SetExitKey(KEY_NULL);

        //视口：按显示器四分之三设窗口并居中，随后加载界面字体
        view::init();
        ui_font::load();

        //逻辑帧率上限（与垂直同步互为兜底）
        SetTargetFPS(60);

        //---------- 事件系统（中转站必须先于全部订阅者构造）----------
        engine::Event_Broker broker;
        Score_Board score_board(broker);
        Combat_Stats stats(broker);
        Hud_Notice hud(broker);

        //---------- 游戏系统 ----------
        World world;
        Entity_Store store;
        Weapon_System weapon;
        Wave_System wave(broker);
        Combat_System combat(broker);
        Renderer renderer;
        Screen screen;

        //性能观测输出节拍（每秒一条）
        float obs_timer = 0.0f;

        //主菜单按 ESC 退出用标记（配合已禁用的默认退出键）
        bool quit_requested = false;

        //绘制视图组装：只读聚合，渲染器与逻辑层之间唯一的数据通道
        auto make_view = [&](void) -> frame_view
        {
                frame_view view;
                view.hero = &store.hero();
                view.enemies = &store.enemies();
                view.projectiles = &store.projectiles();
                view.notices = &hud.notices();
                view.score = score_board.score();
                view.wave = wave.wave();
                view.kills = stats.kill_count();
                return view;
        };

        while (!quit_requested && !WindowShouldClose())
        {
                //---------- 窗口尺寸自适应 ----------
                //每帧检查一次实际尺寸（内部判定是否真的变化），
                //拖动边缘或最大化后，缩放系数与相机随之更新
                view::refresh();

                //---------- 输入与逻辑 ----------
                if (screen.state() == game_state::menu)
                {
                        //主菜单：确认键开始，ESC 退出
                        if (confirm_pressed())
                                screen.to_playing();
                        else if (IsKeyPressed(KEY_ESCAPE))
                                quit_requested = true;
                }
                else if (screen.state() == game_state::over)
                {
                        //结算：确认键或 R 重开，ESC 回主菜单
                        if (confirm_pressed() || IsKeyPressed(KEY_R))
                        {
                                //重开：逐个卸载而非 clear（clear 会把 ID 分配器重置到 0，
                                //与"0 = 非法 ID"哨兵冲突，详见 实体.h 说明）
                                store.reset();
                                weapon.reset();
                                wave.reset();
                                score_board.reset();
                                stats.reset();
                                hud.clear();
                                obs_timer = 0.0f;
                                screen.to_playing();
                        }
                        else if (IsKeyPressed(KEY_ESCAPE))
                                screen.to_menu();
                }
                else
                {
                        //----- 游玩帧：帧序全部在 帧推进.cpp -----
                        float dt = GetFrameTime();

                        advance_play_frame(world, store, weapon, wave, combat, hud,
                                read_move_input(), dt);

                        //死亡判定
                        if (!store.hero().alive)
                                screen.to_over();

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

                //---------- 绘制 ----------
                BeginDrawing();

                if (screen.state() == game_state::menu)
                        screen.draw_menu();
                else
                {
                        renderer.draw_play(make_view());

                        //结算遮罩叠加在冻结的游玩画面之上
                        if (screen.state() == game_state::over)
                                screen.draw_over(score_board.score(), wave.wave(),
                                        stats.kill_count());
                }

                EndDrawing();
        }

        //字体纹理须在关窗之前释放（关窗后 OpenGL 上下文已销毁）
        ui_font::unload();

        CloseWindow();

        //正常退出（非自检/压测失败）
        return 0;
}