#include "设置编辑器.h"

/*
设置编辑器实现

设计来源：旧实现 设置编辑器.cpp
落点说明：
<1>命名空间统一 Gluttonous_Snake，方法名统一 snake_case
<2>设置项定义贴合当前 setter 字段（出生范围字段为引擎 Rect2i 的 left/right/up/down）
<3>键位设置页与主菜单页的鼠标命中矩形与渲染器的绘制布局保持一致
*/

namespace Gluttonous_Snake
{
	//====静态成员定义====//
	bool Settings_Editor::active = false;
	bool Settings_Editor::initialized = false;

	Settings_Editor::Page Settings_Editor::current_page = PAGE_MAIN;
	int Settings_Editor::selected_index = 0;
	bool Settings_Editor::editing_mode = false;
	string Settings_Editor::edit_prompt{};

	vector<Settings_Editor::Main_Item> Settings_Editor::main_menu_items{};
	vector<Settings_Editor::Setting_Item> Settings_Editor::current_setting_items{};

	vector<Settings_Editor::Setting_Def> Settings_Editor::general_defs{};
	vector<Settings_Editor::Setting_Def> Settings_Editor::resource_defs{};
	vector<Settings_Editor::Setting_Def> Settings_Editor::event_defs{};
	vector<Settings_Editor::Setting_Def> Settings_Editor::character_defs{};
	vector<Settings_Editor::Setting_Def> Settings_Editor::key_mapping_defs{};
	vector<Settings_Editor::Main_Item> Settings_Editor::game_main_menu_items{};
	bool Settings_Editor::request_quit = false;
	bool Settings_Editor::from_gameplay = false;

	//====公开接口====//

	void Settings_Editor::toggle(void)
	{
		active = !active;
		if (active)
		{
			//首次打开时构建菜单与设置项定义
			if (!initialized)
			{
				build_all_defs();
				game_main_menu_items = {
					{ "开始游戏", false },
					{ "设  置",   false },
					{ "退出游戏", false }
				};
				main_menu_items = {
					{ "通用设置",     false },
					{ "资源设置",     false },
					{ "事件设置",     false },
					{ "角色设置",     false },
					{ "角色键位设置", false },
					{ "返回主菜单",   false }
				};
				initialized = true;
			}
			//从主菜单进入
			from_gameplay = false;
			current_page = PAGE_MAIN_MENU;
			selected_index = 0;
			editing_mode = false;
			edit_prompt.clear();
		}
	}

	bool Settings_Editor::is_active(void)
	{
		return active;
	}

	bool Settings_Editor::get_request_quit(void)
	{
		return request_quit;
	}

	void Settings_Editor::update(void)
	{
		//未激活则不处理输入
		if (!active)
			return;

		if (current_page == PAGE_MAIN_MENU)
			handle_main_menu_input();
		else if (current_page == PAGE_MAIN)
			handle_main_input();
		else if (current_page >= PAGE_GENERAL && current_page <= PAGE_KEY_MAPPING)
			handle_sub_page_input();
		else if (current_page == PAGE_EXIT)
		{
			active = false;
			request_quit = true;
		}
	}

	Settings_Editor::Page Settings_Editor::get_current_page(void)
	{
		return current_page;
	}

	vector<Settings_Editor::Main_Item>& Settings_Editor::get_main_menu_items(void)
	{
		if (current_page == PAGE_MAIN_MENU)
			return game_main_menu_items;

		//动态列表：从游戏内进入时首项为"继续游戏"
		static vector<Main_Item> dynamic_main_items{};
		dynamic_main_items.clear();

		if (from_gameplay)
			dynamic_main_items.push_back({ "继续游戏", false });
		for (const auto& item : main_menu_items)
			dynamic_main_items.push_back(item);

		//标记当前选中项
		if (selected_index >= 0 && selected_index < static_cast<int>(dynamic_main_items.size()))
			dynamic_main_items[selected_index].selected = true;

		return dynamic_main_items;
	}

	const vector<Settings_Editor::Setting_Item>& Settings_Editor::get_current_setting_items(void)
	{
		return current_setting_items;
	}

