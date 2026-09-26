#include "游戏.h"

namespace snake
{
	//AI 蛇的配色表
	const Color AI_COLORS[] =
	{
		Color{ 236, 108, 108, 255 },   // 珊瑚红
		Color{ 108, 168, 236, 255 },   // 天蓝
		Color{ 236, 196, 108, 255 },   // 琥珀
		Color{ 172, 128, 236, 255 },   // 淡紫
		Color{ 108, 224, 196, 255 },   // 青绿
		Color{ 236, 148, 196, 255 },   // 粉红
		Color{ 168, 216, 108, 255 },   // 草绿
		Color{ 216, 216, 216, 255 },   // 银灰
		Color{ 236, 168, 108, 255 },   // 橙
		Color{ 128, 216, 236, 255 }    // 浅青
	};
	//配色表长度
	constexpr int AI_COLOR_COUNT = static_cast<int>(sizeof(AI_COLORS) / sizeof(AI_COLORS[0]));

	//移动计划，用于统一判定后再统一执行
	struct move_plan
	{
		//执行移动的蛇
		Snake* snake = nullptr;
		//目标格子
		coord_int next{};
	};

	//构造函数
	Game::Game(const bool headless) : is_headless(headless)
	{
		reset();
	}

	//重置游戏
	void Game::reset()
	{
		//清空世界食物
		world_data.reset();
		//清空全部蛇
		snake_pool.clear();
		player_ptr = nullptr;
		//重置计数
		next_id = 0;
		ticks = 0;
		score_num = 0;
		accumulator = 0.0f;

		//铺设初始食物
		world_data.spawn_food(food_target);

		//无头模式不创建玩家蛇
		if (!is_headless)
			spawn_player();

		//创建初始 AI 蛇群
		for (int i = 0; i < ai_target; i++)
			spawn_ai();
	}

	//设置逻辑帧率
	void Game::set_logic_hz(const float hz)
	{
		//限制合理范围，避免除零或极端速度
		const float safe_hz = std::clamp(hz, 2.0f, 60.0f);
		logic_dt = 1.0f / safe_hz;
	}

	//按真实时间推进逻辑帧
	void Game::update(const float delta_time)
	{
		//累加真实时间
		accumulator += delta_time;
		//限制单帧最大补偿次数，避免卡顿后追帧爆炸
		const float max_accumulate = logic_dt * 5.0f;
		if (accumulator > max_accumulate)
			accumulator = max_accumulate;
		//固定步长推进逻辑帧
		while (accumulator >= logic_dt)
		{
			accumulator -= logic_dt;
			tick();
		}
	}

	//执行一个逻辑帧
	void Game::tick()
	{
		//----- 1. 快照并决策 -----//
		for (std::unique_ptr<Snake>& one : snake_pool)
		{
			if (!one->alive())
				continue;
			//记录移动前蛇身，供渲染插值
			one->snapshot();
			//由派生类决定待执行方向
			one->think(world_data, snake_pool);
		}

		//----- 2. 生成移动计划 -----//
		std::vector<move_plan> plans;
		plans.reserve(snake_pool.size());
		for (std::unique_ptr<Snake>& one : snake_pool)
		{
			if (!one->alive())
				continue;
			move_plan plan_item;
			plan_item.snake = one.get();
			plan_item.next = one->head() + direct_step(one->pending_direction());
			plans.push_back(plan_item);
		}

		//----- 3. 统计本帧会让出的尾部格子 -----//
		std::unordered_set<int> vacated;
		for (const move_plan& plan_item : plans)
		{
			//目标格有食物则本次生长，尾部保持不动
			if (world_data.has_food(plan_item.next.X, plan_item.next.Y))
				continue;
			//长度为一的蛇尾部即头部，不做让位处理
			if (plan_item.snake->length() <= 1)
				continue;
			const coord_int tail = plan_item.snake->body().back();
			vacated.insert(cell_index(tail.X, tail.Y));
		}

		//----- 4. 死亡判定 -----//
		std::vector<char> is_dead(plans.size(), 0);
		for (size_t i = 0; i < plans.size(); i++)
		{
			const move_plan& plan_item = plans[i];
			//撞墙判定
			if (!in_bounds(plan_item.next.X, plan_item.next.Y))
			{
				is_dead[i] = 1;
				continue;
			}
			//撞蛇身判定，本帧会让出的尾部格子除外
			for (const std::unique_ptr<Snake>& other : snake_pool)
			{
				if (!other->alive())
					continue;
				bool hit = false;
				for (const coord_int& part : other->body())
				{
					if (part != plan_item.next)
						continue;
					if (vacated.count(cell_index(part.X, part.Y)) != 0)
						continue;
					hit = true;
					break;
				}
				//命中任意蛇身即死亡
				if (hit)
				{
					is_dead[i] = 1;
					break;
				}
			}
		}
		//头对头判定：两条蛇目标格相同则同时死亡
		for (size_t i = 0; i < plans.size(); i++)
		{
			if (is_dead[i])
				continue;
			for (size_t j = i + 1; j < plans.size(); j++)
			{
				if (is_dead[j])
					continue;
				if (plans[i].next == plans[j].next)
				{
					is_dead[i] = 1;
					is_dead[j] = 1;
				}
			}
		}

		//----- 5. 统一执行移动 -----//
		std::unordered_set<int> consumed;
		for (size_t i = 0; i < plans.size(); i++)
		{
			move_plan& plan_item = plans[i];
			//死亡蛇不移动，仅标记状态
			if (is_dead[i])
			{
				plan_item.snake->kill();
				continue;
			}
			//同一格食物只允许一条蛇进食
			const int food_flag = cell_index(plan_item.next.X, plan_item.next.Y);
			bool ate = false;
			if (world_data.has_food(plan_item.next.X, plan_item.next.Y) && consumed.count(food_flag) == 0)
			{
				consumed.insert(food_flag);
				world_data.eat_food(plan_item.next.X, plan_item.next.Y);
				ate = true;
			}
			//执行位移
			plan_item.snake->apply_move(plan_item.next, ate);
			//玩家进食计分
			if (ate && plan_item.snake->kind() == snake_kind::player)
				score_num++;
		}

		//----- 6. 尸体转化与清理 -----//
		for (size_t i = 0; i < plans.size(); i++)
		{
			//仅处理本帧死亡的蛇
			if (!is_dead[i])
				continue;
			//蛇身逐格转化为食物
			for (const coord_int& part : plans[i].snake->body())
				world_data.add_food(part.X, part.Y);
		}
		//移除已死亡的 AI 蛇，玩家蛇保留用于展示死亡状态
		std::erase_if(snake_pool, [](const std::unique_ptr<Snake>& one)
			{
				return one->kind() == snake_kind::ai && !one->alive();
			});

		//----- 7. 维持生态平衡 -----//
		maintain_ai();
		maintain_food();

		//逻辑帧计数递增
		ticks++;
	}

