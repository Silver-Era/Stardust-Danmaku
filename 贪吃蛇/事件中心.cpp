#include "事件中心.h"
#include "通用算法.h"

/*
事件中心实现

事件位段划分见 设置系统.h Set_Inc_Table
事件类型语义：
  Eat / Death                           —— 进食 / 死亡
  Nearby_Food_Simple  / _Detailed       —— 附近食物（简单档 / 精确档）
  Nearby_Corpse_Simple/ _Detailed       —— 附近尸体（简单档 / 精确档）
  Nearby_Other_Simple / _Detailed       —— 附近其他实体（简单档 / 精确档）
*/

//使用事件中心类
using Gluttonous_Snake::Event_Center;
//使用资源类
using Gluttonous_Snake::Source;
//使用四叉树管理器
using Gluttonous_Snake::Tree_Manager;
//使用四叉树句柄
using Gluttonous_Snake::tree_manager_handle;
//使用角色信息单元
using Gluttonous_Snake::char_info;
//使用角色分组信息
using Gluttonous_Snake::char_group_info;
//使用事件结构体
using Gluttonous_Snake::incident;

//使用坐标类型别名
using Gluttonous_Snake::coord_int;
using Gluttonous_Snake::coord_range;

//使用资源分发模式
using Gluttonous_Snake::incident_mode;
//使用角色感知档位
using Gluttonous_Snake::char_update_mode;

//使用通用常量表
using Gluttonous_Snake::Set_Gen;
//使用资源编码常量表
using Gluttonous_Snake::Set_Soc;
//使用事件常量表
using Gluttonous_Snake::Set_Inc;
//使用角色常量表
using Gluttonous_Snake::Set_Chr;

//====构造函数====//
Event_Center::Event_Center()
{
	//单区块查询句柄延后至首次查询时分配
}

//====析构函数====//
Event_Center::~Event_Center()
{
	//释放成员持有的查询句柄
	delete handle;
	handle = nullptr;
}

//====获取数据查询工具====//
void Event_Center::get_seek_tool(Tree_Manager* tool)
{
	seek_tool = tool;
}

//====范围归属判断====//
bool Event_Center::is_pos_in_this_range(const coord_int& coord, const coord_range& range)
{
	//坐标同时落在四边界之间即归属成立
	if (coord.X <= range.right && coord.X >= range.left &&
		coord.Y <= range.up && coord.Y >= range.down)
		return true;
	return false;
}

//====事件方向设置====//
void Event_Center::incident_direct_set(const coord_int& coord_central, const coord_int& coord_other,
	const vector<float>& view_split_line, int& incident_direct)
{
	//纵轴坐标差值存储
	int dy = coord_other.Y - coord_central.Y;
	//方向判定直线斜率存储
	float slope = 0.0f;

	//若两坐标横轴一致则方向判定直线垂直于横轴，启用特殊判定
	if (coord_other.X == coord_central.X)
	{
		//客体在主体正上方
		if (coord_other.Y > coord_central.Y)
			incident_direct = Set_Inc.Dir_N;
		//客体在主体正下方
		else if (coord_other.Y < coord_central.Y)
			incident_direct = Set_Inc.Dir_S;
		//两坐标完全重合时保持传入方向不变
		return;
	}
	//反之计算方向判定直线斜率
	slope = (float)(coord_other.Y - coord_central.Y) / (float)(coord_other.X - coord_central.X);

	//若方向判定直线斜率为正
	if (slope > 0)
	{
		//斜率不小于 tan 67.5°：方向归属南北
		if (slope >= Set_Inc.Line_Nouth_Right_South_Left)
		{
			if (dy > 0)
				incident_direct = Set_Inc.Dir_N;
			else
				incident_direct = Set_Inc.Dir_S;
		}
		//斜率不小于 tan 22.5°：方向归属东北 / 西南
		else if (slope >= Set_Inc.Line_East_Up_West_Down)
		{
			if (dy > 0)
				incident_direct = Set_Inc.Dir_NE;
			else
				incident_direct = Set_Inc.Dir_SW;
		}
		//斜率小于 tan 22.5°：方向归属东西
		else
		{
			if (coord_other.X > coord_central.X)
				incident_direct = Set_Inc.Dir_E;
			else
				incident_direct = Set_Inc.Dir_W;
		}
	}
	//若方向判定直线斜率等于零
	else if (slope == 0.0f)
	{
		//客体在主体正右方
		if (coord_other.X > coord_central.X)
			incident_direct = Set_Inc.Dir_E;
		//客体在主体正左方
		else if (coord_other.X < coord_central.X)
			incident_direct = Set_Inc.Dir_W;
		return;
	}
	//若方向判定直线斜率为负
	else
	{
		//斜率不大于 tan(-67.5°)：方向归属南北
		if (slope <= Set_Inc.Line_North_Left_South_Right)
		{
			if (dy > 0)
				incident_direct = Set_Inc.Dir_N;
			else
				incident_direct = Set_Inc.Dir_S;
		}
		//斜率不大于 tan(-22.5°)：方向归属西北 / 东南
		else if (slope <= Set_Inc.Line_East_Down_West_Up)
		{
			if (dy > 0)
				incident_direct = Set_Inc.Dir_NW;
			else
				incident_direct = Set_Inc.Dir_SE;
		}
		//斜率大于 tan(-22.5°)：方向归属东西
		else
		{
			if (coord_other.X > coord_central.X)
				incident_direct = Set_Inc.Dir_E;
			else
				incident_direct = Set_Inc.Dir_W;
		}
	}
}