	string Settings_Editor::get_page_title(void)
	{
		switch (current_page)
		{
		case PAGE_MAIN:        return "设置";
		case PAGE_GENERAL:     return "通用设置";
		case PAGE_RESOURCE:    return "资源设置";
		case PAGE_EVENT:       return "事件设置";
		case PAGE_CHARACTER:   return "角色设置";
		case PAGE_KEY_MAPPING: return "角色键位设置";
		default:               return "";
		}
	}

	string Settings_Editor::get_edit_prompt(void)
	{
		return edit_prompt;
	}

	//====内部实现====//

	void Settings_Editor::build_all_defs(void)
	{
		//局部引用，方便 lambda 捕获
		auto& general = setter.general_set;
		auto& food_info = setter.source_set.food_info;
		auto& character = setter.char_set;
		auto& key_map = setter.key_mapping_set;

		//------通用设置------
		general_defs = {
			{ "帧率",
			  [&]() -> int { return general.frametime; },
			  [&](int v) { general.frametime = static_cast<uint8_t>(std::clamp(v, 10, 240)); },
			  Setting_Def::INT_VALUE },
			{ "音量",
			  [&]() -> int { return general.volume; },
			  [&](int v) { general.volume = static_cast<uint8_t>(std::clamp(v, 0, 100)); },
			  Setting_Def::INT_VALUE },
		};

		//------资源设置------
		resource_defs = {
			{ "地图食物数",
			  [&]() -> int { return food_info.num_range; },
			  [&](int v) { food_info.num_range = v; },
			  Setting_Def::INT_VALUE },
			{ "区块食物上限",
			  [&]() -> int { return food_info.num_block_up; },
			  [&](int v) { food_info.num_block_up = v; },
			  Setting_Def::INT_VALUE },
			{ "食物总权重",
			  [&]() -> int { return static_cast<int>(food_info.weight_all); },
			  [&](int v) { food_info.weight_all = static_cast<uint64_t>(v); },
			  Setting_Def::INT_VALUE },
		};

		//------事件设置（暂无独立可调项）------
		event_defs = {};

		//------角色设置------
		character_defs = {
			{ "初始蛇长度",
			  [&]() -> int { return character.primary_stlen; },
			  [&](int v) { character.primary_stlen = static_cast<uint8_t>(std::clamp(v, 1, 20)); },
			  Setting_Def::INT_VALUE },
			{ "玩家数量",
			  [&]() -> int { return character.player_num; },
			  [&](int v) { character.player_num = static_cast<uint8_t>(std::clamp(v, 1, 4)); },
			  Setting_Def::INT_VALUE },
			{ "出生左边界",
			  [&]() -> int { return static_cast<int>(character.birth_range.left); },
			  [&](int v) { character.birth_range.left = v; },
			  Setting_Def::INT_VALUE },
			{ "出生右边界",
			  [&]() -> int { return static_cast<int>(character.birth_range.right); },
			  [&](int v) { character.birth_range.right = v; },
			  Setting_Def::INT_VALUE },
			{ "出生下边界",
			  [&]() -> int { return static_cast<int>(character.birth_range.down); },
			  [&](int v) { character.birth_range.down = v; },
			  Setting_Def::INT_VALUE },
			{ "出生上边界",
			  [&]() -> int { return static_cast<int>(character.birth_range.up); },
			  [&](int v) { character.birth_range.up = v; },
			  Setting_Def::INT_VALUE },
		};

		//------角色键位设置（4 名玩家各 5 键）------
		key_mapping_defs = {
			//P1
			{ "P1 上移", [&]() -> int { return static_cast<uint8_t>(key_map.Up_Key_Char_1); },
			  [&](int v) { key_map.Up_Key_Char_1 = static_cast<char>(v); }, Setting_Def::KEY_VALUE },
			{ "P1 下移", [&]() -> int { return static_cast<uint8_t>(key_map.Down_Key_Char_1); },
			  [&](int v) { key_map.Down_Key_Char_1 = static_cast<char>(v); }, Setting_Def::KEY_VALUE },
			{ "P1 左移", [&]() -> int { return static_cast<uint8_t>(key_map.Left_Key_Char_1); },
			  [&](int v) { key_map.Left_Key_Char_1 = static_cast<char>(v); }, Setting_Def::KEY_VALUE },
			{ "P1 右移", [&]() -> int { return static_cast<uint8_t>(key_map.Right_Key_Char_1); },
			  [&](int v) { key_map.Right_Key_Char_1 = static_cast<char>(v); }, Setting_Def::KEY_VALUE },
			{ "P1 疾跑", [&]() -> int { return static_cast<uint8_t>(key_map.Run_Key_Char_1); },
			  [&](int v) { key_map.Run_Key_Char_1 = static_cast<char>(v); }, Setting_Def::KEY_VALUE },
			//P2
			{ "P2 上移", [&]() -> int { return static_cast<uint8_t>(key_map.Up_Key_Char_2); },
			  [&](int v) { key_map.Up_Key_Char_2 = static_cast<char>(v); }, Setting_Def::KEY_VALUE },
			{ "P2 下移", [&]() -> int { return static_cast<uint8_t>(key_map.Down_Key_Char_2); },
			  [&](int v) { key_map.Down_Key_Char_2 = static_cast<char>(v); }, Setting_Def::KEY_VALUE },
			{ "P2 左移", [&]() -> int { return static_cast<uint8_t>(key_map.Left_Key_Char_2); },
			  [&](int v) { key_map.Left_Key_Char_2 = static_cast<char>(v); }, Setting_Def::KEY_VALUE },
			{ "P2 右移", [&]() -> int { return static_cast<uint8_t>(key_map.Right_Key_Char_2); },
			  [&](int v) { key_map.Right_Key_Char_2 = static_cast<char>(v); }, Setting_Def::KEY_VALUE },
			{ "P2 疾跑", [&]() -> int { return static_cast<uint8_t>(key_map.Run_Key_Char_2); },
			  [&](int v) { key_map.Run_Key_Char_2 = static_cast<char>(v); }, Setting_Def::KEY_VALUE },
			//P3
			{ "P3 上移", [&]() -> int { return static_cast<uint8_t>(key_map.Up_Key_Char_3); },
			  [&](int v) { key_map.Up_Key_Char_3 = static_cast<char>(v); }, Setting_Def::KEY_VALUE },
			{ "P3 下移", [&]() -> int { return static_cast<uint8_t>(key_map.Down_Key_Char_3); },
			  [&](int v) { key_map.Down_Key_Char_3 = static_cast<char>(v); }, Setting_Def::KEY_VALUE },
			{ "P3 左移", [&]() -> int { return static_cast<uint8_t>(key_map.Left_Key_Char_3); },
			  [&](int v) { key_map.Left_Key_Char_3 = static_cast<char>(v); }, Setting_Def::KEY_VALUE },
			{ "P3 右移", [&]() -> int { return static_cast<uint8_t>(key_map.Right_Key_Char_3); },
			  [&](int v) { key_map.Right_Key_Char_3 = static_cast<char>(v); }, Setting_Def::KEY_VALUE },
			{ "P3 疾跑", [&]() -> int { return static_cast<uint8_t>(key_map.Run_Key_Char_3); },
			  [&](int v) { key_map.Run_Key_Char_3 = static_cast<char>(v); }, Setting_Def::KEY_VALUE },
			//P4
			{ "P4 上移", [&]() -> int { return static_cast<uint8_t>(key_map.Up_Key_Char_4); },
			  [&](int v) { key_map.Up_Key_Char_4 = static_cast<char>(v); }, Setting_Def::KEY_VALUE },
			{ "P4 下移", [&]() -> int { return static_cast<uint8_t>(key_map.Down_Key_Char_4); },
			  [&](int v) { key_map.Down_Key_Char_4 = static_cast<char>(v); }, Setting_Def::KEY_VALUE },
			{ "P4 左移", [&]() -> int { return static_cast<uint8_t>(key_map.Left_Key_Char_4); },
			  [&](int v) { key_map.Left_Key_Char_4 = static_cast<char>(v); }, Setting_Def::KEY_VALUE },
			{ "P4 右移", [&]() -> int { return static_cast<uint8_t>(key_map.Right_Key_Char_4); },
			  [&](int v) { key_map.Right_Key_Char_4 = static_cast<char>(v); }, Setting_Def::KEY_VALUE },
			{ "P4 疾跑", [&]() -> int { return static_cast<uint8_t>(key_map.Run_Key_Char_4); },
			  [&](int v) { key_map.Run_Key_Char_4 = static_cast<char>(v); }, Setting_Def::KEY_VALUE },
		};
	}

