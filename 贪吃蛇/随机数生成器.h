#ifndef THIS_RANDOM_GENERATOR_H
#define THIS_RANDOM_GENERATOR_H

#include "前置头文件包含.h"

/*
随机数生成器
采用 PCG32 算法，速度快且分布均匀
提供全局唯一实例，供食物生成与 AI 决策使用
*/

namespace snake
{
	// PCG32 伪随机数生成器
	class Random_Generator
	{
	private:
		// PCG32 状态结构体
		struct pcg32
		{
			uint64_t state = 0;
			uint64_t inc = 0;
		} g_pcg32;

		// 生成一个 32 位原始随机数
		uint32_t pcg32_random_raw();

		// 生成 [min, max] 范围内的 64 位随机数（无偏）
		int64_t pcg64_random_range(int64_t min, int64_t max);

	public:
		// 以时间与计时器作为种子
		Random_Generator();
		// 以指定种子初始化
		explicit Random_Generator(uint64_t seed_out);

		// 种子初始化
		void pcg32_seed_init(uint64_t seed_out);
		void pcg32_seed_init();

		// 生成一个 64 位随机数
		int64_t operator()();
		// 生成 [min, max] 范围内的随机数（包含两端）
		int64_t operator()(int64_t min, int64_t max);
	};

	// 全局随机数生成器
	extern Random_Generator 全局随机数;
}

#endif