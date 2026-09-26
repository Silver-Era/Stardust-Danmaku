#include "游戏.h"
#include "渲染器.h"
#include "功能测试器.h"

//使用项目命名空间中的类型
using snake::Game;
using snake::Renderer;
using snake::run_self_test;

//界面状态
enum class screen_state
{
	//主菜单
	menu = 0,
	//游戏进行中
	playing,
	//暂停
	paused,
	//游戏结束
	game_over
};

//程序入口
int main(int argc, char** argv)
{
	//检查是否处于无头自检模式
	for (int i = 1; i < argc; i++)
	{
		const std::string arg = argv[i];
		if (arg == "--self-test" || arg == "自检")
			return run_self_test();
	}

	//创建渲染器并初始化窗口
	Renderer renderer;
	renderer.init(snake::WINDOW_W, snake::WINDOW_H, "贪吃蛇 · 微型生态箱");

	//创建游戏（含玩家蛇）
	Game game(false);

	//起始状态为主菜单
	screen_state state = screen_state::menu;
	//主循环控制标记
	bool running = true;

	while (running && !renderer.should_close())
	{
		switch (state)
		{
		case screen_state::menu:
		{
			//回车或空格开始游戏
			if (IsKeyPressed(KEY_ENTER) || IsKeyPressed(KEY_SPACE) || IsKeyPressed(KEY_KP_ENTER))
			{
				game.reset();
				state = screen_state::playing;
			}
			//ESC 退出程序
			else if (IsKeyPressed(KEY_ESCAPE))
			{
				running = false;
			}
			renderer.draw_menu();
			break;
		}
		case screen_state::playing:
		{
			//按真实时间推进逻辑帧
			game.update(GetFrameTime());
			//回车暂停
			if (IsKeyPressed(KEY_ENTER) || IsKeyPressed(KEY_P))
				state = screen_state::paused;
			//ESC 返回主菜单
			else if (IsKeyPressed(KEY_ESCAPE))
				state = screen_state::menu;

			//绘制世界
			renderer.draw(game);

			//玩家死亡则进入结束界面
			if (!game.player_alive())
				state = screen_state::game_over;
			break;
		}
		case screen_state::paused:
		{
			//回车继续
			if (IsKeyPressed(KEY_ENTER) || IsKeyPressed(KEY_P))
				state = screen_state::playing;
			//ESC 返回主菜单
			else if (IsKeyPressed(KEY_ESCAPE))
				state = screen_state::menu;

			//加号提速，减号降速
			if (IsKeyPressed(KEY_EQUAL) || IsKeyPressed(KEY_KP_ADD))
				game.set_logic_hz(game.logic_hz() + 1.0f);
			if (IsKeyPressed(KEY_MINUS) || IsKeyPressed(KEY_KP_SUBTRACT))
				game.set_logic_hz(game.logic_hz() - 1.0f);

			//先绘制世界，再叠加暂停面板
			renderer.draw(game);
			renderer.draw_pause(game);
			break;
		}
		case screen_state::game_over:
		{
			//回车重新开始
			if (IsKeyPressed(KEY_ENTER) || IsKeyPressed(KEY_KP_ENTER))
			{
				game.reset();
				state = screen_state::playing;
			}
			//ESC 返回主菜单
			else if (IsKeyPressed(KEY_ESCAPE))
				state = screen_state::menu;

			//先绘制世界，再叠加结束面板
			renderer.draw(game);
			renderer.draw_game_over(game);
			break;
		}
		}
	}

	//释放资源并退出
	renderer.close();
	return 0;
}