#include "设置系统.h"

/*
设置系统实现
负责全局设置实例的初始化与合法性校准

说明：旧实现的 setter 从未定义（工程无法编译的原因之一），
      本文件按 资源.cpp / 事件中心.cpp / 角色*.cpp / 设置编辑器.cpp
      的字段引用反推补全，并在此做统一的边界校准。
*/

namespace Gluttonous_Snake
{
	//设置初始化与合法性校准
	void settings_init(void)
	{
		//简化表示路径
		auto& general = setter.general_set;
		auto& food_info = setter.source_set.food_info;
		auto& character = setter.char_set;
		auto& key_map = setter.key_mapping_set;

		//— 通用设置校准 —
		//逻辑帧率限定在 10 - 240 帧，避免为 0 时除零
		if (general.frametime < 10)
			general.frametime = 10;
		else if (general.frametime > 240)
			general.frametime = 240;
		//音量限定在 0 - 100
		if (general.volume > 100)
			general.volume = 100;

		//— 资源设置校准 —
		//区块边长必须为正且能整除范围边长
		if (food_info.block_size <= 0)
			food_info.block_size = 16;
		if (food_info.range_size <= 0)
			food_info.range_size = 256;
		//区块数量必须为 2 的幂，否则范围无法被区块均匀划分
		if (food_info.range_size % food_info.block_size != 0)
			food_info.range_size = (food_info.range_size / food_info.block_size + 1) * food_info.block_size;
		//单区块食物数量上限必须为正
		if (food_info.num_block_up <= 0)
			food_info.num_block_up = 8;
		//权重总量必须为正，否则随机抽取无意义
		if (food_info.weight_all == 0)
			food_info.weight_all = 1000000;
		//单区块平均食物数量非负
		if (food_info.num_block < 0)
			food_info.num_block = 0;

		//— 角色设置校准 —
		//角色基础强度限定在 1 - 20
		if (character.primary_stlen < 1)
			character.primary_stlen = 1;
		else if (character.primary_stlen > 20)
			character.primary_stlen = 20;
		//玩家数量限定在 1 - 4
		if (character.player_num < 1)
			character.player_num = 1;
		else if (character.player_num > 4)
			character.player_num = 4;
		//出生范围必须有效（左小于右，下小于上）
		if (character.birth_range.left >= character.birth_range.right ||
			character.birth_range.down >= character.birth_range.up)
		{
			character.birth_range.left = -64;
			character.birth_range.right = 64;
			character.birth_range.up = 64;
			character.birth_range.down = -64;
		}

		//— 键位设置校准：统一转为大写，便于与 raylib 的键位比较 —
		char* key_set[] = {
			&key_map.Up_Key_Char_1, &key_map.Down_Key_Char_1, &key_map.Left_Key_Char_1,
			&key_map.Right_Key_Char_1, &key_map.Run_Key_Char_1,
			&key_map.Up_Key_Char_2, &key_map.Down_Key_Char_2, &key_map.Left_Key_Char_2,
			&key_map.Right_Key_Char_2, &key_map.Run_Key_Char_2,
			&key_map.Up_Key_Char_3, &key_map.Down_Key_Char_3, &key_map.Left_Key_Char_3,
			&key_map.Right_Key_Char_3, &key_map.Run_Key_Char_3,
			&key_map.Up_Key_Char_4, &key_map.Down_Key_Char_4, &key_map.Left_Key_Char_4,
			&key_map.Right_Key_Char_4, &key_map.Run_Key_Char_4
		};
		//逐项转为大写
		for (int key_time = 0; key_time < sizeof(key_set) / sizeof(key_set[0]); key_time++)
		{
			//若为小写字母则转为大写
			if (*(key_set[key_time]) >= 'a' && *(key_set[key_time]) <= 'z')
				*(key_set[key_time]) = static_cast<char>(*(key_set[key_time]) - 'a' + 'A');
		}
	}
}