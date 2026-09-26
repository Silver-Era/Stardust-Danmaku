#ifndef THIS_COMMON_ALGORITHM_H
#define THIS_COMMON_ALGORITHM_H

#include "设置系统.h"

/*
通用算法模块

设计来源：旧实现 算法辅助工具.h
改动说明：
<1>命名空间由 Game_Engine 改为 Gluttonous_Snake
<2>binary_search 不再自建，直接转发引擎层 engine::binary_search
   引擎层版本支持容器重载与投影函数，与旧实现语义一致（返回相对 first 的索引，失败返回 -1）
<3>bit_calcu / bit_set / bino_distr_calcu 引擎层缺失，按旧实现原样自建
*/

namespace Gluttonous_Snake
{
	//========================================================================
	// 一、特定位数数值提取
	//========================================================================

	//特定位数 数值和计算（引用版本）
	template <typename T>
	void bit_calcu(int& receiver, const T& bits, const int& begin, int end = -1)
	{
		//若未输入结束位则继承开始位
		if (end == -1)
			end = begin;

		receiver = 0;
		//位权重存储
		int weight = 1;
		for (int i = begin; i <= end; ++i)
		{
			//若当前位为一则累加对应权重
			if ((bits >> i) & 1)
				receiver += weight;
			weight <<= 1;
		}
	}

	//特定位数 数值和计算（返回值版本）
	template <typename T>
	int bit_calcu(const T& bits, const int& begin, int end = -1)
	{
		//若未输入结束位则继承开始位
		if (end == -1)
			end = begin;

		//输出值存储
		int output = 0;
		//位权重存储
		int weight = 1;
		for (int i = begin; i <= end; ++i)
		{
			//若当前位为一则累加对应权重
			if ((bits >> i) & 1)
				output += weight;
			weight <<= 1;
		}
		return output;
	}

	//========================================================================
	// 二、特定位数数值写入
	//========================================================================

	//特定位数 数值和设置
	template <typename T>
	void bit_set(T& bits, const int& begin, const int& end, const int& size)
	{
		//清除区间内所有位
		for (int i = begin; i <= end; ++i)
			bits &= ~(1U << i);
		//按位权重写入新值
		int weight = 1;
		for (int i = begin; i <= end; ++i)
		{
			if (size & weight)
				bits |= (1U << i);
			weight <<= 1;
		}
	}

	//========================================================================
	// 三、二项分布概率计算
	//========================================================================

	//二项分布值计算（递推版本）
	inline void bino_distr_calcu(const int& test_time, const int& success_time,
		const double& probability, double& receiver)
	{
		//边界处理：成功概率为零
		if (probability == 0.0)
		{
			receiver = (success_time == 0) ? 1.0 : 0.0;
			return;
		}
		//边界处理：成功概率为一
		if (probability == 1.0)
		{
			receiver = (success_time == test_time) ? 1.0 : 0.0;
			return;
		}

		//递推初始值 P(0) = (1-p)^n
		double pk = pow(1.0 - probability, test_time);
		if (success_time == 0)
		{
			receiver = pk;
			return;
		}

		//递推比率存储
		double ratio = probability / (1.0 - probability);

		//递推到目标成功次数
		for (int k = 1; k <= success_time; ++k)
			pk = pk * (test_time - k + 1) / k * ratio;
		receiver = pk;
	}

	//========================================================================
	// 四、坐标精度转换
	//    引擎层 Point2 无跨精度隐式转换，业务层按需显式转换
	//========================================================================

	//整数坐标 转 单精度坐标
	inline coord_float to_float(const coord_int& coord)
	{
		return coord_float{ static_cast<float>(coord.X), static_cast<float>(coord.Y) };
	}

	//整数坐标 转 双精度坐标
	inline coord_double to_double(const coord_int& coord)
	{
		return coord_double{ static_cast<double>(coord.X), static_cast<double>(coord.Y) };
	}

	//单精度坐标 转 双精度坐标
	inline coord_double to_double(const coord_float& coord)
	{
		return coord_double{ static_cast<double>(coord.X), static_cast<double>(coord.Y) };
	}

