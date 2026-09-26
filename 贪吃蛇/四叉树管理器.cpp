#include "四叉树管理器.h"

/*
四叉树管理器实现

关键点：
<1>引擎 Quadtree_Manager::seek 返回的 tree_chunk_data<Source>* 由引擎 new 出
   引擎不在任何地方回收，故本层句柄 tree_manager_handle 负责 delete
<2>引擎 tree_record 的 tree 指针为私有，业务层无法调用 manage_range_calcu
   故本层按同式自算管辖范围（root 与 size 均公开可读）
*/

namespace Gluttonous_Snake
{
	//====构造函数====//
	Tree_Manager::Tree_Manager()
	{
		//使用引擎默认设置：最小区块 16、边长下限 256、边长上限 65536
	}

	//====析构函数====//
	Tree_Manager::~Tree_Manager()
	{
		//core 析构即卸载全部四叉树
	}

	//====最小区块单元大小设置====//
	void Tree_Manager::set_block_size(const uint64_t& size)
	{
		core.set_block_size(size);
	}

	//====四叉树边长上限设置====//
	void Tree_Manager::set_max_size(const uint64_t& size)
	{
		core.set_max_size(size);
	}

	//====四叉树边长下限设置====//
	void Tree_Manager::set_min_size(const uint64_t& size)
	{
		core.set_min_size(size);
	}

	//====数据迁移回调注册====//
	void Tree_Manager::callback_sign(const std::function<void(engine::tree_chunk_data<Source>& receiver,
		engine::tree_chunk_data<Source>& transmiter)>& way)
	{
		//引擎合并四叉树时必须已注册数据迁移回调，否则合并不会执行
		core.callback_register(way);
	}

	//====四叉树智能创建====//
	void Tree_Manager::qurdtree_create_smart(const vector<coord_int>& coord_set)
	{
		//转发引擎智能创建
		core.qurdtree_build_smart(coord_set);
		//同步编号表
		tree_tags_sync();
	}

	//====单区块信息查询====//
	void Tree_Manager::block_info_seek(tree_manager_handle<Source>*& receiver, const coord_int& target)
	{
		//引擎查询结果存储
		engine::tree_chunk_data<Source>* chunk = nullptr;
		//稳定模式查询：坐标未被覆盖时会在现有树内建路或新建树
		core.seek(chunk, target, true);
		//查询可能新建四叉树，先同步编号表
		tree_tags_sync();
		//若查询失败则保持接收者原状
		if (chunk == nullptr)
			return;

		//由区块中心反查所属四叉树编号
		uint16_t tree_ID = tree_id_of_point(chunk->node);
		//若接收者尚未建立则先建立
		if (receiver == nullptr)
			receiver = new tree_manager_handle<Source>();
		//接管区块所有权
		receiver->reset(tree_ID, chunk);
	}

	//====范围区块信息查询====//
	void Tree_Manager::block_info_seek(vector<tree_manager_handle<Source>>& receiver,
		const coord_range& target_range)
	{
		//引擎查询结果存储
		vector<engine::tree_chunk_data<Source>*> chunks{};
		core.seek(chunks, target_range, true);
		//查询可能新建四叉树，先同步编号表
		tree_tags_sync();

		for (auto* chunk : chunks)
		{
			//引擎在个别分支可能写入空指针，需跳过
			if (chunk == nullptr)
				continue;
			//由区块中心反查所属四叉树编号
			uint16_t tree_ID = tree_id_of_point(chunk->node);
			//句柄接管区块所有权
			receiver.emplace_back(tree_ID, chunk);
		}
	}

	//====坐标归属查询====//
	bool Tree_Manager::coord_belong_get(const coord_int& target, uint16_t& tree_ID)
	{
		//查询传入编号对应的登记单元
		const tree_tag* tag = tree_tag_get(tree_ID);
		if (tag != nullptr)
		{
			//计算该四叉树管辖范围
			engine::Rect2l range{};
			manage_range_calcu(range, tag->root, tag->size);
			//若坐标落在该范围内则归属成立
			if (coord_in_range(range, to_double(target)))
				return true;
		}

		//归属不成立：回写实际所属编号（无所属则为 0）
		tree_ID = tree_id_of_point(to_double(target));
		return false;
	}

	//====范围归属查询====//
	int Tree_Manager::range_belong_get(const coord_range& target_range, const uint16_t& tree_ID)
	{
		//查询传入编号对应的登记单元
		const tree_tag* tag = tree_tag_get(tree_ID);
		//编号无效
		if (tag == nullptr)
			return 0;

		//计算该四叉树管辖范围
		engine::Rect2l range{};
		manage_range_calcu(range, tag->root, tag->size);
		//范围完全落在该四叉树内
		if (target_range.left >= range.left && target_range.right <= range.right &&
			target_range.down >= range.down && target_range.up <= range.up)
			return 1;
		//范围跨越四叉树
		return 2;
	}