//====碰撞事件生成====//
void Event_Center::crash_incident_gen(vector<vector<incident>>& incident_crash,
	const vector<char_group_info>& group)
{
	//事件生成主体蛇身坐标存储
	vector<coord_int> subject_coord{};
	//事件生成客体蛇身坐标存储
	vector<coord_int> object_coord{};
	//初步筛选结果存储
	vector<char_info> first_screen_store{};
	//事件设置索引（跨分组连续编号，与 incident_crash 下标一致）
	int set_index = 0;

	//外层分组循环
	for (int group_index = 0; group_index < group.size(); group_index++)
	{
		//简化表示路径
		auto& now_group = group[group_index].group;

		//内层角色循环
		for (int now_char = 0; now_char < now_group.size(); now_char++, set_index++)
		{
			//简化表示路径
			auto& now_snake = now_group[now_char].entity;

			//若当前实体未给予事件生成许可则直接略过
			if (now_snake->is_incient_need() == false)
				continue;

			//获取当前事件生成主体蛇头坐标
			subject_coord.clear();
			subject_coord.push_back({});
			now_snake->coord_transmit_head(subject_coord.back());

			//清空遗留的粗筛结果
			first_screen_store.clear();

			//在同一分组内进行初步碰撞粗筛
			//粗筛判据：主体蛇头与客体蛇头的直线距离大于客体蛇身节数时必然不可能碰撞
			for (int screen_char = 0; screen_char < now_group.size(); screen_char++)
			{
				//略过主体自检
				if (screen_char == now_char)
					continue;

				//获取当前事件生成客体全部蛇身坐标
				object_coord.clear();
				now_group[screen_char].entity->coord_transmit_all(object_coord);

				//横轴间距
				int dx = abs(subject_coord.front().X - object_coord.front().X);
				//纵轴间距
				int dy = abs(subject_coord.front().Y - object_coord.front().Y);
				//蛇头间距
				double head_distance = sqrt((double)dx * dx + (double)dy * dy);

				//若满足粗筛条件则加入初步筛选结果
				if (head_distance <= (double)object_coord.size())
					first_screen_store.push_back(now_group[screen_char]);
			}

			//若粗筛结果为空则无需精筛
			if (first_screen_store.empty() == true)
				continue;

			//获取主体完整蛇身坐标
			subject_coord.clear();
			now_snake->coord_transmit_all(subject_coord);

			//生成碰撞事件
			for (int gen_time = 0; gen_time < first_screen_store.size(); gen_time++)
			{
				//获取待比较实体的全部蛇身坐标
				object_coord.clear();
				first_screen_store[gen_time].entity->coord_transmit_all(object_coord);

				//碰撞命中标志
				bool is_crash_found = false;

				//进行精确坐标检测
				for (int compare_time = 0; compare_time < object_coord.size(); compare_time++)
				{
					//若主体蛇头坐标与客体任何一节蛇身坐标重合则触发死亡事件
					if (subject_coord.front().X == object_coord[compare_time].X &&
						subject_coord.front().Y == object_coord[compare_time].Y)
					{
						is_crash_found = true;
						break;
					}
				}

				//未命中则进行下一客体比较
				if (is_crash_found == false)
					continue;

				//构造新事件
				incident_crash[set_index].push_back({});
				//设置死亡事件类型
				bit_set(incident_crash[set_index].back().main,
					Set_Inc.type_begin, Set_Inc.type_end, Set_Inc.Death);

				//计算主体蛇身外包范围
				coord_range subject_range{};
				subject_range.left = subject_coord.front().X;
				subject_range.right = subject_coord.front().X;
				subject_range.down = subject_coord.front().Y;
				subject_range.up = subject_coord.front().Y;
				for (int calcu_time = 0; calcu_time < subject_coord.size(); calcu_time++)
				{
					//简化表示路径
					auto& coord = subject_coord[calcu_time];
					//扩展左边界
					if (subject_range.left > coord.X)
						subject_range.left = coord.X;
					//扩展右边界
					if (subject_range.right < coord.X)
						subject_range.right = coord.X;
					//扩展下边界
					if (subject_range.down > coord.Y)
						subject_range.down = coord.Y;
					//扩展上边界
					if (subject_range.up < coord.Y)
						subject_range.up = coord.Y;
				}

				//接收相关区块句柄
				vector<tree_manager_handle<Source>> handle_group{};
				//查询主体蛇身范围内的区块
				seek_tool->block_info_seek(handle_group, subject_range);
				//通知相关区块按主体蛇身坐标生成尸体
				for (int notice_time = 0; notice_time < handle_group.size(); notice_time++)
					Source::gen_corpse_block(handle_group[notice_time].ptr_data, subject_coord);
			}
		}
	}
}