	void Settings_Editor::enter_page(Page page)
	{
		current_page = page;
		selected_index = 0;
		editing_mode = false;
		edit_prompt.clear();

		//按页取定义表
		const vector<Setting_Def>* defs = nullptr;
		switch (page)
		{
		case PAGE_GENERAL:     defs = &general_defs; break;
		case PAGE_RESOURCE:    defs = &resource_defs; break;
		case PAGE_EVENT:       defs = &event_defs; break;
		case PAGE_CHARACTER:   defs = &character_defs; break;
		case PAGE_KEY_MAPPING: defs = &key_mapping_defs; break;
		default: break;
		}

		//生成设置项列表
		current_setting_items.clear();
		if (defs)
		{
			for (size_t i = 0; i < defs->size(); ++i)
			{
				const auto& d = (*defs)[i];
				Setting_Item item{};
				item.label = d.label;
				if (d.kind == Setting_Def::KEY_VALUE)
					item.value = key_to_string(d.getter());
				else
					item.value = std::to_string(d.getter());
				current_setting_items.push_back(item);
			}
		}

		//默认选中首项
		if (!current_setting_items.empty())
			current_setting_items[0].selected = true;
	}

	void Settings_Editor::refresh_current_values(void)
	{
		//按页取定义表
		const vector<Setting_Def>* defs = nullptr;
		switch (current_page)
		{
		case PAGE_GENERAL:     defs = &general_defs; break;
		case PAGE_RESOURCE:    defs = &resource_defs; break;
		case PAGE_EVENT:       defs = &event_defs; break;
		case PAGE_CHARACTER:   defs = &character_defs; break;
		case PAGE_KEY_MAPPING: defs = &key_mapping_defs; break;
		default: return;
		}

		if (defs && defs->size() == current_setting_items.size())
		{
			for (size_t i = 0; i < defs->size(); ++i)
			{
				const auto& d = (*defs)[i];
				if (d.kind == Setting_Def::KEY_VALUE)
					current_setting_items[i].value = key_to_string(d.getter());
				else
					current_setting_items[i].value = std::to_string(d.getter());
			}
		}
	}

