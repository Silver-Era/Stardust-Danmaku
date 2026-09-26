#include "功能测试器.h"
#include "公共类型.h"
#include "随机数生成器.h"
#include "世界.h"
#include "蛇.h"
#include "游戏.h"

namespace snake
{
	//运行全部自检项目
	int run_self_test()
	{
		//失败计数
		int failures = 0;
		//断言辅助
		const auto check = [&failures](const bool condition, const std::string& name)
			{
				std::cout << (condition ? "[通过] " : "[失败] ") << name << std::endl;
				if (!condition)
					failures++;
			};

		std::cout << "===== 贪吃蛇逻辑自检开始 =====" << std::endl;

		//----- 1. 世界食物增删 -----//
		{
			World world;
			check(world.food_count() == 0, "世界初始无食物");
			world.add_food(3, 4);
			check(world.has_food(3, 4) && world.food_count() == 1, "放置食物成功");
			world.add_food(3, 4);
			check(world.food_count() == 1, "重复放置不重复计数");
			world.eat_food(3, 4);
			check(!world.has_food(3, 4) && world.food_count() == 0, "移除食物成功");
			const int created = world.spawn_food(500);
			check(created == 500 && world.food_count() == 500,
				"批量生成食物数量正确(created=" + std::to_string(created)
				+ ", count=" + std::to_string(world.food_count()) + ")");
		}

		//----- 2. 蛇的移动与生长 -----//
		{
			全局随机数.pcg32_seed_init(12345);
			AI_Snake sample(coord_int(10, 10), direct::right, 4, GREEN, 1);
			check(sample.length() == 4, "蛇初始长度正确");
			check(sample.head() == coord_int(10, 10), "蛇初始蛇头正确");
			check(sample.body().back() == coord_int(7, 10), "蛇身沿反方向铺开");

			//普通移动：长度不变
			sample.snapshot();
			sample.apply_move(coord_int(11, 10), false);
			check(sample.head() == coord_int(11, 10) && sample.length() == 4, "普通移动长度不变");

			//进食移动：长度加一
			sample.snapshot();
			sample.apply_move(coord_int(12, 10), true);
			check(sample.head() == coord_int(12, 10) && sample.length() == 5, "进食后长度增加");

			//禁止直接掉头
			sample.set_pending(opposite_direct(sample.direction()));
			check(sample.pending_direction() == sample.direction(), "禁止直接掉头");
			//允许转向
			sample.set_pending(direct::up);
			check(sample.pending_direction() == direct::up, "允许垂直转向");
		}

		//----- 3. 无头长时间模拟 -----//
		{
			全局随机数.pcg32_seed_init(999);
			Game game(true);
			check(game.alive_snake_count() > 0, "初始化后存在 AI 蛇");
			check(game.world().food_count() > 0, "初始化后存在食物");
			for (int i = 0; i < 3000; i++)
				game.tick();
			check(game.tick_count() == 3000, "逻辑帧计数正确");
			check(game.alive_snake_count() > 0, "长时间运行后仍有存活蛇");
			check(game.world().food_count() > 0, "长时间运行后仍有食物");
		}

		//----- 4. 玩家死亡流程 -----//
		{
			全局随机数.pcg32_seed_init(2024);
			Game game(false);
			check(game.player() != nullptr, "成功创建玩家蛇");
			check(game.player_alive(), "玩家初始存活");
			//无窗口环境下玩家不接收输入，会持续向右移动直至撞墙
			for (int i = 0; i < 300 && game.player_alive(); i++)
				game.tick();
			check(!game.player_alive(), "玩家撞墙后死亡");
		}

		//----- 5. 死亡产生尸体食物 -----//
		{
			全局随机数.pcg32_seed_init(7);
			Game game(false);
			//记录玩家死亡前的食物数量
			const int before = game.world().food_count();
			for (int i = 0; i < 300 && game.player_alive(); i++)
				game.tick();
			//玩家死亡后其蛇身应转化为食物，数量不应减少
			check(game.world().food_count() >= before, "死亡后尸体转化为食物");
		}

		//----- 6. 逻辑帧率设置 -----//
		{
			Game game(true);
			game.set_logic_hz(20.0f);
			check(std::abs(game.logic_hz() - 20.0f) < 0.001f, "逻辑帧率设置生效");
			game.set_logic_hz(9999.0f);
			check(game.logic_hz() <= 60.0f + 0.001f, "逻辑帧率被限制在合理范围");
		}

		//汇总结果
		if (failures == 0)
			std::cout << "===== 自检全部通过 =====" << std::endl;
		else
			std::cout << "===== 自检失败项目数: " << failures << " =====" << std::endl;
		return failures;
	}
}