//====进食事件生成====//
void Event_Center::feed_incident_gen(vector<vector<incident>>& incident_value,
	const vector<char_group_info>& group)
{
	//当前事件生成主体蛇头坐标存储
	coord_int now_snake_coord{};
	//事件设置索引（跨分组连续编号，与 incident_value 下标一致）
	int set_index = 0;

	//外层分组循环
	for (int group_index = 0; group_index < group.size(); group_index++)
	{
		//简化表示路径
		auto& now_group = group[group_index].group;

		//内层角色循环
		for (int now_char = 0; now_char < now_group.size(); now_char++, set_index++)
		{
			//简化表示路径
			auto& now_snake = now_group[now_char].entity;

			//若当前实体未给予事件生成许可则直接略过
			if (now_snake->is_incient_need() == false)
				continue;

			//获取当前事件生成主体蛇头坐标
			now_snake->coord_transmit_head(now_snake_coord);
			//查询主体蛇头所在区块
			seek_tool->block_info_seek(handle, now_snake_coord);
			//若查询失败则略过
			if (handle == nullptr || handle->ptr_data == nullptr)
				continue;

			//检测是否进食
			if (Source::is_eat_food(handle->ptr_data, now_snake_coord) == true)
			{
				//构造新事件
				incident_value[set_index].push_back({});
				//设置进食事件类型
				bit_set(incident_value[set_index].back().main,
					Set_Inc.type_begin, Set_Inc.type_end, Set_Inc.Eat);
			}
		}
	}
}

