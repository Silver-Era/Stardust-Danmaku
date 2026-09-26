#ifndef THIS_SCREEN_H
#define THIS_SCREEN_H

#include "前置头文件包含.h"
#include "公共类型.h"

/*
渲染器

设计来源：旧实现 渲染器.h / 渲染器.cpp
落点说明：
<1>命名空间由旧悬空 snake 统一为 Gluttonous_Snake
<2>四叉树管理器由旧空壳模板 Qurdtree_Manager<Source> 改为业务封装 Tree_Manager
<3>食物/尸体类型常量由旧 setter.source_set.food_type 改为 Set_Soc.food_type / Set_Soc.corpse_type
   （旧字段从未定义，属缺失补齐）
<4>区块句柄由旧裸指针改为持有型句柄 tree_manager_handle，随作用域结束自动释放区块
<5>浮点坐标转整数改走 to_int，消除引擎 Point2 无跨精度隐式转换带来的旧写法依赖

职责：只读取管理器数据并绘制，完全不参与游戏逻辑
*/

namespace Gluttonous_Snake
{
	//角色管理器前向声明
	class Character_Manager;
	//四叉树管理器前向声明
	class Tree_Manager;
	//资源前向声明
	class Source;

	//渲染器
	class Screen
	{
	private:
		/*
		内部字体管理类
		封装中英文字体的加载、持有与释放，避免显存管理散落于渲染主类
		*/
		class Font_Manager
		{
		public:
			//构造函数
			Font_Manager();
			//析构函数
			~Font_Manager();

			//英文字体获取
			Font& get_ui_font(void);
			//中文字体获取
			Font& get_ui_font_cn(void);

			//中文字体外部注入
			void set_ui_font_cn(const Font& font);

			//GPU 就绪后初始化中文字体（需 OpenGL 上下文，故延迟调用）
			void init(void);

		private:
			//英文字体（raylib 默认）
			Font ui_font{};
			//中文字体（运行时加载或外部注入）
			Font ui_font_cn{};
			//标记中文字体是否由自己加载并持有，决定析构时是否释放
			bool owns_ui_font_cn = false;

			//内部自动加载中文字体：从候选字体文件加载只含必要字符的纹理图集
			Font load_default_cn_font(void);
		};

		//窗口像素宽度
		int screen_width = 2560;
		//窗口像素高度
		int screen_height = 1600;
		//世界一格对应的屏幕像素数（格子世界与屏幕像素的唯一换算桥梁）
		const int tile_size = 40;
		//右上角面板宽度
		const int ui_panel_width = 500;
		//右上角面板边距
		const int ui_panel_padding = 20;

		//raylib 2D 摄像机：决定当前屏幕上显示世界的哪一块区域
		Camera2D camera{};

		//外部管理器指针（渲染器通过它们被动接收数据）
		Character_Manager* char_mgr = nullptr;
		Tree_Manager* tree_mgr = nullptr;

		//玩家蛇头浮点坐标，用于平滑摄像机跟随
		coord_float player_head{ 0.0f, 0.0f };
		//当前帧是否成功找到玩家蛇
		bool player_found = false;
		//当前帧玩家是否处于疾跑状态
		bool player_running = false;

		//当前视口内食物缓存
		vector<coord_int> cached_foods{};
		//当前视口内尸体缓存
		vector<coord_int> cached_corpses{};
		//上一次刷新缓存的逻辑帧编号
		int last_logic_frame = -1;
		//全局动画时间，驱动全部动态视觉效果
		float global_time = 0.0f;

		//字体管理器
		Font_Manager font_manager{};

		//纹理存储
		vector<Texture2D> textures{};
		//纹理名称到索引映射
		unordered_map<string, int> texture_name_to_id{};
		//纹理资源根目录
		string texture_root = "assets/textures/";

	public:
		//构造函数
		Screen();
		//析构函数
		~Screen();

		//窗口初始化
		void init(int width, int height, const char* title);
		//管理器注入
		void set_managers(Character_Manager* char_manager, Tree_Manager* tree_manager);
		//每帧非绘图更新（摄像机跟随、逻辑帧刷新缓存）
		void update(int current_logic_frame);
		//每帧渲染
		void render(void);

		//窗口是否应当关闭
		bool should_close(void) const;
		//关闭窗口并释放资源
		void close(void);

		//中文字体外部注入
		void set_ui_font_cn(const Font& font);

		//——————纹理管理——————//
	public:
		//加载纹理（只需文件名，自动拼接根目录，失败返回 -1）
		int load_texture(const string& file_name);
		//卸载指定纹理
		void unload_texture(int id);
		//按文件名获取纹理编号（失败返回 -1）
		int get_texture_id(const string& file_name) const;
		//获取纹理引用
		Texture2D& get_texture(int id);
		//卸载全部纹理
		void unload_all_textures(void);

	private:
		//世界格子坐标 转 屏幕绘图坐标（世界 Y 向上，屏幕 Y 向下，转换时 Y 取反）
		Vector2 world_to_screen(float world_x, float world_y) const;

		//绘制顺序：背景 -> 尸体 -> 食物 -> 蛇 -> 界面
		void draw_world(void);
		//绘制动态草地背景
		void draw_background(void);
		//绘制食物
		void draw_foods(void);
		//绘制尸体
		void draw_corpses(void);
		//绘制蛇
		void draw_snakes(void);
		//绘制右上角信息面板
		void draw_ui(void);
		//绘制设置编辑器面板
		void draw_settings_panel(void);
	};
}

#endif