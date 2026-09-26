#ifndef THIS_SETTINGS_SYSTEM_H
#define THIS_SETTINGS_SYSTEM_H

#include "公共类型.h"

/*
设置系统
统一承载"全局可变设置"与"全局常量表"

设计来源：旧实现缺失，仅能从 资源.cpp / 事件中心.cpp / 角色*.cpp / 设置编辑器.cpp
的字段引用反推。本文件按反推结果补齐，并保证与上述引用点一一对应。

组成：
<1>setter        —— 全局可变设置（由设置编辑器读写）
<2>Set_Gen       —— 通用常量
<3>Set_Soc       —— 资源（食物/尸体）压缩编码常量
<4>Set_Inc       —— 事件位段与事件类型常量
<5>Set_Chr       —— 角色与 AI 评估常量
<6>Set_Key       —— 默认键位常量
*/

namespace Gluttonous_Snake
{
	//========================================================================
	// 一、通用常量表
	//========================================================================
	struct Set_Gen_Table
	{
		//无效索引
		static constexpr int None_Use_Index = -1;
		//无效移动方向
		static constexpr int None_Move_Dire = -1;
		//零值
		static constexpr int None_Count = 0;
	};
	//通用常量表实例
	inline constexpr Set_Gen_Table Set_Gen{};

	//========================================================================
	// 二、资源压缩编码常量表
	//    单个食物/尸体以 8 位编码存储于区块内：
	//    bit 0      ：横向偏移方向
	//    bit 1 - 3  ：横向偏移强度
	//    bit 4      ：纵向偏移方向
	//    bit 5 - 7  ：纵向偏移强度
	//========================================================================
	struct Set_Soc_Table
	{
		//偏移方向——正
		static constexpr int positive = 1;
		//偏移方向——负
		static constexpr int negative = 0;

		//横向偏移方向位
		static constexpr int X_displace_direct = 0;
		//横向偏移强度起始位
		static constexpr int X_displace_stlen_begin = 1;
		//横向偏移强度结束位
		static constexpr int X_displace_stlen_end = 3;
		//纵向偏移方向位
		static constexpr int Y_displace_direct = 4;
		//纵向偏移强度起始位
		static constexpr int Y_displace_stlen_begin = 5;
		//纵向偏移强度结束位
		static constexpr int Y_displace_stlen_end = 7;

		//食物数量位段
		static constexpr int food_num_memory_begin = 0;
		static constexpr int food_num_memory_end = 7;
		//尸体数量位段
		static constexpr int corpse_num_memory_begin = 8;
		static constexpr int corpse_num_memory_end = 15;

		//区块中心与格子中心的对齐偏移
		static constexpr double align_displace = 0.5;
		//最小单侧偏移强度
		static constexpr int displace_least = 0;
		//最大单侧偏移强度（区块 16x16 时单侧可覆盖 8 格，故强度上限为 7）
		static constexpr int displace_most = 7;

		//资源类型——食物
		static constexpr uint8_t food_type = 0;
		//资源类型——尸体
		static constexpr uint8_t corpse_type = 1;
	};
	//资源压缩编码常量表实例
	inline constexpr Set_Soc_Table Set_Soc{};

	//========================================================================
	// 三、事件常量表
	//    事件位段划分（对照 事件中心.cpp 的全部 bit_set / bit_calcu 调用点）：
	//    type_begin   - type_end   ：事件类型（4 位，16 种）
	//    dire_begin   - dire_end   ：事件方向（3 位，8 向）
	//    distence_begin - distence_end ：感知距离档位（2 位）
	//    corpse_stlen_begin - corpse_stlen_end ：同方向尸体数量（4 位）
	//    others_stlen_begin - others_stlen_end ：其余实体蛇身节数（8 位）
	//    others_body_integra ：其余实体蛇身完整性（1 位）
	//    others_head_visible ：其余实体蛇头可见性（1 位）
	//    说明：旧实现 distence 为单比特，却用于承载 char_update_mode::ALERT(2)，
	//          单比特无法容纳 2，属旧实现缺陷；本实现拓宽为 2 位修正。
	//========================================================================
	struct Set_Inc_Table
	{
		//— 方向常量（8 向；复合方向连续位于低位，便于范围判断）—
		static constexpr int Dir_NW = 0;
		static constexpr int Dir_NE = 1;
		static constexpr int Dir_SW = 2;
		static constexpr int Dir_SE = 3;
		static constexpr int Dir_W = 4;
		static constexpr int Dir_E = 5;
		static constexpr int Dir_N = 6;
		static constexpr int Dir_S = 7;