//====食物/尸体分布事件生成====//
void Event_Center::food_corpse_distr_incident_gen(const vector<coord_int>& now_block_food_corpse_coord,
	const coord_int& head, const incident_mode& mode, const vector<float>& view_split_line,
	const coord_range& alert_sense_range, const coord_range& exact_sense_range,
	vector<incident>& incident_value)
{
	//当前食物/尸体所处方向
	int food_corpse_direct = Set_Gen.None_Use_Index;
	//详细食物/尸体事件索引
	int detail_index = -1;

	//遍历本区块内全部食物/尸体坐标
	for (int set_time = 0; set_time < now_block_food_corpse_coord.size(); set_time++)
	{
		//简化表示路径
		auto& coord = now_block_food_corpse_coord[set_time];
		//本次距离档位写入的目标事件索引
		int set_target_index = -1;

		//若食物/尸体位于精确感知范围内则归入详细事件
		if (is_pos_in_this_range(coord, exact_sense_range) == true)
		{
			//若详细事件尚未建立则先行建立
			if (detail_index == -1)
			{
				//构造新事件
				incident_value.push_back({});
				//按资源类型设置详细事件类型
				if (mode == incident_mode::FOOD)
					bit_set(incident_value.back().main,
						Set_Inc.type_begin, Set_Inc.type_end, Set_Inc.Nearby_Food_Detailed);
				else
					bit_set(incident_value.back().main,
						Set_Inc.type_begin, Set_Inc.type_end, Set_Inc.Nearby_Corpse_Detailed);
				//记录详细事件索引，便于后续追加坐标
				detail_index = static_cast<int>(incident_value.size()) - 1;
			}
			//将精确坐标追加进详细事件负载
			incident_value[detail_index].auxi.push_back(coord);
			//详细事件无需距离档位
			continue;
		}

		//位于精确感知范围外：先求该食物/尸体相对主体的方向
		incident_direct_set(head, coord, view_split_line, food_corpse_direct);

		//若生成食物事件
		if (mode == incident_mode::FOOD)
		{
			//简单食物事件：每个食物单独成事件
			incident_value.push_back({});
			bit_set(incident_value.back().main,
				Set_Inc.type_begin, Set_Inc.type_end, Set_Inc.Nearby_Food_Simple);
			//设置事件方向
			bit_set(incident_value.back().main,
				Set_Inc.dire_begin, Set_Inc.dire_end, food_corpse_direct);
			set_target_index = static_cast<int>(incident_value.size()) - 1;
		}
		//若生成尸体事件
		else
		{
			//目的：防止尸体事件过多引发价值度极度膨胀，同方向尸体合并计数
			//尸体同方向事件出现标志
			bool is_corpse_direct_appear = false;

			//在既有简单尸体事件中查找同方向者
			for (int exam_time = 0; exam_time < incident_value.size(); exam_time++)
			{
				//仅比较简单尸体事件
				if (bit_calcu(incident_value[exam_time].main,
					Set_Inc.type_begin, Set_Inc.type_end) != Set_Inc.Nearby_Corpse_Simple)
					continue;
				//若方向一致则并入该事件
				if (bit_calcu(incident_value[exam_time].main,
					Set_Inc.dire_begin, Set_Inc.dire_end) == food_corpse_direct)
				{
					//取出既有尸体计数并累加
					int corpse_num = bit_calcu(incident_value[exam_time].main,
						Set_Inc.corpse_stlen_begin, Set_Inc.corpse_stlen_end);
					bit_set(incident_value[exam_time].main,
						Set_Inc.corpse_stlen_begin, Set_Inc.corpse_stlen_end, corpse_num + 1);
					is_corpse_direct_appear = true;
					set_target_index = exam_time;
					break;
				}
			}

			//若无同方向事件则新建
			if (is_corpse_direct_appear == false)
			{
				//设置简单尸体出现事件
				incident_value.push_back({});
				bit_set(incident_value.back().main,
					Set_Inc.type_begin, Set_Inc.type_end, Set_Inc.Nearby_Corpse_Simple);
				//设置事件方向
				bit_set(incident_value.back().main,
					Set_Inc.dire_begin, Set_Inc.dire_end, food_corpse_direct);
				//设置尸体个数为 1
				bit_set(incident_value.back().main,
					Set_Inc.corpse_stlen_begin, Set_Inc.corpse_stlen_end, 1);
				set_target_index = static_cast<int>(incident_value.size()) - 1;
			}
		}

		//设置事件距离档位
		//说明：合并事件取"最近"档位，避免远处同类事件把近处档位拉低
		if (set_target_index >= 0)
		{
			//本次感知档位
			int now_mode = (is_pos_in_this_range(coord, alert_sense_range) == true)
				? static_cast<int>(char_update_mode::ALERT)
				: static_cast<int>(char_update_mode::COARSE);
			//事件既有感知档位
			int old_mode = bit_calcu(incident_value[set_target_index].main,
				Set_Inc.distence_begin, Set_Inc.distence_end);
			//仅在新档位更近时写入
			if (now_mode > old_mode)
				bit_set(incident_value[set_target_index].main,
					Set_Inc.distence_begin, Set_Inc.distence_end, now_mode);
		}
	}
}

