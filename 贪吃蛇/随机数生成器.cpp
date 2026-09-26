#include "随机数生成器.h"

//使用标准命名空间中的时间工具
using std::chrono::steady_clock;

namespace snake
{
	//全局随机数生成器实例
	Random_Generator 全局随机数;

	//PCG32 核心：输出一个 32 位随机数
	uint32_t Random_Generator::pcg32_random_raw()
	{
		//保存旧状态，用于计算输出
		const uint64_t old_state = g_pcg32.state;
		//推进状态
		g_pcg32.state = old_state * 6364136223846793005ULL + g_pcg32.inc;
		//计算异或移位结果
		const uint32_t xorshifted = static_cast<uint32_t>(((old_state >> 18u) ^ old_state) >> 27u);
		//计算旋转量
		const uint32_t rot = static_cast<uint32_t>(old_state >> 59u);
		//旋转输出，保证分布均匀
		return (xorshifted >> rot) | (xorshifted << ((-static_cast<int>(rot)) & 31));
	}

	//以指定种子初始化状态
	void Random_Generator::pcg32_seed_init(const uint64_t seed_out)
	{
		g_pcg32.state = 0;
		g_pcg32.inc = (seed_out << 1u) | 1u;
		//预热一次，打散初始状态
		(void)pcg32_random_raw();
	}

	//以时间作为种子初始化状态
	void Random_Generator::pcg32_seed_init()
	{
		//获取高精度时钟计数
		const uint64_t tick = static_cast<uint64_t>(
			steady_clock::now().time_since_epoch().count());
		//混合进程启动时间，降低不同实例间的相关性
		pcg32_seed_init(tick ^ 0x9E3779B97F4A7C15ULL);
	}

	//默认构造函数
	Random_Generator::Random_Generator()
	{
		pcg32_seed_init();
	}

	//指定种子构造函数
	Random_Generator::Random_Generator(const uint64_t seed_out)
	{
		pcg32_seed_init(seed_out);
	}

	//生成一个 64 位随机数
	int64_t Random_Generator::operator()()
	{
		//组合两次 32 位输出
		const uint64_t high = pcg32_random_raw();
		const uint64_t low = pcg32_random_raw();
		return static_cast<int64_t>((high << 32) | low);
	}

	//生成 [min, max] 范围内的随机数（拒绝采样，无偏）
	int64_t Random_Generator::pcg64_random_range(int64_t min, int64_t max)
	{
		//保证 min <= max
		if (min > max)
		{
			const int64_t temp = min;
			min = max;
			max = temp;
		}

		//计算区间长度
		const uint64_t range = static_cast<uint64_t>(max - min) + 1ULL;
		//整型全范围直接返回
		if (range == 0)
			return operator()();
		//区间长度为 1 时直接返回下界
		if (range == 1)
			return min;

		//拒绝采样上限，保证取模均匀
		const uint64_t limit = UINT64_MAX - UINT64_MAX % range;
		uint64_t sample = 0;
		do
		{
			sample = static_cast<uint64_t>(operator()());
		} while (sample >= limit);
		return min + static_cast<int64_t>(sample % range);
	}

	//对外接口：区间随机数
	int64_t Random_Generator::operator()(const int64_t min, const int64_t max)
	{
		return pcg64_random_range(min, max);
	}
}