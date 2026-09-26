#include "世界.h"
#include "随机数生成器.h"

namespace snake
{
	//默认构造函数
	World::World()
	{
		//按网格大小分配食物标记数组
		food.assign(static_cast<size_t>(GRID_W) * GRID_H, 0);
	}

	//清空世界
	void World::reset()
	{
		//重置所有标记
		std::fill(food.begin(), food.end(), 0);
		food_num = 0;
	}

	//越界判断
	bool World::in_bounds(const int x, const int y) const
	{
		return snake::in_bounds(x, y);
	}

	//查询食物
	bool World::has_food(const int x, const int y) const
	{
		//越界直接返回无食物
		if (!in_bounds(x, y))
			return false;
		return food[cell_index(x, y)] != 0;
	}

	//放置食物
	void World::add_food(const int x, const int y)
	{
		//越界或已有食物则不处理
		if (!in_bounds(x, y))
			return;
		//定位目标格子
		uint8_t& flag = food[cell_index(x, y)];
		//避免重复计数
		if (flag != 0)
			return;
		flag = 1;
		food_num++;
	}

	//移除食物
	void World::eat_food(const int x, const int y)
	{
		//越界直接返回
		if (!in_bounds(x, y))
			return;
		//定位目标格子
		uint8_t& flag = food[cell_index(x, y)];
		//无食物则返回
		if (flag == 0)
			return;
		flag = 0;
		food_num--;
	}

	//随机生成指定数量的食物
	int World::spawn_food(const int count)
	{
		//记录实际生成数量
		int created = 0;
		//记录连续随机失败的次数
		int fail = 0;
		//持续生成直到达到目标数量或网格已满
		while (created < count)
		{
			//网格已满则终止
			if (food_num >= GRID_W * GRID_H)
				break;

			//随机挑选候选格子
			const int x = static_cast<int>(全局随机数(0, GRID_W - 1));
			const int y = static_cast<int>(全局随机数(0, GRID_H - 1));
			if (!has_food(x, y))
			{
				add_food(x, y);
				created++;
				fail = 0;
				continue;
			}

			//随机命中失败，累加失败次数
			fail++;
			//失败次数未达阈值则继续随机尝试
			if (fail < 64)
				continue;

			//随机命中率过低（食物密集），改用线性扫描寻找空位
			fail = 0;
			bool placed = false;
			for (int y_scan = 0; y_scan < GRID_H && !placed; y_scan++)
			{
				for (int x_scan = 0; x_scan < GRID_W; x_scan++)
				{
					if (food[cell_index(x_scan, y_scan)] != 0)
						continue;
					add_food(x_scan, y_scan);
					created++;
					placed = true;
					break;
				}
			}
			//线性扫描仍找不到空位，说明网格已满
			if (!placed)
				break;
		}
		return created;
	}
}