//====进食及食物/尸体分布事件生成总函数====//
void Event_Center::feed_food_corpse_incident_gen(vector<vector<incident>>& incident_value,
	const vector<char_group_info>& group)
{
	//检测是否进食
	feed_incident_gen(incident_value, group);

	//当前事件生成主体蛇头坐标存储
	coord_int now_snake_coord{};
	//当前事件生成主体速度存储
	int now_snake_speed = 0;
	//当前事件生成主体视口分割线存储
	vector<float> view_split_line{};
	//当前事件生成主体粗略感知范围存储
	coord_range coarse_sense_range{};
	//当前事件生成主体警戒感知范围存储
	coord_range alert_sense_range{};
	//当前事件生成主体精确感知范围存储
	coord_range exact_sense_range{};

	//当前事件生成主体附近食物坐标存储
	vector<coord_int> now_block_food_coord{};
	//当前事件生成主体附近尸体坐标存储
	vector<coord_int> now_block_corpse_coord{};
	//单区块食物/尸体坐标临时存储
	vector<coord_int> temp_food_corpse_coord{};
	//范围查询句柄存储
	vector<tree_manager_handle<Source>> handle_range{};

	//事件设置索引（跨分组连续编号，与 incident_value 下标一致）
	int set_index = 0;

	//外层分组循环
	for (int group_index = 0; group_index < group.size(); group_index++)
	{
		//简化表示路径
		auto& now_group = group[group_index].group;

		//内层角色循环
		for (int now_char = 0; now_char < now_group.size(); now_char++, set_index++)
		{
			//简化表示路径
			auto& now_snake = now_group[now_char].entity;

			//若当前实体未给予事件生成许可则直接略过
			if (now_snake->is_incient_need() == false)
				continue;

			//获取当前事件生成主体蛇头坐标
			now_snake->coord_transmit_head(now_snake_coord);
			//获取当前事件生成主体速度
			now_snake->speed_transmit(now_snake_speed);
			//获取当前事件生成主体视口分割线
			now_snake->view_split_line_transmit(view_split_line);
			//获取当前事件生成主体粗略感知范围
			now_snake->viewport_transmit_corase(coarse_sense_range);
			//获取当前事件生成主体警戒感知范围
			now_snake->viewport_transmit_alert(alert_sense_range);
			//获取当前事件生成主体精确感知范围
			now_snake->viewport_transmit_exact(exact_sense_range);

			//获取粗略感知范围内的区块信息
			handle_range.clear();
			seek_tool->block_info_seek(handle_range, coarse_sense_range);

			//重置上一轮的食物/尸体坐标
			now_block_food_coord.clear();
			now_block_corpse_coord.clear();

			//汇总范围内所有区块的食物/尸体坐标
			for (int get_time = 0; get_time < handle_range.size(); get_time++)
			{
				//简化表示路径
				auto& now_block = handle_range[get_time].ptr_data;
				//略过空区块
				if (now_block == nullptr)
					continue;

				//获取本区块内食物坐标
				temp_food_corpse_coord.clear();
				Source::coord_transmit_part(Set_Soc.food_type, temp_food_corpse_coord,
					now_block, coarse_sense_range);
				now_block_food_coord.insert(now_block_food_coord.end(),
					temp_food_corpse_coord.begin(), temp_food_corpse_coord.end());

				//获取本区块内尸体坐标
				temp_food_corpse_coord.clear();
				Source::coord_transmit_part(Set_Soc.corpse_type, temp_food_corpse_coord,
					now_block, coarse_sense_range);
				now_block_corpse_coord.insert(now_block_corpse_coord.end(),
					temp_food_corpse_coord.begin(), temp_food_corpse_coord.end());
			}

			//食物分布事件生成
			food_corpse_distr_incident_gen(now_block_food_coord, now_snake_coord,
				incident_mode::FOOD, view_split_line, alert_sense_range, exact_sense_range,
				incident_value[set_index]);
			//尸体分布事件生成
			food_corpse_distr_incident_gen(now_block_corpse_coord, now_snake_coord,
				incident_mode::CORPSE, view_split_line, alert_sense_range, exact_sense_range,
				incident_value[set_index]);
		}
	}
}