	//====输入处理====//

	void Settings_Editor::open_settings_from_game(void)
	{
		active = true;
		from_gameplay = true;
		//直接从设置主菜单进入
		current_page = PAGE_MAIN;
		selected_index = 0;
		editing_mode = false;
		edit_prompt.clear();

		//确保菜单已构建
		if (!initialized)
		{
			build_all_defs();
			game_main_menu_items = {
				{ "开始游戏", false },
				{ "设  置",   false },
				{ "退出游戏", false }
			};
			main_menu_items = {
				{ "通用设置",     false },
				{ "资源设置",     false },
				{ "事件设置",     false },
				{ "角色设置",     false },
				{ "角色键位设置", false },
				{ "返回主菜单",   false }
			};
			initialized = true;
		}
	}

	void Settings_Editor::handle_main_menu_input(void)
	{
		const int count = static_cast<int>(game_main_menu_items.size());

		//刷新高亮
		for (int i = 0; i < count; ++i)
			game_main_menu_items[i].selected = (i == selected_index);

		//上下移动
		if (IsKeyPressed(KEY_DOWN) || IsKeyPressed(KEY_S))
			selected_index = (selected_index + 1) % count;
		if (IsKeyPressed(KEY_UP) || IsKeyPressed(KEY_W))
			selected_index = (selected_index - 1 + count) % count;

		//鼠标点击
		if (IsMouseButtonPressed(MOUSE_BUTTON_LEFT))
		{
			Vector2 mouse = GetMousePosition();
			int scr_w = GetScreenWidth();
			int scr_h = GetScreenHeight();
			int start_y = scr_h / 2 - 60;
			int item_h = 70;
			for (int i = 0; i < count; ++i)
			{
				Rectangle rec = { static_cast<float>(scr_w) / 2.0f - 150,
					static_cast<float>(start_y + i * item_h), 300, static_cast<float>(item_h) };
				if (CheckCollisionPointRec(mouse, rec))
				{
					selected_index = i;
					if (i == 0)
						active = false;
					else if (i == 1)
						enter_page(PAGE_MAIN);
					else if (i == 2)
					{
						active = false;
						request_quit = true;
					}
					return;
				}
			}
		}

		//回车确认
		if (IsKeyPressed(KEY_ENTER))
		{
			if (selected_index == 0)
				active = false;
			else if (selected_index == 1)
				enter_page(PAGE_MAIN);
			else if (selected_index == 2)
			{
				active = false;
				request_quit = true;
			}
		}
	}

