#include"角色.h"

//使用AI类型
using Gluttonous_Snake::AI;
//使用环坐标类型枚举
using enum Gluttonous_Snake::ring_obj;

namespace Gluttonous_Snake
{

//====环坐标填充====//
void AI::ring_coord_set(const int& ring_index, const int& direct, const int& set_index)
{
	/*
	设计逻辑：
	             同心环采用方向索引，依次设计有对应数值
	             共有东西南北及东南，东北，西南，西北八个方向
	             为简化环坐标分配，只有与环心正交的坐标
	             被分配到东南西北方向上
	             故每一层环东南西北方向坐标数量固定
	             而东南，东北，西南，西北坐标数量递增
	计算逻辑：
	             分支判断原理：复合方向（如NW）在切比雪夫环上的格子呈L形
	                          前半段（set_index ≤ ring_index）：水平段，X固定为±d，Y从1递增到d
	                          后半段（set_index > ring_index）：垂直段，Y固定为±d，X从±(d-1)递减到±1
	*/
	//环坐标存储
	coord_int ring_coord = to_int(body.front());

	//若为复合方向
	//则其根据环数可包含多个坐标
	//说明：复合方向在枚举中连续位于低位 [Dir_NW, Dir_SE]，故范围判断成立
	if (direct >= Set_Inc.Dir_NW && direct <= Set_Inc.Dir_SE)
	{
		//计算设置索引中间值
		int set_index_middle = (ring_index * 2 + 1) / 2;

		//西北
		if (direct == Set_Inc.Dir_NW)
		{
			//若设置索引未过半
			if (set_index <= set_index_middle)
			{
				ring_coord.X -= (ring_index + 1);
				ring_coord.Y += (set_index + 1);
			}
			//若设置索引已经过半
			else
			{
				ring_coord.Y += (ring_index + 1);
				ring_coord.X -= (set_index - set_index_middle);
			}
		}
		//东北
		else if (direct == Set_Inc.Dir_NE)
		{
			//若设置索引未过半
			if (set_index <= set_index_middle)
			{
				ring_coord.X += (ring_index + 1);
				ring_coord.Y += (set_index + 1);
			}
			//若设置索引已经过半
			else
			{
				ring_coord.Y += (ring_index + 1);
				ring_coord.X += (set_index - set_index_middle);
			}
		}
		//西南
		else if (direct == Set_Inc.Dir_SW)
		{
			//若设置索引未过半
			if (set_index <= set_index_middle)
			{
				ring_coord.X -= (ring_index + 1);
				ring_coord.Y -= (set_index + 1);
			}
			//若设置索引已经过半
			else
			{
				ring_coord.Y -= (ring_index + 1);
				ring_coord.X -= (set_index - set_index_middle);
			}
		}
		//东南
		else if (direct == Set_Inc.Dir_SE)
		{
			//若设置索引未过半
			if (set_index <= set_index_middle)
			{
				ring_coord.X += (ring_index + 1);
				ring_coord.Y -= (set_index + 1);
			}
			//若设置索引已经过半
			else
			{
				ring_coord.Y -= (ring_index + 1);
				ring_coord.X += (set_index - set_index_middle);
			}
		}

		//设置坐标数值
		concentric_ring[ring_index][direct].coord.push_back(ring_coord);
		//设置坐标类型
		concentric_ring[ring_index][direct].type.push_back(ring_obj::NONE);
	}
	//若为单一方向
	else
	{
		//正西
		if (direct == Set_Inc.Dir_W)
			ring_coord.X -= (ring_index + 1);
		//正东
		else if (direct == Set_Inc.Dir_E)
			ring_coord.X += (ring_index + 1);
		//正北
		else if (direct == Set_Inc.Dir_N)
			ring_coord.Y += (ring_index + 1);
		//正南
		else if (direct == Set_Inc.Dir_S)
			ring_coord.Y -= (ring_index + 1);

		//设置坐标数值
		concentric_ring[ring_index][direct].coord.push_back(ring_coord);
		//设置坐标类型
		concentric_ring[ring_index][direct].type.push_back(ring_obj::NONE);
	}
}

//====环坐标匹配====//
void AI::ring_coord_match(const coord_int& subject, const coord_int& object, const int& ring_index,
	int& matched_direct, int& matched_index)
{
	//X轴坐标距离存储
	int dx = object.X - subject.X;
	//Y轴坐标距离存储
	int dy = object.Y - subject.Y;

	//若待匹配坐标位于当前环上
	if (max(abs(dx), abs(dy)) == ring_index + 1)
	{
		//正北
		if (dx == 0 && dy > 0)
		{
			//因只分配一个坐标给东南西北方向，故匹配索引固定
			matched_index = 0;
			//记录匹配成功方向
			matched_direct = Set_Inc.Dir_N;
		}
		//正南
		else if (dx == 0 && dy < 0)
		{
			matched_index = 0;
			matched_direct = Set_Inc.Dir_S;
		}
		//正东
		else if (dx > 0 && dy == 0)
		{
			matched_index = 0;
			matched_direct = Set_Inc.Dir_E;
		}
		//正西
		else if (dx < 0 && dy == 0)
		{
			matched_index = 0;
			matched_direct = Set_Inc.Dir_W;
		}

		//若方向匹配已成功则直接返回
		if (matched_index == 0)
			return;

		//反之继续复合方向匹配
		//计算设置索引最大值
		int set_index_most = 1 + ring_index * 2;
		//计算设置索引中间值
		int set_index_middle = set_index_most / 2;
		//角点坐标存储
		coord_int corner_coord = subject;

		//西北
		if (dx < 0 && dy > 0)
		{
			//计算当前角坐标
			corner_coord.X -= ring_index + 1;
			corner_coord.Y += ring_index + 1;

			//若待匹配坐标位于角点右方
			if (object.X > corner_coord.X && object.Y == corner_coord.Y)
			{
				matched_direct = Set_Inc.Dir_NW;
				matched_index = set_index_most - abs(object.X - corner_coord.X);
			}
			//若待匹配坐标位于角点下方
			else if (object.Y < corner_coord.Y && object.X == corner_coord.X)
			{
				matched_direct = Set_Inc.Dir_NW;
				matched_index = set_index_middle - abs(object.Y - corner_coord.Y);
			}
			//若待匹配坐标匹配角点坐标
			else if (object.X == corner_coord.X && object.Y == corner_coord.Y)
			{
				matched_direct = Set_Inc.Dir_NW;
				matched_index = set_index_middle;
			}
			return;
		}
		//东北
		else if (dx > 0 && dy > 0)
		{
			//计算当前角坐标
			corner_coord.X += ring_index + 1;
			corner_coord.Y += ring_index + 1;

			//若待匹配坐标位于角点左方
			if (object.X < corner_coord.X && object.Y == corner_coord.Y)
			{
				matched_direct = Set_Inc.Dir_NE;
				matched_index = set_index_most - abs(object.X - corner_coord.X);
			}
			//若待匹配坐标位于角点下方
			else if (object.Y < corner_coord.Y && object.X == corner_coord.X)
			{
				matched_direct = Set_Inc.Dir_NE;
				matched_index = set_index_middle - abs(object.Y - corner_coord.Y);
			}
			//若待匹配坐标匹配角点坐标
			else if (object.X == corner_coord.X && object.Y == corner_coord.Y)
			{
				matched_direct = Set_Inc.Dir_NE;
				matched_index = set_index_middle;
			}
			return;
		}
		//西南
		else if (dx < 0 && dy < 0)
		{
			//计算当前角坐标
			corner_coord.X -= ring_index + 1;
			corner_coord.Y -= ring_index + 1;

			//若待匹配坐标位于角点右方
			if (object.X > corner_coord.X && object.Y == corner_coord.Y)
			{
				matched_direct = Set_Inc.Dir_SW;
				matched_index = set_index_most - abs(object.X - corner_coord.X);
			}
			//若待匹配坐标位于角点上方
			else if (object.Y > corner_coord.Y && object.X == corner_coord.X)
			{
				matched_direct = Set_Inc.Dir_SW;
				matched_index = set_index_middle - abs(object.Y - corner_coord.Y);
			}
			//若待匹配坐标匹配角点坐标
			else if (object.X == corner_coord.X && object.Y == corner_coord.Y)
			{
				matched_direct = Set_Inc.Dir_SW;
				matched_index = set_index_middle;
			}
			return;
		}
		//东南
		else if (dx > 0 && dy < 0)
		{
			//计算当前角坐标
			corner_coord.X += ring_index + 1;
			corner_coord.Y -= ring_index + 1;

			//若待匹配坐标位于角点左方
			if (object.X < corner_coord.X && object.Y == corner_coord.Y)
			{
				matched_direct = Set_Inc.Dir_SE;
				matched_index = set_index_most - abs(object.X - corner_coord.X);
			}
			//若待匹配坐标位于角点上方
			else if (object.Y > corner_coord.Y && object.X == corner_coord.X)
			{
				matched_direct = Set_Inc.Dir_SE;
				matched_index = set_index_middle - abs(object.Y - corner_coord.Y);
			}
			//若待匹配坐标匹配角点坐标
			else if (object.X == corner_coord.X && object.Y == corner_coord.Y)
			{
				matched_direct = Set_Inc.Dir_SE;
				matched_index = set_index_middle;
			}
			return;
		}
	}

	//处理匹配失败
	matched_direct = Set_Gen.None_Use_Index;
	matched_index = Set_Gen.None_Use_Index;
}

//====同心环建立====//
void AI::concentric_ring_build(void)
{
	//建立同心环
	for (int ring_index = 0; ring_index < concentric_ring.size(); ring_index++)
	{
		//简化表示路径
		auto& now_ring = concentric_ring[ring_index];
		//初始化同心环坐标
		now_ring.assign(Set_Chr.move_direct_num, {});
		//根据方向进行坐标填充
		for (int direct = 0; direct < Set_Chr.move_direct_num; direct++)
		{
			//若为复合方向
			//则其根据环数可包含多个坐标
			if (direct >= Set_Inc.Dir_NW && direct <= Set_Inc.Dir_SE)
			{
				for (int set_index = 0; set_index < 2 * ring_index + 1; set_index++)
					ring_coord_set(ring_index, direct, set_index);
			}
			//若为单一方向
			//则固定填充一个坐标
			else
				//第三个参数无实际意义，仅为占位
				ring_coord_set(ring_index, direct, Set_Gen.None_Use_Index);
		}
	}

	//环坐标匹配
	for (int ring_index = 0; ring_index < concentric_ring.size(); ring_index++)
	{
		//简化表示路径
		auto& now_ring = concentric_ring[ring_index];
		coord_int head = to_int(body.front());

		//当前匹配方向存储
		int matched_dir = Set_Gen.None_Use_Index;
		//当前匹配索引存储
		int matched_index = Set_Gen.None_Use_Index;

		//匹配敌对实体坐标
		for (int enemy_index = 0; enemy_index < enemy_group.size(); enemy_index++)
		{
			//简化表示路径
			auto& now_enemy = enemy_group[enemy_index];

			for (int match_time = 0; match_time < now_enemy.size(); match_time++)
			{
				//匹配当前坐标
				ring_coord_match(head, now_enemy[match_time], ring_index,
					matched_dir, matched_index);
				//若匹配成功则进行处理
				if (matched_dir != Set_Gen.None_Use_Index)
					//记录同心环坐标类型
					now_ring[matched_dir].type[matched_index] = ring_obj::ENEMY;
			}
		}
		//匹配食物坐标
		for (int match_time = 0; match_time < food_coord.size(); match_time++)
		{
			//匹配当前坐标
			ring_coord_match(head, food_coord[match_time], ring_index,
				matched_dir, matched_index);
			//若匹配成功则进行处理
			if (matched_dir != Set_Gen.None_Use_Index)
				//记录同心环坐标类型
				now_ring[matched_dir].type[matched_index] = ring_obj::FOOD;
		}
		//匹配尸体坐标
		for (int match_time = 0; match_time < corpse_coord.size(); match_time++)
		{
			//匹配当前坐标
			ring_coord_match(head, corpse_coord[match_time], ring_index,
				matched_dir, matched_index);
			//若匹配成功则进行处理
			if (matched_dir != Set_Gen.None_Use_Index)
				//记录同心环坐标类型
				now_ring[matched_dir].type[matched_index] = ring_obj::CORPSE;
		}
	}
}

//====嵌套环建立====//
void AI::nested_ring_build(vector<coord_ring>& receiver, const coord_int& center)
{
	//简化表示路径
	coord_int head = to_int(body.front());

	//建立嵌套环
	//清空接收容器并调整大小为8个方向
	receiver.clear();
	receiver.assign(Set_Chr.move_direct_num, {});

	/*
	八个方向对应的坐标偏移量（顺序与方向常量一致）
	说明：旧实现偏移表顺序为 W,E,N,S,NW,NE,SW,SE，与本枚举序不符，属缺陷
	      本实现按 Dir_NW,Dir_NE,Dir_SW,Dir_SE,Dir_W,Dir_E,Dir_N,Dir_S 排列
	*/
	const int offset_x[8] = { -1, 1, -1, 1, -1, 1, 0, 0 };
	const int offset_y[8] = { 1, 1, -1, -1, 0, 0, 1, -1 };

	for (int direct = 0; direct < Set_Chr.move_direct_num; direct++)
	{
		//计算邻域坐标
		coord_int neighbor{};
		neighbor.X = center.X + offset_x[direct];
		neighbor.Y = center.Y + offset_y[direct];
		receiver[direct].coord.push_back(neighbor);

		//获取当前坐标所在环数
		int dx = abs(neighbor.X - head.X);
		int dy = abs(neighbor.Y - head.Y);
		int ring_index = ((dx > dy) ? dx : dy) - 1;
		//若当前坐标为蛇头则直接跳过
		if (ring_index < 0)
		{
			receiver[direct].type.push_back(ring_obj::NONE);
			continue;
		}
		//若环数超出上限则直接跳过
		else if (ring_index >= static_cast<int>(concentric_ring.size()))
		{
			receiver[direct].type.push_back(ring_obj::NONE);
			continue;
		}

		//当前坐标所在方向存储
		int now_direct = Set_Gen.None_Use_Index;
		//当前坐标所在索引存储
		int now_index = Set_Gen.None_Use_Index;
		//匹配当前坐标于同心环中位置
		ring_coord_match(head, neighbor, ring_index, now_direct, now_index);
		//匹配失败说明该坐标不在同心环结构内，视为空
		if (now_direct == Set_Gen.None_Use_Index)
		{
			receiver[direct].type.push_back(ring_obj::NONE);
			continue;
		}
		//获取当前坐标类型
		ring_obj now_type = concentric_ring[ring_index][now_direct].type[now_index];
		//记录当前坐标类型
		receiver[direct].type.push_back(now_type);
	}
}

//====嵌套环方向比较====//
bool AI::nested_ring_dire_comp(const int& chosen_direct, const int& chosen_index,
	const int& now_direct, const int& now_index, const int& ring_index)
{
	//简化表示路径
	auto& start_ring = concentric_ring[ring_index];

	//当前方向嵌套环存储
	vector<coord_ring> now_nested_ring{};
	//当前方向嵌套环中心坐标存储
	coord_int now_center = start_ring[now_direct].coord[now_index];
	//原决策方向嵌套环存储
	vector<coord_ring> chosen_nested_ring{};
	//原决策方向嵌套环中心坐标存储
	coord_int chosen_center = start_ring[chosen_direct].coord[chosen_index];

	//其余实体存在性标记
	bool is_emery_in_now_ring = false;
	bool is_emery_in_chosen_ring = false;
	//嵌套环延申可行性标记
	bool is_extend_now_ring = true;
	bool is_extend_chosen_ring = true;

	//构建嵌套环链对当前方向进一步判断
	for (int build_time = ring_index; build_time < static_cast<int>(concentric_ring.size()); build_time++)
	{
		//若嵌套环链可延伸则建立新嵌套环
		if (is_extend_now_ring != false)
			nested_ring_build(now_nested_ring, now_center);

		//重置嵌套环延申可行性标记
		is_extend_now_ring = false;

		//使用新嵌套环进行可行度判断
		for (int direct = 0; direct < Set_Chr.move_direct_num; direct++)
		{
			//若该位置存在其余实体
			if (now_nested_ring[direct].type.front() == ring_obj::ENEMY)
			{
				//记录敌人信息
				//说明：旧实现此处为整数除法 1/(ring_index+1)，结果恒为 0，属缺陷
				level_store[direct].danger += 1.0f / (ring_index + 1);
				//标记当前方向嵌套环存在敌人
				is_emery_in_now_ring = true;
			}
			//若该位置存在食物/尸体
			else if (now_nested_ring[direct].type.front() == ring_obj::FOOD ||
				now_nested_ring[direct].type.front() == ring_obj::CORPSE)
			{
				//记录食物/尸体信息
				level_store[direct].value += 1.0f / (ring_index + 1);
				//标记嵌套环可延伸
				is_extend_now_ring = true;
				//获取新嵌套环中心坐标
				now_center = now_nested_ring[direct].coord.front();
			}
		}

		//若当前嵌套环存在敌人则结束嵌套环延申
		if (is_emery_in_now_ring == true)
			break;
	}

	//构建嵌套环链对原决策方向进一步判断
	for (int build_time = ring_index; build_time < static_cast<int>(concentric_ring.size()); build_time++)
	{
		//若嵌套环链可延伸则建立新嵌套环
		if (is_extend_chosen_ring != false)
			nested_ring_build(chosen_nested_ring, chosen_center);

		//重置嵌套环延申可行性标记
		is_extend_chosen_ring = false;

		//使用新嵌套环进行进一步可行度判断
		for (int direct = 0; direct < Set_Chr.move_direct_num; direct++)
		{
			//若该位置存在其余实体
			if (chosen_nested_ring[direct].type.front() == ring_obj::ENEMY)
			{
				//记录敌人信息
				level_store[chosen_direct].danger += 1.0f / (ring_index + 1);
				//标记原决策方向同心环存在敌人
				is_emery_in_chosen_ring = true;
			}
			//若该位置存在食物/尸体
			else if (chosen_nested_ring[direct].type.front() == ring_obj::FOOD ||
				chosen_nested_ring[direct].type.front() == ring_obj::CORPSE)
			{
				//记录食物/尸体信息
				level_store[chosen_direct].value += 1.0f / (ring_index + 1);
				//标记当前同心环延申方向
				is_extend_chosen_ring = true;
				//获取新同心环中心坐标
				chosen_center = chosen_nested_ring[direct].coord.front();
			}
		}

		//若原决策方向存在敌人则结束循环
		if (is_emery_in_chosen_ring == true)
			break;
	}

	//生成危险度加权方式
	int weight_way = static_cast<int>(gen_AI(0, 100));
	//勇锐度越高则危险度助力可行度可能性越大
	if (weight_way < grit_level)
	{
		level_store[now_direct].go = level_store[now_direct].value +
			level_store[now_direct].danger;
		level_store[chosen_direct].go = level_store[chosen_direct].value +
			level_store[chosen_direct].danger;
	}
	//反之危险度削弱可行度
	else
	{
		level_store[now_direct].go = level_store[now_direct].value -
			level_store[now_direct].danger;
		level_store[chosen_direct].go = level_store[chosen_direct].value -
			level_store[chosen_direct].danger;
	}

	//若当前方向可行度较原决策方向高则采用当前方向
	if (level_store[now_direct].go > level_store[chosen_direct].go)
		return true;
	else
		return false;
}

}