//====其余实体分布事件生成子函数====//
void Event_Center::entity_distr_incident_gen_core(vector<incident>& incident_enemy,
	const coord_int& subject_coord, const int& center_char, const char_group_info& group,
	const vector<float>& view_split_line, const coord_range& coarse_sense_range,
	const coord_range& alert_sense_range, const coord_range& exact_sense_range)
{
	//当前事件生成客体全蛇身坐标存储
	vector<coord_int> object_coord_all{};
	//当前事件生成客体视野内蛇身坐标存储
	vector<coord_int> object_coord_part{};
	//当前事件生成客体各节蛇身方向存储
	vector<int> incident_direct{};

	//遍历组内全部角色
	for (int object_char = 0; object_char < group.group.size(); object_char++)
	{
		//略过事件生成主体自检
		if (object_char == center_char)
			continue;

		//简化表示路径
		auto& other_snake = group.group[object_char];

		//获取本轮客体的全蛇身坐标与视野内蛇身坐标
		object_coord_all.clear();
		object_coord_part.clear();
		other_snake.entity->coord_transmit_all(object_coord_all);
		other_snake.entity->coord_transmit_part(coarse_sense_range, object_coord_part);

		//构造新事件
		incident_enemy.push_back({});
		//默认按简单事件设置事件类型
		bit_set(incident_enemy.back().main,
			Set_Inc.type_begin, Set_Inc.type_end, Set_Inc.Nearby_Other_Simple);

		//是否存在精确感知档位坐标
		bool is_any_exact = false;
		//是否存在警戒感知档位坐标
		bool is_any_alert = false;

		//逐节检测客体蛇身所处感知档位
		for (int set_time = 0; set_time < object_coord_part.size(); set_time++)
		{
			//简化表示路径
			auto& coord = object_coord_part[set_time];

			//若位于精确感知范围内
			if (is_pos_in_this_range(coord, exact_sense_range) == true)
			{
				is_any_exact = true;
				//将精确坐标追加进事件负载
				incident_enemy.back().auxi.push_back(coord);
			}
			//若位于警戒感知范围内
			else if (is_pos_in_this_range(coord, alert_sense_range) == true)
				is_any_alert = true;
		}

		//存在精确坐标则升级为详细事件
		if (is_any_exact == true)
			bit_set(incident_enemy.back().main,
				Set_Inc.type_begin, Set_Inc.type_end, Set_Inc.Nearby_Other_Detailed);

		//设置感知距离档位
		if (is_any_alert == true)
			bit_set(incident_enemy.back().main,
				Set_Inc.distence_begin, Set_Inc.distence_end,
				static_cast<int>(char_update_mode::ALERT));
		else
			bit_set(incident_enemy.back().main,
				Set_Inc.distence_begin, Set_Inc.distence_end,
				static_cast<int>(char_update_mode::COARSE));

		//设置视野内蛇身节数
		bit_set(incident_enemy.back().main,
			Set_Inc.others_stlen_begin, Set_Inc.others_stlen_end,
			static_cast<int>(object_coord_part.size()));

		//设置蛇身完整性：视野内节数少于全蛇身节数则视为不完整
		if (object_coord_all.size() > object_coord_part.size())
			bit_set(incident_enemy.back().main,
				Set_Inc.others_body_integra, Set_Inc.others_body_integra,
				Set_Inc.unvisible_integra);
		else
			bit_set(incident_enemy.back().main,
				Set_Inc.others_body_integra, Set_Inc.others_body_integra,
				Set_Inc.visible_integra);

		//若视野内无客体蛇身则跳过方向设置
		if (object_coord_part.empty() == true)
			continue;

		//坐标发送时蛇头默认首先发送，故比较首元素即可判断蛇头是否可见
		if (object_coord_all.front().X == object_coord_part.front().X &&
			object_coord_all.front().Y == object_coord_part.front().Y)
		{
			//设置蛇头可见
			bit_set(incident_enemy.back().main,
				Set_Inc.others_head_visible, Set_Inc.others_head_visible,
				Set_Inc.visible_integra);

			//以蛇头方向作为事件方向
			int head_direct = Set_Inc.Dir_N;
			incident_direct_set(subject_coord, object_coord_part.front(),
				view_split_line, head_direct);
			bit_set(incident_enemy.back().main,
				Set_Inc.dire_begin, Set_Inc.dire_end, head_direct);
		}
		else
		{
			//设置蛇头不可见
			bit_set(incident_enemy.back().main,
				Set_Inc.others_head_visible, Set_Inc.others_head_visible,
				Set_Inc.unvisible_integra);

			//统计视野内各节蛇身方向
			//说明：方向枚举取值恰为其序号，可直接作为计数下标
			vector<int> body_direct_store(Set_Chr.move_direct_num, 0);
			for (int get_time = 0; get_time < object_coord_part.size(); get_time++)
			{
				int body_direct = Set_Inc.Dir_N;
				incident_direct_set(subject_coord, object_coord_part[get_time],
					view_split_line, body_direct);
				body_direct_store[body_direct]++;
			}

			//取占有蛇身节数最多的方向作为事件方向
			int most_direct = Set_Inc.Dir_N;
			int most_count = -1;
			for (int find_time = 0; find_time < body_direct_store.size(); find_time++)
			{
				if (body_direct_store[find_time] > most_count)
				{
					most_count = body_direct_store[find_time];
					most_direct = find_time;
				}
			}
			bit_set(incident_enemy.back().main,
				Set_Inc.dire_begin, Set_Inc.dire_end, most_direct);
		}
	}
}

