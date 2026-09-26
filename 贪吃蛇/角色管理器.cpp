#include "角色管理器.h"

/*
角色管理器实现

设计来源：旧实现 角色管理器.cpp
主要修正：
<1>char_sort 旧实现以 process_object.group.size() 作为遍历边界且存在死循环风险，
   本实现改为"降序排序后按编号连缀"
<2>角色注销改为延迟注销（见 序号 3 说明）
<3>补入四叉树合并检查节奏
*/

namespace Gluttonous_Snake
{

//====角色创建====//
void Character_Manager::char_create(const int& num, const int& stlen, const char_create_mode& mode)
{
	//临时角色分组存储
	char_group_info char_temp{};
	//临时生成坐标存储
	coord_float temp_coord_store{};
	//新角色出生坐标存储
	vector<coord_float> now_snake_coord{};
	//全部角色出生坐标存储（整数，供四叉树预创建）
	vector<coord_int> all_snake_coord{};

	//简化表示路径
	auto& birth_range = setter.char_set.birth_range;

	//开始创建新角色
	for (int create_time = 0; create_time < num; create_time++)
	{
		//清除原始内容
		now_snake_coord.clear();
		//重置新角色出生坐标
		temp_coord_store.X = static_cast<float>(gen(birth_range.left, birth_range.right));
		temp_coord_store.Y = static_cast<float>(gen(birth_range.down, birth_range.up));
		//根据外界传入初始长度进行赋值
		for (int time = 0; time < stlen; time++)
			now_snake_coord.push_back(temp_coord_store);
		//记录该坐标
		all_snake_coord.push_back(to_int(temp_coord_store));

		//声明新角色指针
		Character* new_char = nullptr;
		//根据待创建角色类型分配内存
		if (mode == CREATE_PLAYER)
			new_char = new(nothrow) Player(now_snake_coord);
		else if (mode == CREATE_AI)
			new_char = new(nothrow) AI(now_snake_coord);

		//若内存分配失败则直接开始下一流程
		if (new_char == nullptr)
			break;

		//记录新角色类型
		char_type new_type = (mode == CREATE_PLAYER) ? TYPE_PLAYER : TYPE_AI;

		//lambda 封装死亡回调
		auto death_process = [this](Character* entity) -> void
			{
				this->char_delete(entity);
			};
		new_char->callback_sign(death_process);

		//将新创建角色放入临时分组
		char_temp.group.push_back({ new_char, new_type });
	}

	//预输入角色坐标确保四叉树已经创建
	if (all_snake_coord.empty() == false)
	{
		seek_tool->qurdtree_create_smart(all_snake_coord);

		//分组新角色
		vector<char_group_info> divide_result{};
		char_sort(divide_result, char_temp);

		//将新分组与原分组合并/追加
		char_sort_add(divide_result);
	}
}

//====角色分组====//
void Character_Manager::char_sort(vector<char_group_info>& receiver, char_group_info& process_object)
{
	//临时接收器
	vector<char_group_info> temp_receiver{};

	//获取各角色所属四叉树编号
	for (int time = 0; time < process_object.group.size(); time++)
	{
		//简化表示路径
		auto& now_char = process_object.group[time];
		//获取当前蛇头坐标
		coord_int head_coord{};
		now_char.entity->coord_transmit_head(head_coord);
		//获取其所在四叉树编号
		uint16_t tree_ID = 0;
		seek_tool->coord_belong_get(head_coord, tree_ID);
		//移入临时分组
		//char_group_info 的组内集合为 vector，故须再包一层花括号构成单元素集合
		temp_receiver.push_back({ { char_info{ now_char.entity, now_char.type } }, tree_ID });
	}

	//无待处理实体则直接返回
	if (temp_receiver.empty() == true)
		return;

	//按四叉树编号降序排序
	std::ranges::sort(temp_receiver, std::greater{}, &char_group_info::direct_tree_ID);

	/*
	排序后按编号连缀
	说明：旧实现以 process_object.group.size() 作为遍历边界（与待处理实体数量无关），
	      且当末尾元素与前一元素编号不同时存在死循环风险，属旧实现缺陷
	*/
	receiver.push_back({});
	receiver.back().direct_tree_ID = temp_receiver.front().direct_tree_ID;
	receiver.back().group = temp_receiver.front().group;

	for (int now_index = 1; now_index < temp_receiver.size(); now_index++)
	{
		//简化表示路径
		auto& now = temp_receiver[now_index];
		//若与上一分组编号相同则连缀
		if (now.direct_tree_ID == receiver.back().direct_tree_ID)
			receiver.back().group.insert(receiver.back().group.end(), now.group.begin(), now.group.end());
		//否则新建分组
		else
		{
			receiver.push_back({});
			receiver.back().direct_tree_ID = now.direct_tree_ID;
			receiver.back().group = now.group;
		}
	}
}

//====角色分组追加====//
void Character_Manager::char_sort_add(vector<char_group_info>& divide_result)
{
	//将分组结果归并到原角色分组
	for (int merge_time = 0; merge_time < Char_store.size(); merge_time++)
	{
		//简化表示路径
		auto& primary_group = Char_store[merge_time];
		for (int seek_time = 0; seek_time < divide_result.size(); seek_time++)
		{
			//简化表示路径
			auto& new_group = divide_result[seek_time];
			//若存在分组编号相同则连缀
			if (new_group.direct_tree_ID == primary_group.direct_tree_ID)
			{
				primary_group.group.insert(primary_group.group.end(),
					new_group.group.begin(), new_group.group.end());
				//删除被追加的元素
				divide_result.erase(divide_result.begin() + seek_time);
				//回退索引
				seek_time--;
			}
		}
	}

	//若存在新出现的分组则直接追加到分组容器
	if (divide_result.empty() == false)
		Char_store.insert(Char_store.end(), divide_result.begin(), divide_result.end());

	//维持降序，保证二分查找前提
	std::ranges::sort(Char_store, std::greater{}, &char_group_info::direct_tree_ID);
}

//====角色分组校准====//
void Character_Manager::char_sort_correct(void)
{
	//当前检测实体蛇头坐标存储
	coord_int head_coord{};
	//越界实体存储
	char_group_info overstep_snake{};

	//检测实体越界情况
	for (int exam_group = 0; exam_group < Char_store.size(); exam_group++)
	{
		//简化表示路径
		auto& now_group = Char_store[exam_group].group;
		auto& now_tree = Char_store[exam_group].direct_tree_ID;

		//开始检测越界情况
		for (int exam_entity = 0; exam_entity < now_group.size(); exam_entity++)
		{
			//获取当前检测实体蛇头坐标
			now_group[exam_entity].entity->coord_transmit_head(head_coord);

			//检测当前实体是否越界
			//若越界则将其归入越界实体集合
			if (seek_tool->coord_belong_get(head_coord, now_tree) == false)
			{
				//记录越界实体
				overstep_snake.group.push_back({ now_group[exam_entity].entity,
					now_group[exam_entity].type });
				//从原分组中删除该实体
				//避免注销实体时二次删除崩溃
				now_group.erase(now_group.begin() + exam_entity);
				//回退索引，防止跳过下一个元素
				exam_entity--;
			}
		}
	}

	//越界实体分组结果存储
	vector<char_group_info> divide_result{};
	//分组越界实体
	char_sort(divide_result, overstep_snake);

	//将新分组与原分组合并/追加
	char_sort_add(divide_result);
}

//====角色注销====//
void Character_Manager::char_delete(Character* entity)
{
	//空指针不处理
	if (entity == nullptr)
		return;

	/*
	延迟注销
	说明：旧实现在 char_act 行动循环中经死亡回调立即 delete 实体，
	      会破坏正在遍历的 Char_store 分组容器，属旧实现缺陷
	      本实现先入待注销队列，行动循环结束后统一注销
	*/
	pending_delete.push_back(entity);
}

//====待注销角色统一注销====//
void Character_Manager::pending_delete_flush(void)
{
	for (int delete_time = 0; delete_time < pending_delete.size(); delete_time++)
	{
		//当前待注销实体
		Character* entity = pending_delete[delete_time];

		//从各分组中移除该实体
		for (int group_time = 0; group_time < Char_store.size(); group_time++)
		{
			//简化表示路径
			auto& now_group = Char_store[group_time].group;
			for (int now_char = 0; now_char < now_group.size(); now_char++)
			{
				//若指向地址相同则移除该元素
				if (now_group[now_char].entity == entity)
				{
					now_group.erase(now_group.begin() + now_char);
					now_char--;
				}
			}
		}

		//释放待注销实体占有内存
		delete entity;
	}

	//清空待注销队列
	pending_delete.clear();
}

//====角色行动====//
void Character_Manager::char_act(void)
{
	//校准角色分组
	char_sort_correct();

	//发送角色坐标并生成事件
	event_center->incident_gen(Char_store);

	//角色正式行动
	for (int group_time = 0; group_time < Char_store.size(); group_time++)
	{
		//简化表示路径
		auto& now_group = Char_store[group_time].group;
		for (int time = 0; time < now_group.size(); time++)
			now_group[time].entity->move();
	}

	//统一注销本帧死亡实体
	pending_delete_flush();

	//按固定节奏检查四叉树合并
	merge_check_time++;
	if (merge_check_time >= Set_Chr.merge_check_interval)
	{
		merge_check_time = 0;

		//未注册四叉树管理器则跳过
		if (seek_tool == nullptr)
			return;

		//合并输出存储
		vector<vector<uint16_t>> old_group{};
		vector<uint16_t> new_id{};
		//执行合并
		seek_tool->qurdtree_merge(old_group, new_id);

		//若发生合并则重整角色分组
		if (old_group.empty() == false)
		{
			//组装合并反馈信息
			merge_feedback info{};
			for (int group_time = 0; group_time < old_group.size(); group_time++)
			{
				info.old_tree_ID.insert(info.old_tree_ID.end(),
					old_group[group_time].begin(), old_group[group_time].end());
				info.new_tree_ID.push_back(new_id[group_time]);
			}
			//重整角色分组
			tree_change_info_receive(info);
		}
	}
}

//====四叉树合并信息接收====//
void Character_Manager::tree_change_info_receive(merge_feedback& info)
{
	//新角色分组存储
	vector<char_group_info> new_group{};
	//二分查找目标
	char_group_info target{};

	for (int regroup_time = 0; regroup_time < info.new_tree_ID.size(); regroup_time++)
	{
		//创建新角色分组
		new_group.push_back({});
		//初始化四叉树编号
		new_group.back().direct_tree_ID = info.new_tree_ID[regroup_time];

		//每组对应 4 个旧四叉树编号
		int begin = regroup_time * 4;
		for (int old_index = begin;
			old_index < begin + 4 && old_index < static_cast<int>(info.old_tree_ID.size());
			old_index++)
		{
			//临时构造用以二分查找
			target.reset(info.old_tree_ID[old_index]);
			int index = binary_search(Char_store, target.direct_tree_ID,
				std::greater{}, &char_group_info::direct_tree_ID);

			//若返回索引有效则接入新角色分组
			if (index != -1)
			{
				//将原角色分组内容添加进新角色分组
				new_group.back().group.insert(new_group.back().group.end(),
					Char_store[index].group.begin(), Char_store[index].group.end());
				//删除原角色分组
				Char_store.erase(Char_store.begin() + index);
			}
		}
	}

	//将合并结果追加到 Char_store
	Char_store.insert(Char_store.end(), new_group.begin(), new_group.end());
	//维持降序，保证二分查找前提
	std::ranges::sort(Char_store, std::greater{}, &char_group_info::direct_tree_ID);
}

//====角色数量信息问询====//
void Character_Manager::is_character_many(int& num)
{
	for (int group_index = 0; group_index < Char_store.size(); group_index++)
		num += static_cast<int>(Char_store[group_index].group.size());
}

//====角色信息发送====//
const vector<char_group_info>& Character_Manager::char_transmit(void)
{
	return Char_store;
}

//====事件中心注册====//
void Character_Manager::event_center_sign(Event_Center* ob)
{
	event_center = ob;
}

//====四叉树管理器注册====//
void Character_Manager::sign_qurdtree_manager(Tree_Manager* tool)
{
	seek_tool = tool;
}

}