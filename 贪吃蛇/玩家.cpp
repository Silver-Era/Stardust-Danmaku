#include"角色.h"

//使用玩家类
using Gluttonous_Snake::Player;
//使用玩家视口更新模式枚举
using enum Gluttonous_Snake::char_update_mode;

namespace Gluttonous_Snake
{

//====键位映射转换====//
void Player::key_map_transform(void)
{
	//简化表示路径
	auto& key_set = setter.key_mapping_set;

	//根据玩家编号选择对应的字符键位
	char upChar = key_set.Up_Key_Char_1;
	char downChar = key_set.Down_Key_Char_1;
	char leftChar = key_set.Left_Key_Char_1;
	char rightChar = key_set.Right_Key_Char_1;
	char runChar = key_set.Run_Key_Char_1;

	switch (ID)
	{
	case 2:
	{
		upChar = key_set.Up_Key_Char_2;
		downChar = key_set.Down_Key_Char_2;
		leftChar = key_set.Left_Key_Char_2;
		rightChar = key_set.Right_Key_Char_2;
		runChar = key_set.Run_Key_Char_2;
		break;
	}
	case 3:
	{
		upChar = key_set.Up_Key_Char_3;
		downChar = key_set.Down_Key_Char_3;
		leftChar = key_set.Left_Key_Char_3;
		rightChar = key_set.Right_Key_Char_3;
		runChar = key_set.Run_Key_Char_3;
		break;
	}
	case 4:
	{
		upChar = key_set.Up_Key_Char_4;
		downChar = key_set.Down_Key_Char_4;
		leftChar = key_set.Left_Key_Char_4;
		rightChar = key_set.Right_Key_Char_4;
		runChar = key_set.Run_Key_Char_4;
		break;
	}
	default:
	{
		//编号越界时回退玩家 1 键位
		break;
	}
	}

	//方向键转大写字母（raylib 键盘码与字符 ASCII 一致）
	key_map_info.rise = static_cast<uint16_t>(toupper(upChar));
	key_map_info.down = static_cast<uint16_t>(toupper(downChar));
	key_map_info.left = static_cast<uint16_t>(toupper(leftChar));
	key_map_info.right = static_cast<uint16_t>(toupper(rightChar));

	//疾跑键特殊处理：空格映射为 KEY_SPACE，其余按大写字母处理
	if (runChar == ' ')
		key_map_info.run = KEY_SPACE;
	else
		key_map_info.run = static_cast<uint16_t>(toupper(runChar));
}

//====输入命令获取====//
void Player::order_get(void)
{
	//简化表示路径
	auto& key = key_map_info;

	//若疾跑键位仍为初始值则说明键位尚未初始化
	//进行键位映射
	if (key.run == 0)
		key_map_transform();

	//若检测到向左移动键位被按下
	if (IsKeyDown(key.left))
		player_order.push_back(key.left);
	//若检测到向右移动键位被按下
	if (IsKeyDown(key.right))
		player_order.push_back(key.right);
	//若检测到向上移动键位被按下
	if (IsKeyDown(key.rise))
		player_order.push_back(key.rise);
	//若检测到向下移动键位被按下
	if (IsKeyDown(key.down))
		player_order.push_back(key.down);
	//若检测到疾跑键位被按下
	if (IsKeyDown(key.run))
		player_order.push_back(key.run);
}

//====移动命令转换====//
void Player::order_trans_move(void)
{
	//主方向控制
	int in_main = Set_Gen.None_Move_Dire;
	//副方向控制
	int in_auxi = Set_Gen.None_Move_Dire;
	//疾跑控制
	bool is_run_key = false;

	//简化表示路径
	auto& key = key_map_info;

	//转换本轮输入命令
	for (int process_time = 0; process_time < player_order.size(); process_time++)
	{
		//检测是否开启疾跑
		if (player_order[process_time] == key.run)
			is_run_key = true;
		//若主方向尚未存储则存储主方向
		else if (in_main == Set_Gen.None_Move_Dire)
		{
			//检测是否向左移动
			if (player_order[process_time] == key.left)
				in_main = Set_Chr.Dir_W;
			//检测是否向右移动
			else if (player_order[process_time] == key.right)
				in_main = Set_Chr.Dir_E;
			//检测是否向上移动
			else if (player_order[process_time] == key.rise)
				in_main = Set_Chr.Dir_N;
			//检测是否向下移动
			else if (player_order[process_time] == key.down)
				in_main = Set_Chr.Dir_S;
			//重置副方向
			in_auxi = Set_Gen.None_Move_Dire;
		}
		//若主方向已存储且副方向未存储则存储副方向
		else if (in_auxi == Set_Gen.None_Move_Dire)
		{
			//检测是否向左移动
			if (player_order[process_time] == key.left)
				in_auxi = Set_Chr.Dir_W;
			//检测是否向右移动
			else if (player_order[process_time] == key.right)
				in_auxi = Set_Chr.Dir_E;
			//检测是否向上移动
			else if (player_order[process_time] == key.rise)
				in_auxi = Set_Chr.Dir_N;
			//检测是否向下移动
			else if (player_order[process_time] == key.down)
				in_auxi = Set_Chr.Dir_S;
			//副方向与主方向相同或相反均为无效输入
			//说明：旧实现以 -in_main 判定反向，依赖失传枚举取值，属缺陷
			if (in_auxi == in_main || in_auxi == direct_opposite(in_main))
				in_auxi = Set_Gen.None_Move_Dire;
		}
	}

	/*
	方向合成与更新
	说明：旧实现无方向输入时会以无效值覆写 history_direct，
	      且以 -history_direct 判定反向，均属缺陷
	      本实现仅在存在有效方向输入时更新，且反向判定走 direct_opposite
	*/
	//本轮存在有效方向输入
	if (in_main != Set_Gen.None_Move_Dire)
	{
		//合成最终移动方向
		int composed = direct_compose(in_main, in_auxi);
		//禁止反向移动（历史方向有效时才校验）
		if (move_info.history_direct == Set_Gen.None_Move_Dire ||
			composed != direct_opposite(move_info.history_direct))
		{
			//修改历史方向
			move_info.history_direct = composed;
			//设置移动方向结构体
			move_direct.main = in_main;
			move_direct.auxi = in_auxi;
		}
	}

	//疾跑状态切换
	if (is_run_key == true && move_info.is_run == false)
	{
		//疾跑模式开启
		move_info.is_run = true;
		//提高原始速度
		move_info.second_speed *= 2.0f;
		//更新帧速度与履带节距索引
		frame_speed_calcu();
	}
	else if (is_run_key == false && move_info.is_run == true)
	{
		//疾跑模式关闭
		move_info.is_run = false;
		//恢复原始速度
		move_info.second_speed /= 2.0f;
		//更新帧速度与履带节距索引
		frame_speed_calcu();
	}
}

//====移动逻辑处理====//
void Player::move(void)
{
	//获取外界指令输入
	order_get();

	//移动命令转换
	order_trans_move();

	//移动命令执行
	coord_update();

	//清空过往输入
	player_order.clear();

	//累计未接收事件的帧数
	incident_info.now_gap_time++;

	//若当前已接收事件则开始处理
	if (incident_info.is_incident_need == true)
	{
		//先行复位接收许可
		//避免死亡注销后写入已释放内存
		incident_info.is_incident_need = false;
		//进食逻辑处理
		eat();
		//死亡逻辑处理（可能触发注销本实体，故置于末尾）
		death();
	}
	//若事件接收间隔已过去则请求新事件
	else if (incident_info.now_gap_time >= incident_info.receive_gap)
	{
		incident_info.now_gap_time = 0;
		incident_info.is_incident_need = true;
		//更新粗略感知视口范围
		view_range_update(COARSE);
		//更新警戒感知范围
		view_range_update(ALERT);
		//更新精确感知视口范围
		view_range_update(EXACT);
	}
}

}