	//====相邻四叉树查询====//
	void Tree_Manager::next_tree_get(const uint16_t& tree_ID, vector<uint16_t>& receiver)
	{
		//查询传入编号对应的登记单元
		const tree_tag* tag = tree_tag_get(tree_ID);
		if (tag == nullptr)
			return;

		//计算主体四叉树管辖范围
		engine::Rect2l center_range{};
		manage_range_calcu(center_range, tag->root, tag->size);

		//遍历全部四叉树求管辖范围相交者
		for (auto& other : tree_tags)
		{
			//跳过自身
			if (other.ID == tree_ID)
				continue;
			engine::Rect2l other_range{};
			manage_range_calcu(other_range, other.root, other.size);
			if (range_intersect(center_range, other_range))
				receiver.push_back(other.ID);
		}
	}

	//====四叉树数量获取====//
	int Tree_Manager::tree_num_get(void)
	{
		return static_cast<int>(tree_tags.size());
	}

	//====四叉树合并====//
	void Tree_Manager::qurdtree_merge(vector<vector<uint16_t>>& old_group, vector<uint16_t>& new_id)
	{
		//快照合并前的编号表
		vector<tree_tag> before = tree_tags;
		//执行引擎合并（未注册数据迁移回调时引擎内部直接跳过）
		core.qurdtree_merge();
		//同步编号表：消失的树退休，新树获得新编号
		tree_tags_sync();

		//逐个检查合并后新出现的四叉树
		for (auto& now : tree_tags)
		{
			//判断该四叉树是否为本次新出现
			bool is_new = true;
			for (auto& old : before)
			{
				if (old.root == now.root)
				{
					is_new = false;
					break;
				}
			}
			if (is_new == false)
				continue;

			//计算新四叉树管辖范围
			engine::Rect2l range{};
			manage_range_calcu(range, now.root, now.size);

			//收集落入该范围内且已消失的旧四叉树编号
			vector<uint16_t> group{};
			for (auto& old : before)
			{
				//若旧四叉树仍然在场则跳过
				bool still_alive = false;
				for (auto& live : tree_tags)
				{
					if (live.root == old.root)
					{
						still_alive = true;
						break;
					}
				}
				if (still_alive == true)
					continue;
				//旧四叉树根节点落入新四叉树管辖范围即视为其子块
				if (coord_in_range(range, old.root))
					group.push_back(old.ID);
			}

			//无子块则不记录（避免把引擎自身的新建行为误判为合并）
			if (group.empty())
				continue;

			old_group.push_back(group);
			new_id.push_back(now.ID);
		}
	}

	//====编号表同步====//
	void Tree_Manager::tree_tags_sync(void)
	{
		//获取引擎四叉树序列
		const auto& records = core.records_get();
		//新编号表存储
		vector<tree_tag> fresh{};
		fresh.reserve(records.size());

		for (auto* record : records)
		{
			//按根坐标沿用旧编号
			uint16_t tree_ID = 0;
			for (auto& old : tree_tags)
			{
				if (old.root == record->root)
				{
					tree_ID = old.ID;
					break;
				}
			}
			//未登记过则分配新编号
			if (tree_ID == 0)
				tree_ID = next_tree_ID++;

			fresh.push_back(tree_tag{ record->root, record->size, tree_ID });
		}

		//替换编号表
		tree_tags.swap(fresh);
	}

	//====由点坐标查所属四叉树编号====//
	uint16_t Tree_Manager::tree_id_of_point(const engine::Point2d& target) const
	{
		for (auto& tag : tree_tags)
		{
			engine::Rect2l range{};
			manage_range_calcu(range, tag.root, tag.size);
			if (coord_in_range(range, target))
				return tag.ID;
		}
		//无所属
		return 0;
	}

	//====由编号查登记单元====//
	const Tree_Manager::tree_tag* Tree_Manager::tree_tag_get(const uint16_t& tree_ID) const
	{
		for (auto& tag : tree_tags)
		{
			if (tag.ID == tree_ID)
				return &tag;
		}
		return nullptr;
	}

	//====四叉树管辖范围计算====//
	void Tree_Manager::manage_range_calcu(engine::Rect2l& receiver, const engine::Point2d& root,
		const uint64_t tree_size)
	{
		//四叉树中心均为浮点坐标，存在初始 0.5 偏移需先行抵消
		int64_t half_span = static_cast<int64_t>(tree_size / 2 - 1);
		receiver.left = static_cast<int64_t>(root.X - 0.5) - half_span;
		receiver.right = static_cast<int64_t>(root.X + 0.5) + half_span;
		receiver.down = static_cast<int64_t>(root.Y - 0.5) - half_span;
		receiver.up = static_cast<int64_t>(root.Y + 0.5) + half_span;
	}

	//====坐标是否落在范围内====//
	bool Tree_Manager::coord_in_range(const engine::Rect2l& range, const engine::Point2d& target)
	{
		return target.X >= static_cast<double>(range.left) && target.X <= static_cast<double>(range.right) &&
			target.Y >= static_cast<double>(range.down) && target.Y <= static_cast<double>(range.up);
	}

	//====两范围是否相交====//
	bool Tree_Manager::range_intersect(const engine::Rect2l& left_range, const engine::Rect2l& right_range)
	{
		//任一轴分离即不相交
		if (left_range.right < right_range.left || left_range.left > right_range.right)
			return false;
		if (left_range.up < right_range.down || left_range.down > right_range.up)
			return false;
		return true;
	}
}