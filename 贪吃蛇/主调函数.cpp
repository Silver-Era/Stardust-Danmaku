#include "前置头文件包含.h"
#include "设置系统.h"
#include "资源.h"
#include "四叉树管理器.h"
#include "事件中心.h"
#include "角色管理器.h"
#include "渲染器.h"
#include "设置编辑器.h"
#include "功能自检.h"

/*
主调函数

设计来源：旧实现 主调函数.cpp
落点说明：
<1>旧实现并列三段代码（两个 main 与一段被注释的旧版本），本实现合并为单一 main，
   并以 --self-test 参数分流到无头自检
<2>命名空间统一 Gluttonous_Snake；四叉树管理器由旧空壳模板改为业务封装 Tree_Manager
<3>联合注册顺序沿用旧实现：先设区块与上限，再注册数据迁移回调、查询工具与事件中心
<4>暂停语义：设置编辑器激活即暂停逻辑（旧实现语义），并额外接受 P / 回车 触发
   游戏内设置（即暂停），ESC 仍为打开设置与层级返回
*/

using namespace Gluttonous_Snake;

//程序入口
int main(int argc, char** argv)
{
	//输出与输入切到 UTF-8（调试输出仍用控制台）
	SetConsoleOutputCP(CP_UTF8);
	SetConsoleCP(CP_UTF8);

	//无头自检模式分流
	for (int i = 1; i < argc; i++)
	{
		string arg = argv[i];
		if (arg == "--self-test" || arg == "self-test")
			return run_self_test();
	}

	//设置初始化与合法性校准
	settings_init();

	//四叉树管理器声明
	Tree_Manager tree_manager;
	//角色管理器声明
	Character_Manager char_manager;
	//事件中心声明
	Event_Center center;

	//设置最小区块单元大小
	tree_manager.set_block_size(16);
	//设置四叉树边长上限
	tree_manager.set_max_size(4096);
	//注册数据迁移回调（引擎合并四叉树的前提，未注册时合并整体跳过）
	tree_manager.callback_sign(Source::copy_food_corpse_block);
	//注册四叉树管理器至事件中心
	center.get_seek_tool(&tree_manager);
	//注册四叉树管理器至角色管理器
	char_manager.sign_qurdtree_manager(&tree_manager);
	//注册事件中心至角色管理器
	char_manager.event_center_sign(&center);

	//设置全局食物分布参数（单区块平均食物数量）
	Source::set_food_info_block(1.5);

	//创建 AI 角色
	char_manager.char_create(500, setter.char_set.primary_stlen, CREATE_AI);
	//创建玩家角色
	char_manager.char_create(setter.char_set.player_num, setter.char_set.primary_stlen, CREATE_PLAYER);

	//渲染器声明
	Screen renderer;
	//初始化窗口
	renderer.init(2560, 1600, "贪吃蛇·微型生态箱");
	//注入管理器
	renderer.set_managers(&char_manager, &tree_manager);
	//加载封面纹理
	renderer.load_texture("封面.png");

	//启动后直接打开游戏主菜单（此时逻辑暂停）
	Settings_Editor::toggle();

	//逻辑帧间隔（秒）
	const double logic_frame_time = 1.0 / setter.general_set.frametime;
	//上次逻辑帧时刻
	double last_logic_time = GetTime();
	//逻辑帧计数，用于通知渲染器刷新缓存
	int logic_frame = 0;

	//主循环
	while (!renderer.should_close())
	{
		//ESC 统一处理：未激活则打开游戏内设置，已激活则层级返回
		if (IsKeyPressed(KEY_ESCAPE))
		{
			if (!Settings_Editor::is_active())
				Settings_Editor::open_settings_from_game();
			else
				Settings_Editor::on_escape_pressed();
		}
		//P 或回车：游戏内直接打开设置（等效暂停）
		else if (!Settings_Editor::is_active() &&
			(IsKeyPressed(KEY_P) || IsKeyPressed(KEY_ENTER)))
		{
			Settings_Editor::open_settings_from_game();
		}

		//每帧更新编辑器（内部处理输入）
		Settings_Editor::update();

		//若在设置中请求退出则结束主循环
		if (Settings_Editor::get_request_quit())
			break;

		//逻辑更新（固定时间步长）
		double current_time = GetTime();
		if (current_time - last_logic_time >= logic_frame_time)
		{
			//编辑器激活时暂停游戏逻辑
			if (!Settings_Editor::is_active())
				char_manager.char_act();

			//逻辑帧计数递增，渲染器据此刷新缓存
			logic_frame++;
			last_logic_time = current_time;
		}

		//渲染更新
		renderer.update(logic_frame);
		renderer.render();
	}

	//释放资源
	renderer.close();

	return 0;
}