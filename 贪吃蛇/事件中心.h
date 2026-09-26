#ifndef THIS_EVENT_CENTER_H
#define THIS_EVENT_CENTER_H

#include "四叉树管理器.h"
#include "角色.h"

/*
事件中心

设计来源：旧实现 事件中心.h / 事件中心.cpp
落点说明：
<1>四叉树管理器由旧空壳模板 Qurdtree_Manager<Source> 改为业务封装非模板 Tree_Manager
<2>单区块查询句柄由旧裸指针成员改为成员持有并随对象析构，消除旧实现句柄泄漏
<3>不保留旧 approch_faset_incident_gen 空声明：旧实现仅声明未实现且无调用者
<4>事件距离位段由旧单比特 distence 改为两位 distence_begin..distence_end，
   使 char_update_mode::ALERT(2) 可被完整承载
<5>食物/尸体简单事件的距离档位写入"本事件"而非"末位事件"：
   旧实现统一写 incident_value.back()，尸体方向合并时会把距离写到无关事件上
<6>其余实体事件的距离档位改由标志位汇总判定：
   旧实现在遍历各节蛇身时按"当前事件类型"决定是否写距离，结果依赖蛇身节序，
   同一场景因节序不同可得到不同事件
<7>其余实体蛇头不可见时取各节蛇身方向众数：
   旧实现以"数量最大值"作为方向取值（方向位被写入节数而非方向编号），属缺陷
*/

namespace Gluttonous_Snake
{
	//事件中心
	class Event_Center
	{
	public:
		//构造函数
		Event_Center();
		//析构函数
		~Event_Center();

	public:
		//获取数据查询工具
		void get_seek_tool(Tree_Manager* tool);
		//事件生成总函数
		void incident_gen(vector<char_group_info>& group);

	private:
		//范围归属判断
		bool is_pos_in_this_range(const coord_int& coord, const coord_range& range);
		//事件方向设置
		void incident_direct_set(const coord_int& coord_central, const coord_int& coord_other,
			const vector<float>& view_split_line, int& incident_direct);
		//碰撞事件生成
		void crash_incident_gen(vector<vector<incident>>& incident_crash,
			const vector<char_group_info>& group);
		//进食事件生成
		void feed_incident_gen(vector<vector<incident>>& incident_value,
			const vector<char_group_info>& group);
		//食物/尸体分布事件生成
		void food_corpse_distr_incident_gen(const vector<coord_int>& now_block_food_corpse_coord,
			const coord_int& head, const incident_mode& mode, const vector<float>& view_split_line,
			const coord_range& alert_sense_range, const coord_range& exact_sense_range,
			vector<incident>& incident_value);
		//进食及食物/尸体分布事件生成总函数
		void feed_food_corpse_incident_gen(vector<vector<incident>>& incident_value,
			const vector<char_group_info>& group);
		//其余实体分布事件生成子函数
		void entity_distr_incident_gen_core(vector<incident>& incident_enemy,
			const coord_int& subject_coord, const int& center_char, const char_group_info& group,
			const vector<float>& view_split_line, const coord_range& coarse_sense_range,
			const coord_range& alert_sense_range, const coord_range& exact_sense_range);
		//其余实体分布事件生成总函数
		void entity_distr_incident_gen(vector<vector<incident>>& incident_enemy,
			const vector<char_group_info>& group);

	private:
		//四叉树管理器查询工具
		Tree_Manager* seek_tool = nullptr;
		//单区块查询句柄（成员持有，避免逐帧反复分配）
		//所有权说明：句柄所持区块由引擎 new 出，句柄析构时释放
		tree_manager_handle<Source>* handle = nullptr;
	};
}

#endif