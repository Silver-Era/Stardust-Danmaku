#include "功能自检.h"
#include "设置系统.h"
#include "通用算法.h"
#include "资源.h"
#include "四叉树管理器.h"
#include "事件中心.h"
#include "角色管理器.h"

/*
功能自检实现

说明：自检全程不创建窗口，只驱动逻辑层，可在无图形环境下运行
*/

namespace Gluttonous_Snake
{
	//通过项计数
	static int passed_count = 0;
	//失败项计数
	static int failed_count = 0;

	//单项检查并输出结果
	static void check(bool ok, const char* name)
	{
		if (ok)
		{
			passed_count++;
			printf("[通过] %s\n", name);
		}
		else
		{
			failed_count++;
			printf("[失败] %s\n", name);
		}
	}

	//====一、位段编码往返====//
	static void test_bit_round_trip(void)
	{
		//遍历全部 8 位取值，按资源压缩位段写入再读出
		bool all_ok = true;
		for (int v = 0; v < 256 && all_ok; ++v)
		{
			//拆解出各字段
			int x_direct = v & 1;
			int x_stlen = (v >> 1) & 0x7;
			int y_direct = (v >> 4) & 1;
			int y_stlen = (v >> 5) & 0x7;

			//写入 8 位
			uint8_t bits = 0;
			bit_set(bits, Set_Soc.X_displace_direct, Set_Soc.X_displace_direct, x_direct);
			bit_set(bits, Set_Soc.X_displace_stlen_begin, Set_Soc.X_displace_stlen_end, x_stlen);
			bit_set(bits, Set_Soc.Y_displace_direct, Set_Soc.Y_displace_direct, y_direct);
			bit_set(bits, Set_Soc.Y_displace_stlen_begin, Set_Soc.Y_displace_stlen_end, y_stlen);

			//读出并重组
			int out = 0;
			out |= bit_calcu(bits, Set_Soc.X_displace_direct, Set_Soc.X_displace_direct);
			out |= bit_calcu(bits, Set_Soc.X_displace_stlen_begin, Set_Soc.X_displace_stlen_end) << 1;
			out |= bit_calcu(bits, Set_Soc.Y_displace_direct, Set_Soc.Y_displace_direct) << 4;
			out |= bit_calcu(bits, Set_Soc.Y_displace_stlen_begin, Set_Soc.Y_displace_stlen_end) << 5;

			if (out != v)
				all_ok = false;
		}
		check(all_ok, "8 位资源压缩编码往返（256 种取值）");
	}

	//====二、方向映射====//
	static void test_direct_mapping(void)
	{
		//反向两次应回到原方向
		bool opposite_ok = true;
		for (int d = 0; d < Set_Chr.move_direct_num; ++d)
		{
			if (direct_opposite(direct_opposite(d)) != d)
				opposite_ok = false;
		}
		check(opposite_ok, "方向反向映射自洽");

		//副方向缺失时合成结果应为主方向
		bool compose_ok = true;
		for (int d = 0; d < Set_Chr.move_direct_num; ++d)
		{
			if (direct_compose(d, Set_Gen.None_Move_Dire) != d)
				compose_ok = false;
		}
		//主纵副横与主横副纵应一致
		if (direct_compose(Set_Chr.Dir_N, Set_Chr.Dir_W) != Set_Chr.Dir_NW)
			compose_ok = false;
		if (direct_compose(Set_Chr.Dir_W, Set_Chr.Dir_N) != Set_Chr.Dir_NW)
			compose_ok = false;
		check(compose_ok, "复合方向合成映射");

		//各方向单位位移互不相同
		bool offset_ok = true;
		for (int a = 0; a < Set_Chr.move_direct_num && offset_ok; ++a)
		{
			for (int b = 0; b < Set_Chr.move_direct_num; ++b)
			{
				if (a == b)
					continue;
				coord_int oa = direct_offset(a);
				coord_int ob = direct_offset(b);
				if (oa.X == ob.X && oa.Y == ob.Y)
					offset_ok = false;
			}
		}
		check(offset_ok, "八方向单位位移互异");
	}

	//====三、有序容器二分查找====//
	static void test_binary_search(void)
	{
		vector<int> sorted{ 1, 3, 5, 7, 9, 11 };

		//命中元素
		int hit = engine::binary_search(sorted, 7, std::less{});
		//未命中元素
		int miss = engine::binary_search(sorted, 4, std::less{});

		check(hit == 3 && miss == -1, "有序容器二分查找（命中与未命中）");
	}

