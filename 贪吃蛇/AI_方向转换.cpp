#include"角色.h"

//使用AI类型
using Gluttonous_Snake::AI;

namespace Gluttonous_Snake
{

//====区块方向转换====//
void AI::block_direct_trans(const int& block_direct, int& move_direct_now,
	int& main_direct, int& auxi_direct)
{
	//若区块方向为正西
	if (block_direct == Set_Inc.Dir_W)
	{
		move_direct_now = Set_Chr.Dir_W;
		main_direct = Set_Chr.Dir_W;
		auxi_direct = Set_Gen.None_Move_Dire;
	}
	//若区块方向为正东
	else if (block_direct == Set_Inc.Dir_E)
	{
		move_direct_now = Set_Chr.Dir_E;
		main_direct = Set_Chr.Dir_E;
		auxi_direct = Set_Gen.None_Move_Dire;
	}
	//若区块方向为正北
	else if (block_direct == Set_Inc.Dir_N)
	{
		move_direct_now = Set_Chr.Dir_N;
		main_direct = Set_Chr.Dir_N;
		auxi_direct = Set_Gen.None_Move_Dire;
	}
	//若区块方向为正南
	else if (block_direct == Set_Inc.Dir_S)
	{
		move_direct_now = Set_Chr.Dir_S;
		main_direct = Set_Chr.Dir_S;
		auxi_direct = Set_Gen.None_Move_Dire;
	}
	//若区块方向为西北
	else if (block_direct == Set_Inc.Dir_NW)
	{
		move_direct_now = Set_Chr.Dir_NW;
		main_direct = Set_Chr.Dir_N;
		auxi_direct = Set_Chr.Dir_W;
	}
	//若区块方向为东北
	else if (block_direct == Set_Inc.Dir_NE)
	{
		move_direct_now = Set_Chr.Dir_NE;
		main_direct = Set_Chr.Dir_N;
		auxi_direct = Set_Chr.Dir_E;
	}
	//若区块方向为西南
	else if (block_direct == Set_Inc.Dir_SW)
	{
		move_direct_now = Set_Chr.Dir_SW;
		main_direct = Set_Chr.Dir_S;
		auxi_direct = Set_Chr.Dir_W;
	}
	//若区块方向为东南
	else if (block_direct == Set_Inc.Dir_SE)
	{
		move_direct_now = Set_Chr.Dir_SE;
		main_direct = Set_Chr.Dir_S;
		auxi_direct = Set_Chr.Dir_E;
	}
}

//====移动方向转换====//
void AI::move_direct_trans(int& block_direct, const int& move_direct_now)
{
	//若移动方向为正西
	if (move_direct_now == Set_Chr.Dir_W)
	{
		block_direct = Set_Inc.Dir_W;
	}
	//若移动方向为正东
	else if (move_direct_now == Set_Chr.Dir_E)
	{
		block_direct = Set_Inc.Dir_E;
	}
	//若移动方向为正北
	else if (move_direct_now == Set_Chr.Dir_N)
	{
		block_direct = Set_Inc.Dir_N;
	}
	//若移动方向为正南
	else if (move_direct_now == Set_Chr.Dir_S)
	{
		block_direct = Set_Inc.Dir_S;
	}
	//若移动方向为西北
	else if (move_direct_now == Set_Chr.Dir_NW)
	{
		block_direct = Set_Inc.Dir_NW;
	}
	//若移动方向为东北
	else if (move_direct_now == Set_Chr.Dir_NE)
	{
		block_direct = Set_Inc.Dir_NE;
	}
	//若移动方向为西南
	else if (move_direct_now == Set_Chr.Dir_SW)
	{
		block_direct = Set_Inc.Dir_SW;
	}
	//若移动方向为东南
	else if (move_direct_now == Set_Chr.Dir_SE)
	{
		block_direct = Set_Inc.Dir_SE;
	}
	//无效方向则保持接收者原状
}

//====移动方向设置====//
void AI::move_direct_set(const int& block_direct)
{
	//移动方向存储
	int move_direct_now = Set_Gen.None_Move_Dire;
	//主方向存储
	int main_direct = Set_Gen.None_Move_Dire;
	//副方向存储
	int auxi_direct = Set_Gen.None_Move_Dire;
	//移动方向转换
	block_direct_trans(block_direct, move_direct_now, main_direct, auxi_direct);

	//修改历史方向
	move_info.history_direct = move_direct_now;
	//设置移动方向结构体
	move_direct.main = main_direct;
	move_direct.auxi = auxi_direct;
}

}