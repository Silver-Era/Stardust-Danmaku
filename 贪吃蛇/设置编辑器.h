#ifndef THIS_SETTINGS_EDITOR_H
#define THIS_SETTINGS_EDITOR_H

#include "前置头文件包含.h"
#include "公共类型.h"
#include "设置系统.h"

/*
设置编辑器

设计来源：旧实现 设置编辑器.h / 设置编辑器.cpp
落点说明：
<1>命名空间由旧悬空 snake 统一为 Gluttonous_Snake
<2>方法命名由旧 PascalCase 改为项目统一的 snake_case
<3>设置项定义中的出生范围字段沿用引擎 Rect2i 的 left/right/up/down 命名
<4>资源设置项贴合当前 food_info 字段（分布范围边长、单区块上限、总权重）

职责：以静态状态机形式承载主菜单与各设置子页面，供主调函数与渲染器读取
*/

namespace Gluttonous_Snake
{
	//设置编辑器
	class Settings_Editor
	{
	public:
		//页面类型
		enum Page
		{
			//游戏主菜单（开始游戏、设置、退出游戏）
			PAGE_MAIN_MENU,
			//设置主菜单
			PAGE_MAIN,
			//通用设置
			PAGE_GENERAL,
			//资源设置
			PAGE_RESOURCE,
			//事件设置
			PAGE_EVENT,
			//角色设置
			PAGE_CHARACTER,
			//角色键位设置
			PAGE_KEY_MAPPING,
			//退出游戏（即时生效）
			PAGE_EXIT
		};

		//主菜单项数据（供渲染）
		struct Main_Item
		{
			//显示文字
			string label{};
			//当前是否高亮
			bool selected = false;
		};

		//子页面设置项数据（供渲染）
		struct Setting_Item
		{
			//设置项名称
			string label{};
			//当前值字符串
			string value{};
			//是否高亮（浏览模式）
			bool selected = false;
			//是否正在编辑此项
			bool editing = false;
		};

		//——————静态入口——————//
	public:
		//打开/关闭编辑器
		static void toggle(void);
		//编辑器是否激活
		static bool is_active(void);
		//每帧调用，处理输入
		static void update(void);
		//是否请求退出游戏
		static bool get_request_quit(void);
		//处理 ESC 的层级返回逻辑
		static void on_escape_pressed(void);
		//从游戏内直接打开设置界面（带"继续游戏"）
		static void open_settings_from_game(void);

		//——————数据接口（供渲染器读取）——————//
	public:
		//当前所在页面
		static Page get_current_page(void);
		//主菜单项列表
		static vector<Main_Item>& get_main_menu_items(void);
		//当前子页面设置项列表
		static const vector<Setting_Item>& get_current_setting_items(void);
		//当前页标题
		static string get_page_title(void);
		//编辑状态下的提示文字
		static string get_edit_prompt(void);

	private:
		//当前是否从游戏内直接打开设置界面（显示"继续游戏"）
		static bool from_gameplay;
		//raylib 按键码转可读字符串
		static string key_to_string(int key);

		//激活状态
		static bool active;
		//是否已构建静态定义
		static bool initialized;

		//页面状态
		static Page current_page;
		//当前高亮项索引
		static int selected_index;
		//是否正在编辑某设置项的值
		static bool editing_mode;
		//编辑提示文字
		static string edit_prompt;

		//设置主菜单项
		static vector<Main_Item> main_menu_items;
		//游戏主菜单项
		static vector<Main_Item> game_main_menu_items;
		//退出请求标记
		static bool request_quit;

		//设置项定义
		struct Setting_Def
		{
			//设置项名称
			string label{};
			//读取当前值（整数）
			function<int()> getter{};
			//修改值
			function<void(int)> setter{};
			//值类型
			enum Value_Kind
			{
				//按键值
				KEY_VALUE,
				//整数值
				INT_VALUE,
				//布尔值
				BOOL_VALUE
			};
			//当前值类型
			Value_Kind kind = INT_VALUE;
		};
		//各子页面定义
		static vector<Setting_Def> general_defs;
		static vector<Setting_Def> resource_defs;
		static vector<Setting_Def> event_defs;
		static vector<Setting_Def> character_defs;
		static vector<Setting_Def> key_mapping_defs;

		//当前子页的设置项列表（根据 defs 动态生成）
		static vector<Setting_Item> current_setting_items;

		//——————内部方法——————//
	private:
		//一次性构建全部 defs
		static void build_all_defs(void);
		//进入某页面并刷新设置项列表
		static void enter_page(Page page);
		//根据 defs 更新 value 字符串
		static void refresh_current_values(void);
		//游戏主菜单输入处理
		static void handle_main_menu_input(void);
		//设置主菜单输入处理
		static void handle_main_input(void);
		//子页面输入处理
		static void handle_sub_page_input(void);
		//确认编辑并退出编辑模式
		static void apply_edit_and_finish(void);
	};
}

#endif