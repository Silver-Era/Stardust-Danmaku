#include"角色.h"

//使用角色类
using Gluttonous_Snake::Character;

namespace Gluttonous_Snake
{

//====死亡回调管理注入====//
void Character::callback_sign(function<void(Character* entity)> way)
{
	callback = way;
}

//====事件接收====//
void Character::incident_receive(const vector<incident>& input)
{
	//简化表示路径
	auto& receiver = incident_info.receiver;
	//清空原有信息
	receiver.clear();
	//获取新信息
	receiver = input;
}

//====进食逻辑处理====//
void Character::eat(const int& index)
{
	//若外界未提供进食事件索引则自行检索进食事件
	//玩家等非常态事件处理对象使用
	if (index == Set_Gen.None_Use_Index)
	{
		//简化表示路径
		auto& receiver = incident_info.receiver;

		//事件类型存储
		int incident_type = Set_Gen.None_Use_Index;
		for (int seek_time = 0; seek_time < receiver.size(); seek_time++)
		{
			//获取事件类型信息
			bit_calcu(incident_type, receiver[seek_time].main,
				Set_Inc.type_begin, Set_Inc.type_end);
			//若检测到进食事件则累计能量
			if (incident_type == Set_Inc.Eat)
				energe_grow();
		}
	}
	//若外界提供进食事件索引则直接触发相关逻辑
	//目的为加快 AI 事件处理效率
	else
		energe_grow();
}

//====死亡逻辑处理====//
void Character::death(const int& index)
{
	//若外界未提供死亡事件索引则自行检索死亡事件
	//玩家等非常态事件处理对象使用
	if (index == Set_Gen.None_Use_Index)
	{
		//简化表示路径
		auto& receiver = incident_info.receiver;

		//事件类型存储
		int incident_type = Set_Gen.None_Use_Index;
		for (int seek_time = 0; seek_time < receiver.size(); seek_time++)
		{
			//获取事件类型信息
			bit_calcu(incident_type, receiver[seek_time].main,
				Set_Inc.type_begin, Set_Inc.type_end);
			//若检测到死亡事件则触发回调
			if (incident_type == Set_Inc.Death)
			{
				//标记死亡状态
				death_info.is_alive = false;
				//触发回调
				callback(this);
				return;
			}
		}
	}
	//若外界提供死亡事件索引则直接触发相关逻辑
	//目的为加快 AI 事件处理效率
	else
	{
		//标记死亡状态
		death_info.is_alive = false;
		//触发回调
		callback(this);
	}
}

}