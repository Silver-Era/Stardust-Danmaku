#include"角色.h"

//使用角色类
using Gluttonous_Snake::Character;

namespace Gluttonous_Snake
{

//====角色速度发送====//
void Character::speed_transmit(int& receiver)
{
	receiver = static_cast<int>(move_info.second_speed);
}

//====角色移动状态发送====//
bool Character::is_char_run(void)
{
	return move_info.is_run;
}

//====角色当前能量值发送====//
void Character::energe_info_transmit(int& energe_now, int& energe_up)
{
	energe_now = static_cast<int>(energe_info.energe);
	energe_up = static_cast<int>(energe_info.energe_conv);
}

//====视口分割线信息发送====//
void Character::view_split_line_transmit(vector<float>& receiver)
{
	receiver = view_split_line;
}

//====粗略感知视口范围信息发送====//
void Character::viewport_transmit_corase(coord_range& view)
{
	view = coarse_sense_range;
}

//====警戒感知视口范围信息发送====//
void Character::viewport_transmit_alert(coord_range& view)
{
	view = alert_sense_range;
}

//====精确感知视口范围发送====//
void Character::viewport_transmit_exact(coord_range& view)
{
	view = exact_sense_range;
}

//====事件接收许可发送====//
bool Character::is_incient_need(void)
{
	return incident_info.is_incident_need;
}

//====蛇头坐标发送——浮点数版本====//
void Character::coord_transmit_head(coord_float& receiver)
{
	receiver = body.front();
}

//====蛇头坐标发送——整数版本====//
void Character::coord_transmit_head(coord_int& receiver)
{
	//引擎坐标类型无跨精度隐式转换，须显式取整
	receiver = to_int(body.front());
}

//====完全蛇身坐标发送——浮点数版本====//
void Character::coord_transmit_all(vector<coord_float>& receiver)
{
	//返回全部蛇身坐标
	receiver = body;
}

//====完全蛇身坐标发送——整数版本====//
void Character::coord_transmit_all(vector<coord_int>& receiver)
{
	//清空原有信息
	receiver.clear();
	//预分配足量内存
	receiver.reserve(body.size());
	//逐节取整返回
	for (int copy_time = 0; copy_time < body.size(); copy_time++)
		receiver.push_back(to_int(body[copy_time]));
}

//====部分蛇身坐标发送——浮点数版本====//
void Character::coord_transmit_part(const coord_range& range, vector<coord_float>& receiver)
{
	//清空原有信息
	receiver.clear();
	//返回查询范围内坐标
	for (int transmit_time = 0; transmit_time < body.size(); transmit_time++)
	{
		//简化表示路径
		auto& coord = body[transmit_time];
		if (coord.X <= range.right &&
			coord.X >= range.left &&
			coord.Y <= range.up &&
			coord.Y >= range.down)
			receiver.push_back(coord);
	}
}

//====部分蛇身坐标发送——整数版本====//
void Character::coord_transmit_part(const coord_range& range, vector<coord_int>& receiver)
{
	//清空原有信息
	receiver.clear();
	//返回查询范围内坐标
	for (int transmit_time = 0; transmit_time < body.size(); transmit_time++)
	{
		//简化表示路径
		auto& coord = body[transmit_time];
		if (coord.X <= range.right &&
			coord.X >= range.left &&
			coord.Y <= range.up &&
			coord.Y >= range.down)
			receiver.push_back(to_int(coord));
	}
}

}