//====其余实体分布事件生成总函数====//
void Event_Center::entity_distr_incident_gen(vector<vector<incident>>& incident_enemy,
	const vector<char_group_info>& group)
{
	//当前事件生成主体坐标存储
	coord_int subject_coord{};
	//当前事件生成主体速度存储
	int subject_speed = 0;
	//当前事件生成主体视口分割线存储
	vector<float> view_split_line{};
	//当前事件生成主体粗略感知范围存储
	coord_range coarse_sense_range{};
	//当前事件生成主体警戒感知范围存储
	coord_range alert_sense_range{};
	//当前事件生成主体精确感知范围存储
	coord_range exact_sense_range{};

	//事件设置索引（跨分组连续编号，与 incident_enemy 下标一致）
	int set_index = 0;

	//外层分组循环
	for (int group_index = 0; group_index < group.size(); group_index++)
	{
		//内层角色循环
		for (int center_char = 0; center_char < group[group_index].group.size(); center_char++, set_index++)
		{
			//简化表示路径
			auto& now_snake = group[group_index].group[center_char].entity;

			//若当前实体未给予事件生成许可则直接略过
			if (now_snake->is_incient_need() == false)
				continue;

			//获取当前事件生成主体坐标
			now_snake->coord_transmit_head(subject_coord);
			//获取当前事件生成主体速度
			now_snake->speed_transmit(subject_speed);
			//获取当前事件生成主体视口分割线
			now_snake->view_split_line_transmit(view_split_line);
			//获取当前事件生成主体的三档感知范围
			now_snake->viewport_transmit_corase(coarse_sense_range);
			now_snake->viewport_transmit_alert(alert_sense_range);
			now_snake->viewport_transmit_exact(exact_sense_range);

			//查询主体粗略感知范围相对其直属四叉树的归属状况
			int sign = seek_tool->range_belong_get(coarse_sense_range,
				group[group_index].direct_tree_ID);

			//若主体视口范围完全落在直属四叉树内
			if (sign == 1)
			{
				entity_distr_incident_gen_core(incident_enemy[set_index], subject_coord,
					center_char, group[group_index], view_split_line,
					coarse_sense_range, alert_sense_range, exact_sense_range);
				continue;
			}

			//若主体视口范围跨越四叉树
			if (sign == 2)
			{
				//相邻四叉树编号存储
				vector<uint16_t> tree_ID{};
				//获取相邻四叉树编号
				seek_tool->next_tree_get(group[group_index].direct_tree_ID, tree_ID);

				//若无相邻四叉树则退化为仅比较直属分组
				if (tree_ID.empty() == true)
				{
					entity_distr_incident_gen_core(incident_enemy[set_index], subject_coord,
						center_char, group[group_index], view_split_line,
						coarse_sense_range, alert_sense_range, exact_sense_range);
					continue;
				}

				//待检测实体集合
				char_group_info entity_in_many_tree{};

				//按编号表收集相邻四叉树下辖实体
				for (int screen_time = 0, ID_index = 0;
					screen_time < group.size() && ID_index < tree_ID.size(); screen_time++)
				{
					//若当前分组的编号与待收集编号一致
					if (group[screen_time].direct_tree_ID == tree_ID[ID_index])
					{
						entity_in_many_tree.group.insert(entity_in_many_tree.group.end(),
							group[screen_time].group.begin(), group[screen_time].group.end());
						//推进待收集编号
						ID_index++;
					}
				}

				//补入直属四叉树下辖实体
				entity_in_many_tree.group.insert(entity_in_many_tree.group.end(),
					group[group_index].group.begin(), group[group_index].group.end());

				//在新集合中重新定位事件生成主体索引
				int center_char_temp = 0;
				for (int locate_time = 0; locate_time < entity_in_many_tree.group.size(); locate_time++)
				{
					if (entity_in_many_tree.group[locate_time].entity == now_snake)
					{
						center_char_temp = locate_time;
						break;
					}
				}

				//生成事件
				entity_distr_incident_gen_core(incident_enemy[set_index], subject_coord,
					center_char_temp, entity_in_many_tree, view_split_line,
					coarse_sense_range, alert_sense_range, exact_sense_range);
			}
		}
	}
}