	void Settings_Editor::handle_main_input(void)
	{
		//获取动态列表
		auto& current_items = get_main_menu_items();
		const int count = static_cast<int>(current_items.size());

		//刷新高亮
		for (int i = 0; i < count; ++i)
			current_items[i].selected = false;
		if (selected_index >= 0 && selected_index < count)
			current_items[selected_index].selected = true;

		//上下移动
		if (IsKeyPressed(KEY_DOWN) || IsKeyPressed(KEY_S))
			selected_index = (selected_index + 1) % count;
		if (IsKeyPressed(KEY_UP) || IsKeyPressed(KEY_W))
			selected_index = (selected_index - 1 + count) % count;

		//从游戏内进入时，索引需偏移一位
		int offset = from_gameplay ? 1 : 0;

		//鼠标点击
		if (IsMouseButtonPressed(MOUSE_BUTTON_LEFT))
		{
			Vector2 mouse = GetMousePosition();
			int scr_w = GetScreenWidth();
			int start_y = 160;
			int item_h = 60;
			for (int i = 0; i < count; ++i)
			{
				Rectangle rec = { static_cast<float>(scr_w) / 2.0f - 200,
					static_cast<float>(start_y + i * item_h), 400, static_cast<float>(item_h) };
				if (CheckCollisionPointRec(mouse, rec))
				{
					selected_index = i;
					//"继续游戏"直接关闭编辑器
					if (from_gameplay && i == 0)
					{
						active = false;
						return;
					}
					switch (i - offset)
					{
					case 0: enter_page(PAGE_GENERAL); break;
					case 1: enter_page(PAGE_RESOURCE); break;
					case 2: enter_page(PAGE_EVENT); break;
					case 3: enter_page(PAGE_CHARACTER); break;
					case 4: enter_page(PAGE_KEY_MAPPING); break;
					case 5: current_page = PAGE_MAIN_MENU; selected_index = 0; break;
					}
					return;
				}
			}
		}

		//回车确认
		if (IsKeyPressed(KEY_ENTER))
		{
			if (from_gameplay && selected_index == 0)
			{
				active = false;
				return;
			}
			switch (selected_index - offset)
			{
			case 0: enter_page(PAGE_GENERAL); break;
			case 1: enter_page(PAGE_RESOURCE); break;
			case 2: enter_page(PAGE_EVENT); break;
			case 3: enter_page(PAGE_CHARACTER); break;
			case 4: enter_page(PAGE_KEY_MAPPING); break;
			case 5: current_page = PAGE_MAIN_MENU; selected_index = 0; break;
			}
		}
	}