		//— 方向判定直线斜率阈值（tan 67.5° / tan 22.5°）—
		static constexpr float Line_Nouth_Right_South_Left = 2.41421356f;
		static constexpr float Line_East_Up_West_Down = 0.41421356f;
		static constexpr float Line_North_Left_South_Right = -2.41421356f;
		static constexpr float Line_East_Down_West_Up = -0.41421356f;

		//— 事件类型—
		static constexpr int Eat = 0;
		static constexpr int Death = 1;
		static constexpr int Nearby_Food_Simple = 2;
		static constexpr int Nearby_Corpse_Simple = 3;
		static constexpr int Nearby_Other_Simple = 4;
		static constexpr int Nearby_Other_Detailed = 5;
		static constexpr int Nearby_Food_Detailed = 6;
		static constexpr int Nearby_Corpse_Detailed = 7;
		static constexpr int Nearby_Other_Fast_Approach = 8;
		static constexpr int Fast_Approach_Nearby_Other = 9;

		//— 位段—
		static constexpr int type_begin = 0;
		static constexpr int type_end = 3;
		static constexpr int dire_begin = 4;
		static constexpr int dire_end = 6;
		static constexpr int distence_begin = 7;
		static constexpr int distence_end = 8;
		static constexpr int corpse_stlen_begin = 9;
		static constexpr int corpse_stlen_end = 12;
		static constexpr int others_stlen_begin = 13;
		static constexpr int others_stlen_end = 20;
		static constexpr int others_body_integra = 21;
		static constexpr int others_head_visible = 22;

		//— 完整性取值—
		static constexpr int unvisible_integra = 0;
		static constexpr int visible_integra = 1;

		//— 视口分割线数量（四条四等分线在八方向上共 8 条）—
		//说明：旧实现 view_split_line_calcu 把 8 条分割线写入仅 4 个名字（相互覆盖），
		//      本实现按 0..7 依次存放，4 个 Line_* 阈值仅用于方向判定
		static constexpr int View_Split_Line_Num = 8;

		//— 视口四等分分割线存放索引（共 8 条，依次为四条边的两个四等分点）—
		static constexpr int View_Line_North_Left = 0;
		static constexpr int View_Line_North_Right = 1;
		static constexpr int View_Line_East_Up = 2;
		static constexpr int View_Line_East_Down = 3;
		static constexpr int View_Line_South_Right = 4;
		static constexpr int View_Line_South_Left = 5;
		static constexpr int View_Line_West_Down = 6;
		static constexpr int View_Line_West_Up = 7;
	};
	//事件常量表实例
	inline constexpr Set_Inc_Table Set_Inc{};

	//========================================================================
	// 四、角色常量表
	//========================================================================
	struct Set_Chr_Table
	{
		//— 方向常量（与 Set_Inc 同序，便于双向转换）—
		static constexpr int Dir_NW = 0;
		static constexpr int Dir_NE = 1;
		static constexpr int Dir_SW = 2;
		static constexpr int Dir_SE = 3;
		static constexpr int Dir_W = 4;
		static constexpr int Dir_E = 5;
		static constexpr int Dir_N = 6;
		static constexpr int Dir_S = 7;
		//可评估方向总数
		static constexpr int move_direct_num = 8;

		//— 性格倾向取值—
		static constexpr int positive = 1;
		static constexpr int negative = 0;

		//— 勇锐度分档（grit_level 取值 0 - 100）—
		//激进档起始
		static constexpr int agressive_begin = 70;
		//中庸档取值
		static constexpr int balanced = 50;
		//保守档结束
		static constexpr int defensive_end = 30;

		//— 敌人相对长度加权的危险水平增量—
		//敌方更长
		static constexpr float stlen_danger = 3.0f;
		//长度相当
		static constexpr float stlen_equal = 1.0f;
		//敌方更短
		static constexpr float stlen_safe = 0.0f;
		//敌方蛇头不可见
		static constexpr float stlen_unvisible = 2.0f;