	//单精度坐标 转 整数坐标（四舍五入）
	inline coord_int to_int(const coord_float& coord)
	{
		return coord_int{ static_cast<int>(lround(coord.X)), static_cast<int>(lround(coord.Y)) };
	}

	//双精度坐标 转 整数坐标（四舍五入）
	inline coord_int to_int(const coord_double& coord)
	{
		return coord_int{ static_cast<int>(lround(coord.X)), static_cast<int>(lround(coord.Y)) };
	}

	//========================================================================
	// 五、方向体系映射
	//    说明：旧实现以 -direct 取反、以 (main+auxi)*3 合成方向，
	//          依赖已失传的特殊枚举取值，属旧实现缺陷；
	//          本实现改为显式映射，语义与旧意图一致
	//========================================================================

	//反向方向获取
	inline int direct_opposite(const int& direct)
	{
		switch (direct)
		{
		case Set_Chr.Dir_NW: return Set_Chr.Dir_SE;
		case Set_Chr.Dir_NE: return Set_Chr.Dir_SW;
		case Set_Chr.Dir_SW: return Set_Chr.Dir_NE;
		case Set_Chr.Dir_SE: return Set_Chr.Dir_NW;
		case Set_Chr.Dir_W: return Set_Chr.Dir_E;
		case Set_Chr.Dir_E: return Set_Chr.Dir_W;
		case Set_Chr.Dir_N: return Set_Chr.Dir_S;
		case Set_Chr.Dir_S: return Set_Chr.Dir_N;
		}
		return Set_Gen.None_Move_Dire;
	}

	//复合方向合成：主方向 + 副方向
	inline int direct_compose(const int& main_direct, const int& auxi_direct)
	{
		//副方向缺失则为纯轴向方向
		if (auxi_direct == Set_Gen.None_Move_Dire)
			return main_direct;

		//主纵副横
		if (main_direct == Set_Chr.Dir_N && auxi_direct == Set_Chr.Dir_W)
			return Set_Chr.Dir_NW;
		if (main_direct == Set_Chr.Dir_N && auxi_direct == Set_Chr.Dir_E)
			return Set_Chr.Dir_NE;
		if (main_direct == Set_Chr.Dir_S && auxi_direct == Set_Chr.Dir_W)
			return Set_Chr.Dir_SW;
		if (main_direct == Set_Chr.Dir_S && auxi_direct == Set_Chr.Dir_E)
			return Set_Chr.Dir_SE;

		//主横副纵
		if (main_direct == Set_Chr.Dir_W && auxi_direct == Set_Chr.Dir_N)
			return Set_Chr.Dir_NW;
		if (main_direct == Set_Chr.Dir_E && auxi_direct == Set_Chr.Dir_N)
			return Set_Chr.Dir_NE;
		if (main_direct == Set_Chr.Dir_W && auxi_direct == Set_Chr.Dir_S)
			return Set_Chr.Dir_SW;
		if (main_direct == Set_Chr.Dir_E && auxi_direct == Set_Chr.Dir_S)
			return Set_Chr.Dir_SE;

		return main_direct;
	}

	//方向单位位移向量获取（Y 轴向上为正）
	inline coord_int direct_offset(const int& direct)
	{
		switch (direct)
		{
		case Set_Chr.Dir_NW: return coord_int{ -1, 1 };
		case Set_Chr.Dir_NE: return coord_int{ 1, 1 };
		case Set_Chr.Dir_SW: return coord_int{ -1, -1 };
		case Set_Chr.Dir_SE: return coord_int{ 1, -1 };
		case Set_Chr.Dir_W: return coord_int{ -1, 0 };
		case Set_Chr.Dir_E: return coord_int{ 1, 0 };
		case Set_Chr.Dir_N: return coord_int{ 0, 1 };
		case Set_Chr.Dir_S: return coord_int{ 0, -1 };
		}
		return coord_int{ 0, 0 };
	}

	//========================================================================
	// 六、引擎层二分查找转发
	//========================================================================

	//使用引擎层二分查找通用算法
	using engine::binary_search;
	using engine::range_binary_search;
}

//使用位操作通用算法
using Gluttonous_Snake::bit_set;
using Gluttonous_Snake::bit_calcu;
//使用二项式值计算算法
using Gluttonous_Snake::bino_distr_calcu;

#endif