	void Settings_Editor::handle_sub_page_input(void)
	{
		const int count = static_cast<int>(current_setting_items.size());

		//空页面：回车或 ESC 返回
		if (count == 0)
		{
			if (IsKeyPressed(KEY_ENTER) || IsKeyPressed(KEY_ESCAPE))
			{
				current_page = PAGE_MAIN;
				selected_index = 0;
			}
			return;
		}

		//====浏览模式====//
		if (!editing_mode)
		{
			//刷新高亮
			for (auto& item : current_setting_items)
				item.selected = false;
			if (selected_index >= 0 && selected_index < count)
				current_setting_items[selected_index].selected = true;

			//键位页按网格四向移动
			if (current_page == PAGE_KEY_MAPPING)
			{
				int row = selected_index % 5;
				int col = selected_index / 5;
				if (IsKeyPressed(KEY_DOWN) || IsKeyPressed(KEY_S))
					row = (row + 1) % 5;
				if (IsKeyPressed(KEY_UP) || IsKeyPressed(KEY_W))
					row = (row - 1 + 5) % 5;
				if (IsKeyPressed(KEY_RIGHT) || IsKeyPressed(KEY_D))
					col = (col + 1) % 4;
				if (IsKeyPressed(KEY_LEFT) || IsKeyPressed(KEY_A))
					col = (col - 1 + 4) % 4;
				selected_index = col * 5 + row;
			}
			//其余页单列上下移动
			else
			{
				if (IsKeyPressed(KEY_DOWN) || IsKeyPressed(KEY_S))
					selected_index = (selected_index + 1) % count;
				if (IsKeyPressed(KEY_UP) || IsKeyPressed(KEY_W))
					selected_index = (selected_index - 1 + count) % count;
			}

			//鼠标左键点击：选中并进入编辑
			if (IsMouseButtonPressed(MOUSE_BUTTON_LEFT))
			{
				Vector2 mouse = GetMousePosition();
				int scr_w = GetScreenWidth();
				int scr_h = GetScreenHeight();

				if (current_page == PAGE_KEY_MAPPING)
				{
					const int player_count = 4;
					const int keys_per_player = 5;
					int col_width = 200;
					int gap = 40;
					int total_width = player_count * col_width + (player_count - 1) * gap;
					int start_x = (scr_w - total_width) / 2;
					int start_y = 250;
					for (int i = 0; i < count; ++i)
					{
						int col = i / keys_per_player;
						int row = i % keys_per_player;
						int x = start_x + col * (col_width + gap);
						int y = start_y + 60 + row * 80;
						Rectangle rec = { static_cast<float>(x), static_cast<float>(y),
							static_cast<float>(col_width), 80.0f };
						if (CheckCollisionPointRec(mouse, rec))
						{
							selected_index = i;
							editing_mode = true;
							current_setting_items[selected_index].editing = true;
							edit_prompt = "按下新按键...";
							return;
						}
					}
				}
				else
				{
					int start_y = 250;
					int item_h = 80;
					for (int i = 0; i < count; ++i)
					{
						Rectangle rec = { static_cast<float>(scr_w) / 2.0f - 250,
							static_cast<float>(start_y + i * item_h), 500, static_cast<float>(item_h) };
						if (CheckCollisionPointRec(mouse, rec))
						{
							selected_index = i;
							editing_mode = true;
							current_setting_items[selected_index].editing = true;
							edit_prompt = (current_page == PAGE_KEY_MAPPING)
								? "按下新按键..." : "← → 或 A D 调整数值，Enter 确认";
							return;
						}
					}
				}
			}

			//回车进入编辑
			if (IsKeyPressed(KEY_ENTER))
			{
				editing_mode = true;
				current_setting_items[selected_index].editing = true;
				edit_prompt = (current_page == PAGE_KEY_MAPPING)
					? "按下新按键..." : "← → 或 A D 调整数值，Enter 确认";
			}
			return;
		}

		//====编辑模式====//
		for (int i = 0; i < count; ++i)
			current_setting_items[i].editing = (i == selected_index);

		if (selected_index < 0 || selected_index >= count)
		{
			editing_mode = false;
			edit_prompt.clear();
			return;
		}

		//按页取定义表
		vector<Setting_Def>* defs = nullptr;
		switch (current_page)
		{
		case PAGE_GENERAL:     defs = &general_defs; break;
		case PAGE_RESOURCE:    defs = &resource_defs; break;
		case PAGE_EVENT:       defs = &event_defs; break;
		case PAGE_CHARACTER:   defs = &character_defs; break;
		case PAGE_KEY_MAPPING: defs = &key_mapping_defs; break;
		default: return;
		}

		if (!defs || selected_index >= static_cast<int>(defs->size()))
		{
			editing_mode = false;
			edit_prompt.clear();
			return;
		}

		Setting_Def& def = (*defs)[selected_index];

		//按键值：捕获下一个按键
		if (def.kind == Setting_Def::KEY_VALUE)
		{
			int key = GetKeyPressed();
			if (key != 0)
			{
				def.setter(key);
				current_setting_items[selected_index].value = key_to_string(key);
				apply_edit_and_finish();
			}
		}
		//整数值：左右调整，回车确认
		else if (def.kind == Setting_Def::INT_VALUE)
		{
			int val = def.getter();
			bool changed = false;

			if (IsKeyPressed(KEY_RIGHT) || IsKeyPressed(KEY_D))
			{
				def.setter(val + 1);
				changed = true;
			}
			if (IsKeyPressed(KEY_LEFT) || IsKeyPressed(KEY_A))
			{
				def.setter(val - 1);
				changed = true;
			}

			if (changed)
				current_setting_items[selected_index].value = std::to_string(def.getter());

			if (IsKeyPressed(KEY_ENTER))
				apply_edit_and_finish();
		}
		//布尔值：任意方向键或回车切换
		else if (def.kind == Setting_Def::BOOL_VALUE)
		{
			if (IsKeyPressed(KEY_ENTER) || IsKeyPressed(KEY_RIGHT) || IsKeyPressed(KEY_LEFT) ||
				IsKeyPressed(KEY_D) || IsKeyPressed(KEY_A))
			{
				int val = def.getter();
				def.setter(val == 0 ? 1 : 0);
				current_setting_items[selected_index].value = std::to_string(def.getter());
				apply_edit_and_finish();
			}
		}
	}

