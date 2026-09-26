#include "蛇.h"

namespace snake
{
	//---------- Snake 基类 ----------//

	//构造函数
	Snake::Snake(const snake_kind kind, const coord_int& head, const direct dir,
		const int start_len, const Color color, const int id)
		: now_dir(dir), next_dir(dir), type(kind), ident(id), body_color(color)
	{
		//计算蛇身延展方向（蛇头方向的反方向）
		const coord_int back = direct_step(opposite_direct(dir));
		//按初始长度铺开蛇身
		for (int i = 0; i < start_len; i++)
			body_cells.push_back(coord_int(head.X + back.X * i, head.Y + back.Y * i));
		//初始化快照，避免首帧插值异常
		prev_body.assign(body_cells.begin(), body_cells.end());
	}

	//设置待执行方向
	void Snake::set_pending(const direct way)
	{
		//忽略空方向
		if (way == direct::none)
			return;
		//禁止直接掉头
		if (is_opposite(way, now_dir))
			return;
		next_dir = way;
	}

	//记录移动前蛇身
	void Snake::snapshot()
	{
		prev_body.assign(body_cells.begin(), body_cells.end());
	}

	//执行一步移动
	void Snake::apply_move(const coord_int& next, const bool ate)
	{
		//蛇头前进
		body_cells.push_front(next);
		//未吃到食物则尾部收缩，长度保持不变
		if (!ate)
			body_cells.pop_back();
		//更新当前方向
		now_dir = next_dir;
	}

	//判断某格子是否被本蛇占用
	bool Snake::occupies(const coord_int& cell) const
	{
		for (const coord_int& part : body_cells)
		{
			if (part == cell)
				return true;
		}
		return false;
	}

	//查询距离指定坐标最近的食物
	bool Snake::nearest_food(const World& world, const coord_int& from, coord_int& receiver)
	{
		//遍历食物网格寻找最近目标
		const std::vector<uint8_t>& grid = world.food_grid();
		int best_distance = std::numeric_limits<int>::max();
		bool found = false;
		for (int y = 0; y < GRID_H; y++)
		{
			for (int x = 0; x < GRID_W; x++)
			{
				if (grid[cell_index(x, y)] == 0)
					continue;
				//计算曼哈顿距离
				const int distance = std::abs(x - from.X) + std::abs(y - from.Y);
				if (distance < best_distance)
				{
					best_distance = distance;
					receiver = coord_int(x, y);
					found = true;
				}
			}
		}
		return found;
	}

	//判断格子是否被任意蛇身占用
	bool Snake::cell_occupied(const coord_int& cell,
		const std::vector<std::unique_ptr<Snake>>& all)
	{
		for (const std::unique_ptr<Snake>& other : all)
		{
			if (!other->alive())
				continue;
			if (other->occupies(cell))
				return true;
		}
		return false;
	}

	//---------- Player_Snake ----------//

	//构造函数
	Player_Snake::Player_Snake(const coord_int& head, const direct dir,
		const int start_len, const Color color, const int id)
		: Snake(snake_kind::player, head, dir, start_len, color, id)
	{
	}

	//决策：读取键盘输入
	void Player_Snake::think(const World& world, const std::vector<std::unique_ptr<Snake>>& all)
	{
		//无窗口环境下不读取输入（用于无头自检）
		if (!IsWindowReady())
			return;

		//方向键与 WASD 同时支持，长按生效
		if (IsKeyDown(KEY_UP) || IsKeyDown(KEY_W))
			set_pending(direct::up);
		else if (IsKeyDown(KEY_DOWN) || IsKeyDown(KEY_S))
			set_pending(direct::down);
		else if (IsKeyDown(KEY_LEFT) || IsKeyDown(KEY_A))
			set_pending(direct::left);
		else if (IsKeyDown(KEY_RIGHT) || IsKeyDown(KEY_D))
			set_pending(direct::right);
	}

	//---------- AI_Snake ----------//

	//构造函数
	AI_Snake::AI_Snake(const coord_int& head, const direct dir,
		const int start_len, const Color color, const int id)
		: Snake(snake_kind::ai, head, dir, start_len, color, id)
	{
	}

	//决策：就近觅食并规避障碍
	void AI_Snake::think(const World& world, const std::vector<std::unique_ptr<Snake>>& all)
	{
		//死亡蛇不再决策
		if (!is_alive)
			return;

		//当前蛇头坐标
		const coord_int current_head = body_cells.front();
		//四个候选方向
		const std::array<direct, 4> candidates{ direct::up, direct::down, direct::left, direct::right };

		//收集安全方向
		std::vector<direct> safe_dirs;
		safe_dirs.reserve(4);
		for (const direct way : candidates)
		{
			//禁止掉头
			if (is_opposite(way, now_dir))
				continue;
			//计算目标格子
			const coord_int next = current_head + direct_step(way);
			//越界方向不可行
			if (!in_bounds(next.X, next.Y))
				continue;
			//蛇身占用方向不可行
			if (cell_occupied(next, all))
				continue;
			safe_dirs.push_back(way);
		}

		//无安全方向则保持原方向，接受可能的死亡
		if (safe_dirs.empty())
			return;

		//查询最近食物
		coord_int food_target;
		const bool food_found = nearest_food(world, current_head, food_target);

		//在安全方向中择优
		direct best_way = safe_dirs.front();
		int best_score = std::numeric_limits<int>::min();
		for (const direct way : safe_dirs)
		{
			//计算目标格子
			const coord_int next = current_head + direct_step(way);
			//基础分数为零
			int score = 0;
			//靠近食物加分
			if (food_found)
				score -= next.manhattan(food_target) * 8;
			//统计目标格子周围的可走空间，避免钻入死角
			int freedom = 0;
			for (const direct probe : candidates)
			{
				const coord_int around = next + direct_step(probe);
				if (!in_bounds(around.X, around.Y))
					continue;
				if (cell_occupied(around, all))
					continue;
				freedom++;
			}
			score += freedom * 4;
			//倾向保持直行，减少抖动
			if (way == now_dir)
				score += 3;
			//加入少量随机，避免所有 AI 走出完全一致的轨迹
			score += static_cast<int>(全局随机数(0, 10));

			//记录最优方向
			if (score > best_score)
			{
				best_score = score;
				best_way = way;
			}
		}
		//写入待执行方向
		next_dir = best_way;
	}
}