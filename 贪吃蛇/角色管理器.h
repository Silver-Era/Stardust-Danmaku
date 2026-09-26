#ifndef THIS_CHARACTER_MANAGER_H
#define THIS_CHARACTER_MANAGER_H

#include "角色.h"
#include "事件中心.h"

/*
角色管理器

设计来源：旧实现 角色管理器.h / 角色管理器.cpp
落点说明：
<1>四叉树管理器由旧空壳模板 Qurdtree_Manager<T> 改为业务封装非模板 Tree_Manager
<2>合并反馈由未定义的 merge_feedback<T> 改为公共类型中的 merge_feedback
<3>角色注销改为"延迟注销"：旧实现在 char_act 行动循环中经死亡回调立即 delete 实体，
   会破坏正在遍历的 Char_store 分组容器（迭代器/索引失效）；
   本实现先入待注销队列，行动循环结束后统一注销
<4>新增四叉树合并检查节奏：每 Set_Chr.merge_check_interval 帧检查一次合并
*/

namespace Gluttonous_Snake
{
	//角色管理器
	class Character_Manager
	{
	private:
		//角色存储（按蛇头所属四叉树编号分组）
		vector<char_group_info> Char_store{};
		//事件中心存储
		Event_Center* event_center = nullptr;
		//四叉树管理器查询工具
		Tree_Manager* seek_tool = nullptr;
		//随机数生成器
		engine::Random_Generator gen{};
		//待注销角色队列（延迟注销）
		vector<Character*> pending_delete{};
		//四叉树合并检查帧计数
		int merge_check_time = 0;

	public:
		//角色创建
		void char_create(const int& num, const int& stlen, const char_create_mode& mode);
	private:
		//角色分组
		void char_sort(vector<char_group_info>& receiver, char_group_info& process_object);
		//角色分组追加
		void char_sort_add(vector<char_group_info>& divide_result);
		//角色分组校准
		void char_sort_correct(void);
		//角色注销（入待注销队列）
		void char_delete(Character* entity);
		//待注销角色统一注销
		void pending_delete_flush(void);
	public:
		//角色行动
		void char_act(void);
		//角色坐标信息发送
		const vector<char_group_info>& char_transmit(void);
		//事件中心注册
		void event_center_sign(Event_Center* ob);
		//四叉树管理器注册
		void sign_qurdtree_manager(Tree_Manager* tool);
		//四叉树合并信息接收
		void tree_change_info_receive(merge_feedback& info);
		//角色数量信息问询
		void is_character_many(int& num);
	};
}

#endif