	//====四、四叉树管理器====//
	static void test_tree_manager(void)
	{
		Tree_Manager manager;
		//最小区块与边长上限
		manager.set_block_size(16);
		manager.set_max_size(4096);
		//数据迁移回调（合并前提）
		manager.callback_sign(Source::copy_food_corpse_block);

		//智能创建
		vector<coord_int> seeds{ {100, 100}, {200, 200}, {-300, 120} };
		manager.qurdtree_create_smart(seeds);
		check(manager.tree_num_get() > 0, "四叉树智能创建");

		//单点查询（句柄持有区块所有权，删除句柄即释放区块）
		tree_manager_handle<Source>* handle = nullptr;
		manager.block_info_seek(handle, coord_int{ 100, 100 });
		check(handle != nullptr && handle->ptr_data != nullptr, "四叉树单点查询");
		//释放句柄与区块
		delete handle;
		handle = nullptr;

		//范围查询
		vector<tree_manager_handle<Source>> blocks{};
		manager.block_info_seek(blocks, coord_range{ -16, 16, 16, -16 });
		check(blocks.empty() == false, "四叉树范围查询");

		//合并调用（分组结构应为每组若干旧树）
		vector<vector<uint16_t>> old_group{};
		vector<uint16_t> new_id{};
		manager.qurdtree_merge(old_group, new_id);
		//每组与每个新编号一一对应
		bool merge_ok = (old_group.size() == new_id.size());
		check(merge_ok, "四叉树合并编号对应");
	}

	//====五、角色管理器与履带队列====//
	static void test_character_manager(void)
	{
		//设置初始化与食物分布参数
		settings_init();
		Source::set_food_info_block(1.5);

		//装配管理器
		Tree_Manager manager;
		manager.set_block_size(16);
		manager.set_max_size(4096);
		manager.callback_sign(Source::copy_food_corpse_block);

		Event_Center center;
		center.get_seek_tool(&manager);

		Character_Manager char_manager;
		char_manager.sign_qurdtree_manager(&manager);
		char_manager.event_center_sign(&center);

		//创建角色
		char_manager.char_create(30, Set_Chr.primary_stlen, CREATE_AI);
		char_manager.char_create(1, Set_Chr.primary_stlen, CREATE_PLAYER);

		int created = 0;
		char_manager.is_character_many(created);
		check(created > 0, "角色管理器创建角色");

		//驱动逻辑帧，检验履带队列成长与坐标稳定性
		bool body_ok = true;
		bool all_finite = true;
		for (int frame = 0; frame < 240; ++frame)
		{
			char_manager.char_act();

			//逐帧检查全部角色的蛇身坐标
			const vector<char_group_info>& groups = char_manager.char_transmit();
			for (const auto& group : groups)
			{
				for (const auto& info : group.group)
				{
					vector<coord_float> body{};
					info.entity->coord_transmit_all(body);

					//蛇身节数不得低于初始长度
					if (static_cast<int>(body.size()) < Set_Chr.primary_stlen)
						body_ok = false;

					//坐标必须为有限值
					for (const auto& p : body)
					{
						if (!std::isfinite(p.X) || !std::isfinite(p.Y))
							all_finite = false;
					}
				}
			}
		}
		check(body_ok, "履带队列蛇身节数不低于初始长度（成长无截断）");
		check(all_finite, "蛇身坐标全程为有限值（无 NaN/Inf 闪烁）");

		//行动若干帧后角色仍存在（死亡注销路径未破坏容器）
		int alive = 0;
		char_manager.is_character_many(alive);
		check(alive > 0, "角色行动后容器完好（延迟注销生效）");
	}

	//运行无头自检
	int run_self_test(void)
	{
		//通过/失败项清零
		passed_count = 0;
		failed_count = 0;

		printf("==================== 无头自检开始 ====================\n");

		//逐项执行
		test_bit_round_trip();
		test_direct_mapping();
		test_binary_search();
		test_tree_manager();
		test_character_manager();

		printf("==================== 无头自检结束 ====================\n");
		printf("通过 %d 项，失败 %d 项\n", passed_count, failed_count);

		return failed_count;
	}
}