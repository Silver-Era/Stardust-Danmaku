#include"角色.h"

//使用AI类型
using Gluttonous_Snake::AI;

namespace Gluttonous_Snake
{

//====敌人出现事件处理====//
void AI::incident_ememy_appear(const incident& incident_main, const int& incident_type)
{
	//若为精确坐标事件
	//则将精确坐标追加到参数容器中
	if (incident_type == Set_Inc.Nearby_Other_Detailed)
	{
		//构造新元素
		enemy_group.push_back({});
		//简化表示路径
		auto& new_enemy = enemy_group.back();
		//保存精确蛇身坐标
		new_enemy = incident_main.auxi;
		//更新精确事件获取标志
		is_anything_exact = true;
		//记录当前最近事件发生距离
		incident_info.least_disetence_now = char_update_mode::EXACT;
		//若存在精确事件则不进行粗糙决策判断
		//改用基于精确坐标的决策体系
		return;
	}

	//若不存在精确事件则进行勇锐度等评判
	//启用可行度决策体系
	if (is_anything_exact == false)
	{
		//当前事件发生方向
		int incident_direct = Set_Gen.None_Use_Index;
		//获取当前事件方向信息
		bit_calcu(incident_direct, incident_main.main,
			Set_Inc.dire_begin, Set_Inc.dire_end);

		//当前事件发生距离
		int incident_distence = Set_Gen.None_Use_Index;
		//获取当前事件距离信息
		bit_calcu(incident_distence, incident_main.main,
			Set_Inc.distence_begin, Set_Inc.distence_end);
		//若为更高级别事件距离信息则记录
		if (incident_distence > static_cast<int>(incident_info.least_disetence_now))
			incident_info.least_disetence_now = static_cast<char_update_mode>(incident_distence);

		//敌人长度存储
		int enemy_stlen = 0;
		//获取敌人长度信息
		bit_calcu(enemy_stlen, incident_main.main,
			Set_Inc.others_stlen_begin, Set_Inc.others_stlen_end);

		//当前蛇身节数存储
		int self_stlen = static_cast<int>(body.size());

		//若敌人长度比当前实体更长
		if (enemy_stlen > self_stlen)
		{
			//若长度相差悬殊则采用倍率计算公式
			if (enemy_stlen > (self_stlen * 2))
			{
				//危险度加大值
				level_store[incident_direct].danger += (static_cast<float>(enemy_stlen) / self_stlen);
				//价值度加小值
				level_store[incident_direct].value += (static_cast<float>(enemy_stlen) / self_stlen) / 2;
			}
			//若长度相差不大则采用固定计算公式
			else
			{
				//危险度加大值
				level_store[incident_direct].danger += Set_Chr.stlen_danger;
				//价值度加小值
				level_store[incident_direct].value += Set_Chr.value_others_danger;
			}
		}
		//若敌人长度与当前实体一致
		else if (enemy_stlen == self_stlen)
		{
			//价值度与危险度加等值
			level_store[incident_direct].danger += Set_Chr.stlen_equal;
			level_store[incident_direct].value += Set_Chr.value_others_equal;
		}
		//若敌人长度比当前实体更短
		else if (enemy_stlen < self_stlen)
		{
			//若长度相差悬殊则采用倍率计算公式
			//说明：敌人长度为零表示长度未知，此时不可用于除数
			if (enemy_stlen > 0 && enemy_stlen < (self_stlen * 0.5))
			{
				//危险度加小值
				level_store[incident_direct].danger += (static_cast<float>(self_stlen) / enemy_stlen) / 2;
				//价值度加大值
				level_store[incident_direct].value += (static_cast<float>(self_stlen) / enemy_stlen);
			}
			//若长度相差不大则采用固定计算公式
			else
			{
				//危险度加小值
				level_store[incident_direct].danger += Set_Chr.stlen_safe;
				//价值度加大值
				level_store[incident_direct].value += Set_Chr.value_others_safe;
			}
		}

		//若敌人长度不可完全得知则额外追加危险度
		if (bit_calcu(incident_main.main, Set_Inc.others_body_integra) == Set_Inc.unvisible_integra)
			level_store[incident_direct].danger += Set_Chr.stlen_unvisible;
	}
}

//====食物出现事件处理====//
void AI::incident_food_appear(const incident& incident_main, const int& incident_type)
{
	//若为精确坐标事件
	//则将精确坐标追加到参数容器中
	if (incident_type == Set_Inc.Nearby_Food_Detailed)
	{
		//追加坐标
		food_coord.insert(food_coord.end(), incident_main.auxi.begin(), incident_main.auxi.end());
		//更新精确事件获取标志
		is_anything_exact = true;
		//记录当前最近事件发生距离
		incident_info.least_disetence_now = char_update_mode::EXACT;
		//若存在精确事件则不进行粗糙决策判断
		//改用基于精确坐标的决策体系
		return;
	}

	//若不存在精确事件则进行勇锐度等评判
	//启用可行度决策体系
	if (is_anything_exact == false)
	{
		//当前事件发生方向
		int incident_direct = Set_Gen.None_Use_Index;
		//获取当前事件方向信息
		bit_calcu(incident_direct, incident_main.main, Set_Inc.dire_begin, Set_Inc.dire_end);

		//当前事件发生距离
		int incident_distence = Set_Gen.None_Use_Index;
		//获取当前事件距离信息
		bit_calcu(incident_distence, incident_main.main,
			Set_Inc.distence_begin, Set_Inc.distence_end);
		//若为更高级别事件距离信息则记录
		if (incident_distence > static_cast<int>(incident_info.least_disetence_now))
			incident_info.least_disetence_now = static_cast<char_update_mode>(incident_distence);

		//食物出现方向价值度更新
		level_store[incident_direct].value += Set_Chr.value_food;
	}
}

//====尸体出现事件处理====//
void AI::incident_corpse_appear(const incident& incident_main, const int& incident_type)
{
	//若为精确坐标事件
	//则将精确坐标追加到参数容器中
	if (incident_type == Set_Inc.Nearby_Corpse_Detailed)
	{
		//追加坐标
		corpse_coord.insert(corpse_coord.end(), incident_main.auxi.begin(), incident_main.auxi.end());
		//更新精确事件获取标志
		is_anything_exact = true;
		//记录当前最近事件发生距离
		incident_info.least_disetence_now = char_update_mode::EXACT;
		//若存在精确事件则不进行粗糙决策判断
		//改用基于精确坐标的决策体系
		return;
	}

	//若不存在精确事件则进行勇锐度等评判
	//启用可行度决策体系
	if (is_anything_exact == false)
	{
		//当前事件发生方向
		int incident_direct = Set_Gen.None_Use_Index;
		//获取当前事件方向信息
		bit_calcu(incident_direct, incident_main.main, Set_Inc.dire_begin, Set_Inc.dire_end);

		//当前事件发生距离
		int incident_distence = Set_Gen.None_Use_Index;
		//获取当前事件距离信息
		bit_calcu(incident_distence, incident_main.main,
			Set_Inc.distence_begin, Set_Inc.distence_end);
		//若为更高级别事件距离信息则记录
		if (incident_distence > static_cast<int>(incident_info.least_disetence_now))
			incident_info.least_disetence_now = static_cast<char_update_mode>(incident_distence);

		//尸体数量存储
		int corpse_stlen = 0;
		bit_calcu(corpse_stlen, incident_main.main,
			Set_Inc.corpse_stlen_begin, Set_Inc.corpse_stlen_end);

		//若尸体数量相较默认数值较大
		//则采用尸体数量数值作为价值度
		if (corpse_stlen > Set_Chr.value_corpse * 2)
			level_store[incident_direct].value += corpse_stlen;
		//否则统一使用尸体默认价值度
		else
			level_store[incident_direct].value += Set_Chr.value_corpse;
	}
}

//====快速逼近事件处理====//
void AI::incident_apporching_fast(const incident& incident_main, const int& incident_type)
{
	//若不存在精确事件则进行勇锐度等评判
	//启用可行度决策体系
	if (is_anything_exact == false)
	{
		//当前事件发生方向
		int incident_direct = Set_Gen.None_Use_Index;
		//获取当前事件方向信息
		bit_calcu(incident_direct, incident_main.main, Set_Inc.dire_begin, Set_Inc.dire_end);

		//当前事件发生距离
		int incident_distence = Set_Gen.None_Use_Index;
		//获取当前事件距离信息
		bit_calcu(incident_distence, incident_main.main,
			Set_Inc.distence_begin, Set_Inc.distence_end);
		//若为更高级别事件距离信息则记录
		if (incident_distence > static_cast<int>(incident_info.least_disetence_now))
			incident_info.least_disetence_now = static_cast<char_update_mode>(incident_distence);

		//若为敌人快速逼近当前实体则摧毁其胆气
		if (incident_type == Set_Inc.Nearby_Other_Fast_Approach)
		{
			//系数相乘放大效应
			level_store[incident_direct].danger *= 1.5f;
			//系数相乘缩小效应
			level_store[incident_direct].value *= 0.67f;
		}
		//若为当前实体快速逼近敌人则鼓舞其士气
		if (incident_type == Set_Inc.Fast_Approach_Nearby_Other)
		{
			//系数相乘缩小效应
			level_store[incident_direct].danger *= 0.67f;
			//系数相乘放大效应
			level_store[incident_direct].value *= 1.5f;
		}
	}
}

//====事件处理总函数====//
void AI::incident_process(void)
{
	//重置相关存储器
	enemy_group.clear();
	food_coord.clear();
	corpse_coord.clear();
	//重置可行度判断体系
	level_store.assign(Set_Chr.move_direct_num, {});

	//当前事件类型
	int incident_type = Set_Gen.None_Use_Index;

	//简化表示路径
	auto& receiver = incident_info.receiver;

	//开始处理事件
	for (int process_time = 0; process_time < receiver.size(); process_time++)
	{
		//获取事件类型信息
		bit_calcu(incident_type, receiver[process_time].main,
			Set_Inc.type_begin, Set_Inc.type_end);
		//若为死亡事件
		if (incident_type == Set_Inc.Death)
		{
			//记录死亡事件索引
			death_info.index = process_time;
			//记录死亡状态
			death_info.is_alive = false;
			//直接返回不进行后续事件处理
			return;
		}
		//若为进食事件
		else if (incident_type == Set_Inc.Eat)
			eat(process_time);
		//若为常规事件(敌人/食物)
		else if (incident_type >= Set_Inc.Nearby_Other_Simple && incident_type <= Set_Inc.Nearby_Food_Detailed)
		{
			//若为敌人出现事件
			if (incident_type == Set_Inc.Nearby_Other_Simple || incident_type == Set_Inc.Nearby_Other_Detailed)
				incident_ememy_appear(receiver[process_time], incident_type);
			//若为食物出现事件
			else
				incident_food_appear(receiver[process_time], incident_type);
		}
		//若为机遇事件(尸体)
		else if (incident_type == Set_Inc.Nearby_Corpse_Simple || incident_type == Set_Inc.Nearby_Corpse_Detailed)
			incident_corpse_appear(receiver[process_time], incident_type);
		//若为危机事件(快速逼近)
		else if (incident_type == Set_Inc.Nearby_Other_Fast_Approach ||
			incident_type == Set_Inc.Fast_Approach_Nearby_Other)
			incident_apporching_fast(receiver[process_time], incident_type);
	}
}

}