//====事件生成总函数====//
void Event_Center::incident_gen(vector<char_group_info>& group)
{
	//注意：生成事件时不考虑清空已发送坐标分组，发放事件时再行考虑

	//总事件存储
	vector<vector<incident>> incident_all{};
	//碰撞事件存储
	vector<vector<incident>> incident_crash{};
	//进食及食物/尸体分布事件存储
	vector<vector<incident>> incident_value{};
	//其余实体分布事件存储
	vector<vector<incident>> incident_enemy{};

	//统计角色总数以预留空间
	int resize_size = 0;
	for (int calcu_time = 0; calcu_time < group.size(); calcu_time++)
		resize_size += static_cast<int>(group[calcu_time].group.size());

	//预留空间：各类事件下标与角色在 Char_store 中的连续编号一致
	incident_all.assign(resize_size, {});
	incident_crash.assign(resize_size, {});
	incident_value.assign(resize_size, {});
	incident_enemy.assign(resize_size, {});

	//碰撞事件生成
	crash_incident_gen(incident_crash, group);

	//进食及食物/尸体分布事件生成
	feed_food_corpse_incident_gen(incident_value, group);

	//其余实体分布事件生成
	entity_distr_incident_gen(incident_enemy, group);

	//汇总所有已生成事件
	for (int merge_time = 0; merge_time < resize_size; merge_time++)
	{
		//依次插入三类事件
		incident_all[merge_time].insert(incident_all[merge_time].end(),
			incident_crash[merge_time].begin(), incident_crash[merge_time].end());
		incident_all[merge_time].insert(incident_all[merge_time].end(),
			incident_enemy[merge_time].begin(), incident_enemy[merge_time].end());
		incident_all[merge_time].insert(incident_all[merge_time].end(),
			incident_value[merge_time].begin(), incident_value[merge_time].end());
	}

	//事件发放
	int transmit_time = 0;
	for (int group_time = 0; group_time < group.size(); group_time++)
	{
		for (int index = 0; index < group[group_time].group.size(); index++, transmit_time++)
			group[group_time].group[index].entity->incident_receive(incident_all[transmit_time]);
	}
}