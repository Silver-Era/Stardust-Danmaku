#ifndef THIS_WORLD_H
#define THIS_WORLD_H

#include "前置头文件包含.h"
#include "公共类型.h"

/*
世界
只负责食物网格的存储与增删
不参与角色逻辑，保证模块职责单一
*/

namespace snake
{
	//食物网格容器
	class World
	{
	public:
		//默认构造函数，构建空世界
		World();

		//清空世界中的全部食物
		void reset();

		//坐标越界判断
		bool in_bounds(const int x, const int y) const;

		//指定格子是否存在食物
		bool has_food(const int x, const int y) const;

		//在指定格子放置食物
		void add_food(const int x, const int y);

		//移除指定格子的食物
		void eat_food(const int x, const int y);

		//随机生成指定数量的食物
		//返回实际生成的数量
		int spawn_food(const int count);

		//当前食物总数
		int food_count() const { return food_num; }

		//食物网格只读访问
		const std::vector<uint8_t>& food_grid() const { return food; }

		//横向格数
		int width() const { return GRID_W; }
		//纵向格数
		int height() const { return GRID_H; }

	private:
		//食物占用标记，0 表示空，1 表示有食物
		std::vector<uint8_t> food;
		//当前食物总数
		int food_num = 0;
	};
}

#endif