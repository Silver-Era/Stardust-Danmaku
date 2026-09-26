#include"角色.h"

//使用AI类型
using Gluttonous_Snake::AI;
//使用环坐标类型枚举
using enum Gluttonous_Snake::ring_obj;

namespace Gluttonous_Snake
{

//定义静态随机数生成器成员
engine::Random_Generator AI::gen_AI;

//====勇锐度加权====//
void AI::grit_level_weight(void)
{
	//危险度加权方式
	int danger_weight_way = Set_Gen.None_Use_Index;
	//价值度加权方式
	int value_weight_way = Set_Gen.None_Use_Index;
	//加权概率存储
	int bias_roll = Set_Gen.None_Use_Index;

	//----生成加权倾向----//

	//若为激进策略实体
	if (grit_level >= Set_Chr.agressive_begin)
	{
		//保留一定加负权概率
		bias_roll = static_cast<int>(gen_AI(grit_level / 2, 100));
	}
	//若为中立策略实体
	else if (grit_level == Set_Chr.balanced)
	{
		//直接返回
		//放弃本次加权
		return;
	}
	//若为保守策略实体
	else if (grit_level <= Set_Chr.defensive_end)
	{
		//保留一定加正权概率
		bias_roll = static_cast<int>(gen_AI(0, 100 - grit_level));
	}

	//若为激进加权
	if (bias_roll >= Set_Chr.agressive_begin)
	{
		//危险度加负权
		danger_weight_way = Set_Chr.negative;
		//价值度加正权
		value_weight_way = Set_Chr.positive;
	}
	//若为中立加权或中立策略
	else if (bias_roll == Set_Chr.balanced)
	{
		//直接返回
		//放弃本次加权
		return;
	}
	//若为保守加权
	else if (bias_roll <= Set_Chr.defensive_end)
	{
		//危险度加正权
		danger_weight_way = Set_Chr.positive;
		//价值度加负权
		value_weight_way = Set_Chr.negative;
	}

	//加权倍率存储
	float weight_power = 0.0f;

	//若为激进策略实体
	if (grit_level >= Set_Chr.agressive_begin)
	{
		//若危险度加正权
		if (danger_weight_way == Set_Chr.positive)
		{
			//随机数生成器只能生成整数，故需要转换
			weight_power = static_cast<float>(gen_AI(105 - (grit_level - 50) * 4,
				115 - (grit_level - 50) * 4));
			//转换为浮点倍率
			weight_power /= 100.0f;
			for (int weight_time = 0; weight_time < static_cast<int>(level_store.size()); weight_time++)
				level_store[weight_time].danger *= weight_power;

			//随机数生成器只能生成整数，故需要转换
			weight_power = static_cast<float>(gen_AI(100 - (grit_level - 50) * 3,
				110 - (grit_level - 50) * 3));
			//转换为浮点倍率
			weight_power /= 100.0f;
			for (int weight_time = 0; weight_time < static_cast<int>(level_store.size()); weight_time++)
				level_store[weight_time].value /= weight_power;
		}
		//若价值度加正权
		else
		{
			//随机数生成器只能生成整数，故需要转换
			weight_power = static_cast<float>(gen_AI(95 + (grit_level - 50) * 4,
				105 + (grit_level - 50) * 4));
			//转换为浮点倍率
			weight_power /= 100.0f;
			for (int weight_time = 0; weight_time < static_cast<int>(level_store.size()); weight_time++)
				level_store[weight_time].value *= weight_power;

			//随机数生成器只能生成整数，故需要转换
			weight_power = static_cast<float>(gen_AI(90 + (grit_level - 50) * 5,
				100 + (grit_level - 50) * 5));
			//转换为浮点倍率
			weight_power /= 100.0f;
			for (int weight_time = 0; weight_time < static_cast<int>(level_store.size()); weight_time++)
				level_store[weight_time].danger /= weight_power;
		}
	}
	//若为保守策略实体
	else if (grit_level <= Set_Chr.defensive_end)
	{
		//若危险度加正权
		if (danger_weight_way == Set_Chr.positive)
		{
			//随机数生成器只能生成整数，故需要转换
			weight_power = static_cast<float>(gen_AI(115 - grit_level * 4, 125 - grit_level * 4));
			//转换为浮点倍率
			weight_power /= 100.0f;
			for (int weight_time = 0; weight_time < static_cast<int>(level_store.size()); weight_time++)
				level_store[weight_time].danger *= weight_power;

			//随机数生成器只能生成整数，故需要转换
			weight_power = static_cast<float>(gen_AI(110 - grit_level * 3, 120 - grit_level * 3));
			//转换为浮点倍率
			weight_power /= 100.0f;
			for (int weight_time = 0; weight_time < static_cast<int>(level_store.size()); weight_time++)
				level_store[weight_time].value /= weight_power;
		}
		//若价值度加正权
		else
		{
			//随机数生成器只能生成整数，故需要转换
			weight_power = static_cast<float>(gen_AI(85 + grit_level * 4, 95 + grit_level * 4));
			//转换为浮点倍率
			weight_power /= 100.0f;
			for (int weight_time = 0; weight_time < static_cast<int>(level_store.size()); weight_time++)
				level_store[weight_time].value *= weight_power;

			//随机数生成器只能生成整数，故需要转换
			weight_power = static_cast<float>(gen_AI(80 + grit_level * 5, 90 + grit_level * 5));
			//转换为浮点倍率
			weight_power /= 100.0f;
			for (int weight_time = 0; weight_time < static_cast<int>(level_store.size()); weight_time++)
				level_store[weight_time].danger /= weight_power;
		}
	}
}

//====粗糙事件决策====//
void AI::corase_incident_decesion(void)
{
	//舍弃移动方向存储
	int waive_direct = Set_Gen.None_Use_Index;
	//记录舍弃移动方向
	//说明：旧实现以 -history_direct 取反，依赖失传枚举取值，改为显式映射
	move_direct_trans(waive_direct, direct_opposite(move_info.history_direct));

	//当前移动方向存储
	int history_direct = Set_Gen.None_Use_Index;
	//记录当前移动方向
	move_direct_trans(history_direct, move_info.history_direct);

	//计算可行度
	for (int now_direct = 0; now_direct < Set_Chr.move_direct_num; now_direct++)
	{
		//简化表示路径
		auto& now_level = level_store[now_direct];
		now_level.go = now_level.value - now_level.danger;
	}

	//当前被选择方向存储
	int chosen_direct = Set_Gen.None_Use_Index;
	//当前最高可行度
	float chosen_direct_level = Set_Chr.go_level_less;

	//决定移动方向
	for (int now_judge_direct = 0; now_judge_direct < Set_Chr.move_direct_num; now_judge_direct++)
	{
		//若为可行度最大方向则记录
		if (level_store[now_judge_direct].go > chosen_direct_level &&
			now_judge_direct != waive_direct)
		{
			//记录当前判断方向
			chosen_direct = now_judge_direct;
			//记录该方向可行度
			chosen_direct_level = level_store[now_judge_direct].go;
		}
		//若当前移动方向与当前最高可行度一致
		//则使用当前移动方向避免死锁
		//(防止所有方向可行度均相同或均不存在事件)
		else if (history_direct != Set_Gen.None_Use_Index &&
			chosen_direct_level == level_store[history_direct].go)
			chosen_direct = history_direct;
	}

	//若未能决策出方向则随机选择
	if (chosen_direct == Set_Gen.None_Use_Index)
		chosen_direct = static_cast<int>(gen_AI(0, Set_Chr.move_direct_num - 1));

	//设置移动方向
	move_direct_set(chosen_direct);
}

//====精确坐标决策====//
void AI::exact_coord_decesion(void)
{
	//舍弃方向存储
	int waive_direct = Set_Gen.None_Use_Index;
	//记录舍弃方向
	move_direct_trans(waive_direct, direct_opposite(move_info.history_direct));

	//精确感知范围直径存储
	int ring_diameter = exact_sense_range.right - exact_sense_range.left + 1;
	//同心环数存储
	//最内层环心不算做一环
	//故环数无需四舍五入
	int ring_num = ring_diameter / 2;

	//重置精确坐标同心环存储
	concentric_ring.assign(ring_num, {});
	//建立同心环
	concentric_ring_build();
	//重置可行度存储
	level_store.assign(Set_Chr.move_direct_num, {});

	//当前决策移动方向存储
	int chosen_direct = Set_Gen.None_Use_Index;
	//当前决策移动方向坐标索引存储
	int chosen_index = Set_Gen.None_Use_Index;

	//同心环检测
	for (int ring_index = 0; ring_index < ring_num; ring_index++)
	{
		//简化表示路径
		auto& now_ring = concentric_ring[ring_index];

		//环内各方向检测
		for (int now_direct = 0; now_direct < Set_Chr.move_direct_num; now_direct++)
		{
			//简化表示路径
			auto& now_pos = now_ring[now_direct];

			//若当前查看方向为舍弃方向则略过
			if (now_direct == waive_direct)
				continue;

			//方向内各坐标检测
			for (int pos_index = 0; pos_index < static_cast<int>(now_pos.coord.size()); pos_index++)
			{
				//简化表示路径
				auto& pos_type = now_pos.type[pos_index];

				//若该位置存在敌人
				if (pos_type == ring_obj::ENEMY)
				{
					//记录敌人信息
					level_store[now_direct].danger += 1.0f / (ring_index + 1);
				}
				//若该位置存在食物/尸体
				if (pos_type == ring_obj::FOOD || pos_type == ring_obj::CORPSE)
				{
					//记录相关信息
					level_store[now_direct].value += 1.0f / (ring_index + 1);
					//若尚未产生决策
					if (chosen_direct == Set_Gen.None_Use_Index)
					{
						//暂时以当前方向为决策结果
						chosen_direct = now_direct;
						//同时记录当前坐标索引
						chosen_index = pos_index;
					}
					//若已经产生决策
					//则比较原决策方向与当前方向可行度高低
					else
					{
						//比较两方向优劣
						bool is_now_better = nested_ring_dire_comp(chosen_direct, chosen_index,
							now_direct, pos_index, ring_index);

						//若当前方向较好则改变决策
						if (is_now_better == true)
						{
							//改变决策结果
							chosen_direct = now_direct;
							//同时记录当前坐标索引
							chosen_index = pos_index;
						}
					}
				}
			}
		}

		//若当前决策方向存在则结束决策
		if (chosen_direct != Set_Gen.None_Use_Index)
		{
			//设置移动方向
			move_direct_set(chosen_direct);
			break;
		}
	}

	//若当前决策方向不存在
	//即精确感知范围内只有敌人没有食物/尸体
	//则进行托底决策
	if (chosen_direct == Set_Gen.None_Use_Index)
	{
		//可能方向存储
		vector<int> possible_choose_direct{};
		//收录未存在敌人的方向
		for (int now_direct = 0; now_direct < Set_Chr.move_direct_num; now_direct++)
		{
			if (level_store[now_direct].danger <= 0)
				possible_choose_direct.push_back(now_direct);
		}
		//若八个方向均存在敌人
		if (possible_choose_direct.size() == 0)
		{
			//若当前存在历史方向则直接保留原移动方向
			if (move_info.history_direct != Set_Gen.None_Move_Dire)
			{
				//保留原方向，不做设置
			}
			//若不存在历史方向则进行随机
			else
			{
				//随机挑选移动方向
				int random_direct = static_cast<int>(gen_AI(0, Set_Chr.move_direct_num - 1));
				//设置移动方向
				move_direct_set(random_direct);
			}
		}
		//若存在无害方向
		else
		{
			//随机挑选方向记录索引
			int random_index = static_cast<int>(gen_AI(0,
				static_cast<int64_t>(possible_choose_direct.size()) - 1));
			//设置移动方向
			move_direct_set(possible_choose_direct[random_index]);
		}
	}
}

//====移动逻辑处理====//
void AI::move()
{
	//若已经接收事件则开启决策
	if (incident_info.is_incident_need == true)
	{
		//重置决策体系标记
		is_anything_exact = false;

		//重置当前最短事件发生距离
		incident_info.least_disetence_now = char_update_mode::NONE;

		//处理事件获取周围信息
		incident_process();

		//若不存在精确事件启用粗糙事件决策体系
		if (is_anything_exact == false)
		{
			//勇锐度加权
			grit_level_weight();
			//粗糙事件决策
			corase_incident_decesion();
		}
		//反之启用精确坐标决策体系
		else
		{
			//精确事件决策
			exact_coord_decesion();
		}

		//重置事件接收许可证
		incident_info.is_incident_need = false;

		//重新计算事件接收间隔
		incident_receive_gap(incident_info.least_disetence_now);
	}

	//移动命令执行
	coord_update();

	//若死亡状态已标记则触发回调（可能注销本实体，故置于末尾）
	if (death_info.is_alive == false)
		death(death_info.index);
	else
	{
		//累计未接收事件的帧数
		incident_info.now_gap_time++;
		//若事件接收间隔过去则更新视口范围并请求新事件
		if (incident_info.now_gap_time >= incident_info.receive_gap)
		{
			incident_info.now_gap_time = 0;
			incident_info.is_incident_need = true;
			//更新粗略感知视口范围
			view_range_update(char_update_mode::COARSE);
			//更新警戒感知范围
			view_range_update(char_update_mode::ALERT);
			//更新精确感知视口范围
			view_range_update(char_update_mode::EXACT);
		}
	}
}

}