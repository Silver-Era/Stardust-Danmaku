#ifndef THIS_QUADTREE_MANAGER_H
#define THIS_QUADTREE_MANAGER_H

#include "资源.h"

/*
四叉树管理器（业务层封装）

设计来源：旧实现 四叉树管理器.h
  旧实现该文件为空壳（仅有包含卫），类 Qurdtree_Manager<T> 从未定义，
  但角色管理器 / 事件中心 / 渲染器 / 主调函数均按契约调用它。
  本实现按调用方反推出的契约重建，并接入引擎层 engine::Quadtree_Manager<Source>。

职责：
<1>树编号    引擎 tree_record 不携带编号，业务层维护"根坐标 -> 编号"映射
<2>智能创建  转发引擎 qurdtree_build_smart
<3>区块查询  转发引擎 seek，并接管返回区块指针的所有权（引擎不回收）
<4>归属查询  由根坐标 + 边长自算管辖范围（引擎 tree_record 的 tree 指针为私有）
<5>相邻查询  由管辖范围相交判定（引擎 next_tree_seek 为私有，业务层不可用）
<6>合并      转发引擎 qurdtree_merge，并用编号表 diff 推出"旧树组 -> 新树"映射
*/

namespace Gluttonous_Snake
{
	//四叉树管理器
	class Tree_Manager
	{
	public:
		//构造函数
		Tree_Manager();
		//析构函数
		~Tree_Manager();

		//——————设置——————//
	public:
		//最小区块单元大小设置
		void set_block_size(const uint64_t& size);
		//四叉树边长上限设置
		void set_max_size(const uint64_t& size);
		//四叉树边长下限设置
		void set_min_size(const uint64_t& size);
		//数据迁移回调注册（供引擎合并时搬运区块数据）
		void callback_sign(const std::function<void(engine::tree_chunk_data<Source>& receiver,
			engine::tree_chunk_data<Source>& transmiter)>& way);

		//——————创建——————//
	public:
		//四叉树智能创建
		void qurdtree_create_smart(const vector<coord_int>& coord_set);

		//——————查询——————//
	public:
		//单区块信息查询（结果句柄持有区块所有权，无需外部释放）
		void block_info_seek(tree_manager_handle<Source>*& receiver, const coord_int& target);
		//范围区块信息查询（结果句柄各自持有区块所有权）
		void block_info_seek(vector<tree_manager_handle<Source>>& receiver, const coord_range& target_range);

		//——————归属——————//
	public:
		//坐标归属查询
		//tree_ID 为传入传出参数：传入待校验编号
		//target 属于该编号四叉树则返回 true（编号不变）
		//否则回写实际所属编号（无所属则写 0）并返回 false
		bool coord_belong_get(const coord_int& target, uint16_t& tree_ID);
		//范围归属查询：1=完全落在该四叉树内，2=跨越四叉树，0=编号无效
		int range_belong_get(const coord_range& target_range, const uint16_t& tree_ID);
		//相邻四叉树查询
		void next_tree_get(const uint16_t& tree_ID, vector<uint16_t>& receiver);

		//——————维护——————//
	public:
		//四叉树数量获取
		int tree_num_get(void);
		//四叉树合并
		//输出被合并的旧树编号组（每组 4 个）与合并后的新树编号
		void qurdtree_merge(vector<vector<uint16_t>>& old_group, vector<uint16_t>& new_id);

		//——————内部数据——————//
	private:
		//四叉树编号登记单元
		struct tree_tag
		{
			//四叉树根节点坐标
			engine::Point2d root{ 0.5, 0.5 };
			//四叉树边长
			uint64_t size = 0;
			//四叉树编号（从 1 开始，0 为无效标记）
			uint16_t ID = 0;
		};

		//引擎四叉树管理器核心
		engine::Quadtree_Manager<Source> core{};
		//四叉树编号登记表
		vector<tree_tag> tree_tags{};
		//编号分配计数（自 1 起）
		uint16_t next_tree_ID = 1;

		//——————内部辅助——————//
	private:
		//编号表与引擎序列同步（新树发号，消失树退休）
		void tree_tags_sync(void);
		//由点坐标查所属四叉树编号（未命中返回 0）
		uint16_t tree_id_of_point(const engine::Point2d& target) const;
		//由编号查登记单元（未命中返回 nullptr）
		const tree_tag* tree_tag_get(const uint16_t& tree_ID) const;
		//四叉树管辖范围计算（与引擎 Quadtree::manage_range_calcu 同式）
		static void manage_range_calcu(engine::Rect2l& receiver, const engine::Point2d& root,
			const uint64_t tree_size);
		//坐标是否落在范围内
		static bool coord_in_range(const engine::Rect2l& range, const engine::Point2d& target);
		//两范围是否相交
		static bool range_intersect(const engine::Rect2l& left_range, const engine::Rect2l& right_range);
	};
}

#endif