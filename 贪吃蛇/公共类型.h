#ifndef THIS_PUBLIC_TYPES_H
#define THIS_PUBLIC_TYPES_H

#include "前置头文件包含.h"

/*
公共类型
定义全局网格坐标、方向枚举、网格尺寸常量等基础数据
是各模块之间数据交换的统一约定
*/

namespace snake
{
	// 逻辑网格坐标
	// 以格子为单位，X 向右递增，Y 向下递增
	struct coord_int
	{
		int X = 0;
		int Y = 0;

		// 默认构造函数
		coord_int() = default;
		// 构造函数
		coord_int(const int x, const int y) : X(x), Y(y) {}

		// 相等运算符重载
		bool operator==(const coord_int& other) const
		{
			return X == other.X && Y == other.Y;
		}
		// 不等运算符重载
		bool operator!=(const coord_int& other) const
		{
			return !(*this == other);
		}
		// 加法运算符重载，用于坐标步进
		coord_int operator+(const coord_int& other) const
		{
			return coord_int(X + other.X, Y + other.Y);
		}
		// 减法运算符重载
		coord_int operator-(const coord_int& other) const
		{
			return coord_int(X - other.X, Y - other.Y);
		}
		// 曼哈顿距离
		int manhattan(const coord_int& other) const
		{
			return std::abs(X - other.X) + std::abs(Y - other.Y);
		}
	};

	// 移动方向
	enum class direct
	{
		none = 0,
		up,
		down,
		left,
		right
	};

	// 方向对应的网格步进量
	inline coord_int direct_step(const direct way)
	{
		switch (way)
		{
		case direct::up:
			return coord_int(0, -1);
		case direct::down:
			return coord_int(0, 1);
		case direct::left:
			return coord_int(-1, 0);
		case direct::right:
			return coord_int(1, 0);
		default:
			return coord_int(0, 0);
		}
	}

	// 取反方向
	inline direct opposite_direct(const direct way)
	{
		switch (way)
		{
		case direct::up:
			return direct::down;
		case direct::down:
			return direct::up;
		case direct::left:
			return direct::right;
		case direct::right:
			return direct::left;
		default:
			return direct::none;
		}
	}

	// 判断两个方向是否互为反向
	// 蛇不允许直接掉头
	inline bool is_opposite(const direct first, const direct second)
	{
		const bool vertical = (first == direct::up && second == direct::down) ||
			(first == direct::down && second == direct::up);
		const bool horizontal = (first == direct::left && second == direct::right) ||
			(first == direct::right && second == direct::left);
		return vertical || horizontal;
	}

	// 蛇的类型标记
	enum class snake_kind
	{
		player = 0,
		ai
	};

	// 网格尺寸常量
	// 单格边长（世界像素）
	inline constexpr int CELL_PX = 16;
	// 网格横向格数
	inline constexpr int GRID_W = 80;
	// 网格纵向格数
	inline constexpr int GRID_H = 50;
	// 窗口宽度（等于世界宽度，无需摄像机滚动）
	inline constexpr int WINDOW_W = GRID_W * CELL_PX;
	// 窗口高度
	inline constexpr int WINDOW_H = GRID_H * CELL_PX;

	// 网格坐标转一维索引
	inline int cell_index(const int x, const int y)
	{
		return y * GRID_W + x;
	}

	// 网格坐标越界判断
	inline bool in_bounds(const int x, const int y)
	{
		return x >= 0 && y >= 0 && x < GRID_W && y < GRID_H;
	}
}

#endif