		//— 资源/敌人的价值水平增量—
		//食物价值
		static constexpr float value_food = 4.0f;
		//尸体单体价值（同时作为"尸体聚集视为高价值"的数量阈值基数）
		static constexpr float value_corpse = 2.0f;
		//敌人危险（较长）时的负价值
		static constexpr float value_others_danger = -4.0f;
		//敌人等长时的负价值
		static constexpr float value_others_equal = -2.0f;
		//敌人较短时的正价值
		static constexpr float value_others_safe = 2.0f;

		//— 方向评估初始水平（取足够大的值，保证任何候选方向都能被选中）—
		static constexpr float go_level_less = 1.0e30f;

		//— 角色基础强度（初始蛇身节数）—
		static constexpr int primary_stlen = 4;

		//— 四叉树合并检查间隔（逻辑帧）—
		//说明：引擎层合并需显式调用，旧实现无触发点；本实现按固定节奏检查合并
		static constexpr int merge_check_interval = 60;
	};
	//角色常量表实例
	inline constexpr Set_Chr_Table Set_Chr{};

	//========================================================================
	// 五、全局可变设置（setter）
	//========================================================================

	//资源设置——食物分布信息
	struct food_info_set_t
	{
		//范围内食物总数
		int num_range = 512;
		//单区块平均食物数量
		double num_block = 1.5;
		//单区块食物数量上限（二项分布试验次数）
		int num_block_up = 8;
		//权重总量（放大二项分布概率，避免浮点权重过小）
		uint64_t weight_all = 1000000;
		//各数量档位权重表
		vector<double> weight_store{};
		//资源分布范围边长（格）
		int range_size = 256;
		//资源分布区块边长（格）
		int block_size = 16;
	};

	//资源设置
	struct source_set_t
	{
		//食物分布信息
		food_info_set_t food_info{};
	};

	//通用设置
	struct general_set_t
	{
		//逻辑帧率（帧/秒）
		uint8_t frametime = 60;
		//音量（0 - 100）
		uint8_t volume = 50;
	};

	//事件设置（预留分页，当前无独立可调项）
	struct inc_set_t
	{
		//事件分发开关
		bool is_event_enabled = true;
	};

	//角色设置
	struct char_set_t
	{
		//角色基础强度（初始蛇身节数）
		uint8_t primary_stlen = 4;
		//玩家数量
		uint8_t player_num = 1;
		//出生范围
		coord_range birth_range{ -64, 64, 64, -64 };
		//玩家编号递增计数
		uint8_t player_ID = 0;
	};

	//键位设置
	struct key_mapping_set_t
	{
		//玩家 1
		char Up_Key_Char_1 = 'W';
		char Down_Key_Char_1 = 'S';
		char Left_Key_Char_1 = 'A';
		char Right_Key_Char_1 = 'D';
		char Run_Key_Char_1 = 'J';
		//玩家 2
		char Up_Key_Char_2 = 'I';
		char Down_Key_Char_2 = 'K';
		char Left_Key_Char_2 = 'J';
		char Right_Key_Char_2 = 'L';
		char Run_Key_Char_2 = 'U';
		//玩家 3
		char Up_Key_Char_3 = 'T';
		char Down_Key_Char_3 = 'G';
		char Left_Key_Char_3 = 'F';
		char Right_Key_Char_3 = 'H';
		char Run_Key_Char_3 = 'R';
		//玩家 4
		char Up_Key_Char_4 = '8';
		char Down_Key_Char_4 = '5';
		char Left_Key_Char_4 = '4';
		char Right_Key_Char_4 = '6';
		char Run_Key_Char_4 = '7';
	};

	//全局设置总表
	struct setter_table
	{
		//通用设置
		general_set_t general_set{};
		//资源设置
		source_set_t source_set{};
		//事件设置
		inc_set_t inc_set{};
		//角色设置
		char_set_t char_set{};
		//键位设置
		key_mapping_set_t key_mapping_set{};
	};

	//全局设置实例
	inline setter_table setter{};

	//设置初始化与合法性校准
	void settings_init(void);
}

#endif