	void Settings_Editor::apply_edit_and_finish(void)
	{
		if (selected_index < static_cast<int>(current_setting_items.size()))
			current_setting_items[selected_index].editing = false;
		editing_mode = false;
		edit_prompt.clear();
	}

	string Settings_Editor::key_to_string(int key)
	{
		//可打印 ASCII 直接返回字符
		if (key >= 32 && key <= 126)
			return string(1, static_cast<char>(key));

		switch (key)
		{
		case KEY_SPACE:     return "Space";
		case KEY_ESCAPE:    return "Esc";
		case KEY_ENTER:     return "Enter";
		case KEY_TAB:       return "Tab";
		case KEY_BACKSPACE: return "Backspace";
		case KEY_LEFT:      return "←";
		case KEY_RIGHT:     return "→";
		case KEY_UP:        return "↑";
		case KEY_DOWN:      return "↓";
		default:            return "Key" + std::to_string(key);
		}
	}

	void Settings_Editor::on_escape_pressed(void)
	{
		if (!active)
			return;

		//编辑中则先取消编辑
		if (editing_mode)
		{
			apply_edit_and_finish();
			return;
		}

		switch (current_page)
		{
		case PAGE_MAIN_MENU:
			//游戏主菜单按 ESC 关闭编辑器
			active = false;
			break;
		case PAGE_MAIN:
			//设置主菜单返回游戏主菜单
			current_page = PAGE_MAIN_MENU;
			selected_index = 0;
			break;
		case PAGE_GENERAL:
		case PAGE_RESOURCE:
		case PAGE_EVENT:
		case PAGE_CHARACTER:
		case PAGE_KEY_MAPPING:
			//任意子页面返回设置主菜单
			current_page = PAGE_MAIN;
			selected_index = 0;
			break;
		default:
			break;
		}
	}
}