	//存活蛇数量
	int Game::alive_snake_count() const
	{
		int count = 0;
		for (const std::unique_ptr<Snake>& one : snake_pool)
		{
			if (one->alive())
				count++;
		}
		return count;
	}

	//创建玩家蛇
	void Game::spawn_player()
	{
		//玩家出生于地图中心
		const coord_int head(GRID_W / 2, GRID_H / 2);
		//创建玩家蛇并置于容器首位
		player_ptr = new Player_Snake(head, direct::right, 5, Color{ 96, 236, 140, 255 }, next_id++);
		snake_pool.insert(snake_pool.begin(), std::unique_ptr<Snake>(player_ptr));
	}

	//创建一条 AI 蛇
	void Game::spawn_ai()
	{
		//寻找空闲出生点，预留蛇身空间并避开食物
		coord_int point;
		if (!find_spawn_point(point, 5, true))
			return;
		//随机初始方向
		const direct ways[4] = { direct::up, direct::down, direct::left, direct::right };
		const direct way = ways[全局随机数(0, 3)];
		//随机配色
		const Color color = AI_COLORS[全局随机数(0, AI_COLOR_COUNT - 1)];
		//创建 AI 蛇
		snake_pool.push_back(std::make_unique<AI_Snake>(point, way, 3, color, next_id++));
	}

	//寻找空闲出生点
	bool Game::find_spawn_point(coord_int& receiver, const int margin, const bool avoid_food) const
	{
		//随机尝试若干次
		for (int attempt = 0; attempt < 200; attempt++)
		{
			const int x = static_cast<int>(全局随机数(margin, GRID_W - 1 - margin));
			const int y = static_cast<int>(全局随机数(margin, GRID_H - 1 - margin));
			const coord_int candidate(x, y);

			//避让已有蛇身
			bool occupied = false;
			for (const std::unique_ptr<Snake>& one : snake_pool)
			{
				if (one->alive() && one->occupies(candidate))
				{
					occupied = true;
					break;
				}
			}
			if (occupied)
				continue;
			//按需避让食物
			if (avoid_food && world_data.has_food(x, y))
				continue;
			receiver = candidate;
			return true;
		}

		//随机失败后线性扫描兜底
		for (int y = margin; y < GRID_H - margin; y++)
		{
			for (int x = margin; x < GRID_W - margin; x++)
			{
				const coord_int candidate(x, y);
				bool occupied = false;
				for (const std::unique_ptr<Snake>& one : snake_pool)
				{
					if (one->alive() && one->occupies(candidate))
					{
						occupied = true;
						break;
					}
				}
				if (occupied)
					continue;
				if (avoid_food && world_data.has_food(x, y))
					continue;
				receiver = candidate;
				return true;
			}
		}
		return false;
	}

	//维持 AI 数量
	void Game::maintain_ai()
	{
		//统计存活 AI 数量
		int alive_ai = 0;
		for (const std::unique_ptr<Snake>& one : snake_pool)
		{
			if (one->kind() == snake_kind::ai && one->alive())
				alive_ai++;
		}
		//补齐到目标数量
		while (alive_ai < ai_target)
		{
			//记录补齐前的蛇数量，用于判断是否成功创建
			const size_t before = snake_pool.size();
			spawn_ai();
			//无法创建出生点时终止补齐，避免死循环
			if (snake_pool.size() == before)
				break;
			alive_ai++;
		}
	}

	//维持食物数量
	void Game::maintain_food()
	{
		//计算食物缺口
		const int deficit = food_target - world_data.food_count();
		if (deficit <= 0)
			return;
		//每帧最多补充少量食物，避免数量突变
		world_data.spawn_food(std::min(deficit, 3));
	}
}