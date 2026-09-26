#include "渲染器.h"
#include "设置系统.h"
#include "角色管理器.h"
#include "四叉树管理器.h"
#include "资源.h"
#include "角色.h"
#include "设置编辑器.h"

/*
渲染器实现

设计来源：旧实现 渲染器.cpp
落点说明：
<1>全部类型与函数名改用项目统一命名（类 PascalCase、成员与函数 snake_case）
<2>区块查询结果由持有型句柄 vector<tree_manager_handle<Source>> 承载，
   作用域结束自动释放区块，消除旧实现句柄泄漏
<3>食物/尸体类型常量改取 Set_Soc，中国象棋式硬编码字段名不再出现
*/

namespace Gluttonous_Snake
{
	//====工具函数：独立于类的纯数学计算====//

	//线性插值，t ∈ [0,1]
	static float lerp(float a, float b, float t)
	{
		return a + (b - a) * t;
	}

	//二维向量线性插值
	static Vector2 vector2_lerp(Vector2 a, Vector2 b, float t)
	{
		return { lerp(a.x, b.x, t), lerp(a.y, b.y, t) };
	}

	//颜色四通道线性插值
	static Color color_lerp(Color a, Color b, float t)
	{
		return {
			static_cast<unsigned char>(lerp(a.r, b.r, t)),
			static_cast<unsigned char>(lerp(a.g, b.g, t)),
			static_cast<unsigned char>(lerp(a.b, b.b, t)),
			static_cast<unsigned char>(lerp(a.a, b.a, t))
		};
	}

	//====字体管理器实现====//

	Screen::Font_Manager::Font_Manager()
	{
		//加载 raylib 自带英文字体（无需 GPU）
		ui_font = GetFontDefault();
		//中文字体推迟到 init() 中加载，因为需要 GPU 上下文
		owns_ui_font_cn = false;
	}

	Screen::Font_Manager::~Font_Manager()
	{
		//仅当字体由自己加载且纹理有效时才释放显存
		if (owns_ui_font_cn && ui_font_cn.texture.id != 0)
			UnloadFont(ui_font_cn);
	}

	void Screen::Font_Manager::init(void)
	{
		//已初始化过则不再加载
		if (owns_ui_font_cn)
			return;

		ui_font_cn = load_default_cn_font();
		owns_ui_font_cn = true;
		TraceLog(LOG_INFO, "[Font_Manager] 中文字体初始化完成");
	}

	Font& Screen::Font_Manager::get_ui_font(void)
	{
		return ui_font;
	}

	Font& Screen::Font_Manager::get_ui_font_cn(void)
	{
		return ui_font_cn;
	}

	void Screen::Font_Manager::set_ui_font_cn(const Font& font)
	{
		//先释放自己持有的旧字体
		if (owns_ui_font_cn && ui_font_cn.texture.id != 0)
		{
			UnloadFont(ui_font_cn);
			owns_ui_font_cn = false;
		}
		ui_font_cn = font;
	}

	//内部自动加载中文字体
	//核心流程：收集必要码点 -> 找第一个存在的候选字体 -> 只加载这些码点 -> 设置双线性过滤
	Font Screen::Font_Manager::load_default_cn_font(void)
	{
		//码点集合
		vector<int> codepoints{};

		//1 基本拉丁字符集 U+0020 - U+007E
		for (int cp = 0x0020; cp <= 0x007E; ++cp)
			codepoints.push_back(cp);

		//2 常用标点 U+2000 - U+206F
		for (int cp = 0x2000; cp <= 0x206F; ++cp)
			codepoints.push_back(cp);

		//3 CJK 符号与标点 U+3000 - U+303F
		for (int cp = 0x3000; cp <= 0x303F; ++cp)
			codepoints.push_back(cp);

		//4 从外部文件加载 GB2312 一级汉字
		const wchar_t* filename = L"assets/character/char_set/汉字一级字.txt";
		ifstream file(filename, ios::binary);
		if (!file.is_open())
		{
			TraceLog(LOG_WARNING, "[Font_Manager] 无法打开汉字一级字文件，使用回退字符集");
			//回退码点：蛇 监 控 器 分 数 长 度 坐 标 帧 率 人 工 智 能
			static const int fallback_codepoints[] = {
				0x86C7, 0x76D1, 0x63A7, 0x5668, 0x5206, 0x6570, 0x957F, 0x5EA6,
				0x5750, 0x6807, 0x5E27, 0x7387, 0x4EBA, 0x5DE5, 0x667A, 0x80FD
			};
			for (int cp : fallback_codepoints)
				codepoints.push_back(cp);
		}
		else
		{
			//读取整份文件
			string content((istreambuf_iterator<char>(file)), istreambuf_iterator<char>());
			file.close();

			//按 UTF-8 手工解析出唯一码点
			set<int> unique_codepoints{};
			for (size_t i = 0; i < content.size();)
			{
				int cp = 0;
				unsigned char c = content[i];

				if (c < 0x80)
				{
					cp = c;
					++i;
				}
				else if ((c & 0xE0) == 0xC0 && i + 1 < content.size())
				{
					cp = ((c & 0x1F) << 6) | (content[i + 1] & 0x3F);
					i += 2;
				}
				else if ((c & 0xF0) == 0xE0 && i + 2 < content.size())
				{
					cp = ((c & 0x0F) << 12) | ((content[i + 1] & 0x3F) << 6) | (content[i + 2] & 0x3F);
					i += 3;
				}
				else if ((c & 0xF8) == 0xF0 && i + 3 < content.size())
				{
					cp = ((c & 0x07) << 18) | ((content[i + 1] & 0x3F) << 12) |
						((content[i + 2] & 0x3F) << 6) | (content[i + 3] & 0x3F);
					i += 4;
				}
				else
				{
					++i;
					continue;
				}

				if (cp > 0)
					unique_codepoints.insert(cp);
			}

			for (int cp : unique_codepoints)
				codepoints.push_back(cp);
		}

		//5 箭头符号 U+2190 - U+21FF
		for (int cp = 0x2190; cp <= 0x21FF; ++cp)
			codepoints.push_back(cp);

		//6 杂项符号 U+2600 - U+26FF
		for (int cp = 0x2600; cp <= 0x26FF; ++cp)
			codepoints.push_back(cp);

		//7 全角字母数字 U+FF00 - U+FFEF
		for (int cp = 0xFF00; cp <= 0xFFEF; ++cp)
			codepoints.push_back(cp);

		//候选字体列表
		const vector<const char*> candidate_fonts = {
			"assets/character/font/Wendao_Surf.ttf",
			"assets/character/font/liter_stream.ttf",
			"assets/character/font/Flying_Dragon_Tianxiao.ttf"
		};
		//加载字号
		const int font_size = 36;

		for (size_t i = 0; i < candidate_fonts.size(); ++i)
		{
			const char* path = candidate_fonts[i];
			//字体文件不存在则跳过
			if (!FileExists(path))
			{
				TraceLog(LOG_WARNING, "[Font_Manager] 字体文件不存在，跳过: %s", path);
				continue;
			}

			TraceLog(LOG_INFO, "[Font_Manager] 正在加载字体：%s", path);
			Font font = LoadFontEx(path, font_size, codepoints.data(), static_cast<int>(codepoints.size()));

			//加载成功则设置双线性过滤并返回
			if (font.texture.id != 0)
			{
				SetTextureFilter(font.texture, TEXTURE_FILTER_BILINEAR);
				TraceLog(LOG_INFO, "[Font_Manager] 字体加载成功，纹理ID: %d", font.texture.id);
				return font;
			}
		}

		TraceLog(LOG_WARNING, "[Font_Manager] 全部候选字体加载失败，回退 raylib 默认字体");
		return GetFontDefault();
	}

	//====渲染器实现====//

	Screen::Screen()
	{
		//摄像机初始状态：世界原点位于屏幕中心，无旋转，无缩放
		camera.target = { 0.0f, 0.0f };
		camera.offset = { static_cast<float>(screen_width) / 2.0f, static_cast<float>(screen_height) / 2.0f };
		camera.rotation = 0.0f;
		camera.zoom = 1.0f;
	}

	Screen::~Screen()
	{
		close();
	}

	void Screen::init(int width, int height, const char* title)
	{
		screen_width = width;
		screen_height = height;
		camera.offset = { static_cast<float>(screen_width) / 2.0f, static_cast<float>(screen_height) / 2.0f };

		//设置窗口标志：无边框、4 倍多重采样抗锯齿、垂直同步
		SetConfigFlags(FLAG_WINDOW_UNDECORATED | FLAG_MSAA_4X_HINT | FLAG_VSYNC_HINT);
		InitWindow(screen_width, screen_height, title);
		//目标帧率与逻辑帧率保持一致
		SetTargetFPS(setter.general_set.frametime);
		//禁用 ESC 退出，由主调函数控制窗口关闭
		SetExitKey(0);

		//GPU 上下文已就绪，加载中文字体
		font_manager.init();
	}

	void Screen::set_managers(Character_Manager* char_manager, Tree_Manager* tree_manager)
	{
		char_mgr = char_manager;
		tree_mgr = tree_manager;
	}

	void Screen::set_ui_font_cn(const Font& font)
	{
		font_manager.set_ui_font_cn(font);
	}

	//世界格子坐标 转 屏幕像素坐标
	Vector2 Screen::world_to_screen(float world_x, float world_y) const
	{
		//世界坐标系 Y 轴向上，屏幕坐标系 Y 轴向下，故 Y 取反
		return { world_x * static_cast<float>(tile_size), -world_y * static_cast<float>(tile_size) };
	}

	//====主循环更新====//
	void Screen::update(int current_logic_frame)
	{
		//动画时间累加
		global_time += GetFrameTime();

		//第一步：寻找玩家蛇头坐标
		player_found = false;
		player_running = false;
		if (char_mgr)
		{
			const vector<char_group_info>& all_groups = char_mgr->char_transmit();
			for (const auto& group : all_groups)
			{
				for (const auto& info : group.group)
				{
					//命中玩家则记录蛇头坐标与疾跑状态
					if (info.type == TYPE_PLAYER)
					{
						info.entity->coord_transmit_head(player_head);
						player_running = info.entity->is_char_run();
						player_found = true;
						break;
					}
				}
				if (player_found)
					break;
			}
		}

		//第二步：平滑摄像机跟随
		if (player_found)
		{
			Vector2 target_screen = world_to_screen(player_head.X, player_head.Y);
			//线性插值产生惯性效果
			camera.target = vector2_lerp(camera.target, target_screen, 0.1f);
		}

		//第三步：仅在新逻辑帧刷新食物/尸体缓存
		if (current_logic_frame != last_logic_frame && tree_mgr && player_found)
		{
			last_logic_frame = current_logic_frame;

			//获取玩家粗略视口范围
			coord_range view_range{};
			if (char_mgr)
			{
				const auto& groups = char_mgr->char_transmit();
				for (const auto& group : groups)
				{
					bool found = false;
					for (const auto& info : group.group)
					{
						if (info.type == TYPE_PLAYER)
						{
							info.entity->viewport_transmit_corase(view_range);
							found = true;
							break;
						}
					}
					if (found)
						break;
				}
			}

			//清空旧的缓存
			cached_foods.clear();
			cached_corpses.clear();

			//查询可视范围内的全部区块（句柄持有所有权，作用域结束自动释放）
			vector<tree_manager_handle<Source>> blocks{};
			tree_mgr->block_info_seek(blocks, view_range);

			for (auto& block : blocks)
			{
				//引擎在个别分支可能写入空指针，需跳过
				if (block.ptr_data == nullptr)
					continue;

				//提取区块内位于可视范围的食物
				vector<coord_int> foods{};
				Source::coord_transmit_part(Set_Soc.food_type, foods, block.ptr_data, view_range);
				for (const auto& f : foods)
					cached_foods.push_back(f);

				//提取区块内位于可视范围的尸体
				vector<coord_int> corpses{};
				Source::coord_transmit_part(Set_Soc.corpse_type, corpses, block.ptr_data, view_range);
				for (const auto& c : corpses)
					cached_corpses.push_back(c);
			}
		}
	}

	//====渲染主循环====//
	void Screen::render(void)
	{
		BeginDrawing();
		ClearBackground(Color{ 15, 18, 25, 255 });

		//在摄像机空间内绘制世界元素
		BeginMode2D(camera);
		draw_world();
		EndMode2D();

		//在屏幕空间绘制界面
		draw_ui();

		//设置编辑器激活时叠加其面板
		if (Settings_Editor::is_active())
			draw_settings_panel();

		EndDrawing();
	}

	bool Screen::should_close(void) const
	{
		return WindowShouldClose();
	}

	void Screen::close(void)
	{
		//先释放全部纹理
		unload_all_textures();
		if (IsWindowReady())
			CloseWindow();
	}

	//====世界绘制====//

	void Screen::draw_world(void)
	{
		//绘制顺序：草地 -> 尸体 -> 食物 -> 蛇，保证遮挡关系
		draw_background();
		draw_corpses();
		draw_foods();
		draw_snakes();
	}

	void Screen::draw_background(void)
	{
		//通过摄像机反算屏幕四角的世界坐标
		Vector2 top_left = GetScreenToWorld2D({ 0, 0 }, camera);
		Vector2 top_right = GetScreenToWorld2D({ static_cast<float>(screen_width), 0 }, camera);
		Vector2 bottom_left = GetScreenToWorld2D({ 0, static_cast<float>(screen_height) }, camera);
		Vector2 bottom_right = GetScreenToWorld2D({ static_cast<float>(screen_width), static_cast<float>(screen_height) }, camera);

		//世界坐标包围盒
		float min_wx = fminf(top_left.x, fminf(top_right.x, fminf(bottom_left.x, bottom_right.x)));
		float max_wx = fmaxf(top_left.x, fmaxf(top_right.x, fmaxf(bottom_left.x, bottom_right.x)));
		float min_wy = fminf(top_left.y, fminf(top_right.y, fminf(bottom_left.y, bottom_right.y)));
		float max_wy = fmaxf(top_left.y, fmaxf(top_right.y, fmaxf(bottom_left.y, bottom_right.y)));

		//转为格子索引，向外扩展两圈防止边缘空白
		float tile = static_cast<float>(tile_size);
		int min_gx = static_cast<int>(floorf(min_wx / tile)) - 2;
		int max_gx = static_cast<int>(ceilf(max_wx / tile)) + 2;
		int min_gy = static_cast<int>(floorf(-max_wy / tile)) - 2;
		int max_gy = static_cast<int>(ceilf(-min_wy / tile)) + 2;

		float world_x = static_cast<float>(min_gx) * tile;
		float world_y = static_cast<float>(-max_gy) * tile;
		float w = static_cast<float>(max_gx - min_gx + 1) * tile;
		float h = static_cast<float>(max_gy - min_gy + 1) * tile;

		//草地渐变底色
		DrawRectangleGradientV(static_cast<int>(world_x), static_cast<int>(world_y),
			static_cast<int>(w), static_cast<int>(h),
			Color{ 34, 139, 34, 255 }, Color{ 0, 100, 0, 255 });

		//按坐标伪随机种点缀草丛与花朵
		for (int gx = min_gx; gx <= max_gx; ++gx)
		{
			for (int gy = min_gy; gy <= max_gy; ++gy)
			{
				unsigned int seed = static_cast<unsigned int>(gx * 73856093) ^ static_cast<unsigned int>(gy * 19349663);
				srand(seed);
				int r = rand() % 100;

				float cx = static_cast<float>(gx) * tile + tile * 0.5f;
				float cy = static_cast<float>(-gy) * tile + tile * 0.5f;

				//15% 概率画草丛
				if (r < 15)
				{
					for (int i = 0; i < 3; i++)
					{
						float angle = static_cast<float>(rand() % 360) * DEG2RAD;
						float len = tile * 0.3f * (0.5f + static_cast<float>(rand() % 100) / 200.0f);
						float x2 = cx + cosf(angle) * len;
						float y2 = cy + sinf(angle) * len;
						DrawLine(static_cast<int>(cx), static_cast<int>(cy), static_cast<int>(x2), static_cast<int>(y2),
							Color{ 0, static_cast<unsigned char>(100 + rand() % 100), 0, 200 });
					}
				}
				//3% 概率画花朵
				else if (r < 18)
				{
					DrawLine(static_cast<int>(cx), static_cast<int>(cy),
						static_cast<int>(cx), static_cast<int>(cy - tile * 0.25f),
						Color{ 0, 100, 0, 255 });
					DrawCircle(static_cast<int>(cx), static_cast<int>(cy - tile * 0.35f), 3, YELLOW);
					DrawCircle(static_cast<int>(cx), static_cast<int>(cy - tile * 0.35f), 1.5f, WHITE);
				}
			}
		}
	}

	void Screen::draw_foods(void)
	{
		float tile = static_cast<float>(tile_size);

		for (const auto& f : cached_foods)
		{
			Vector2 pos = world_to_screen(static_cast<float>(f.X), static_cast<float>(f.Y));
			float center_x = pos.x + tile * 0.5f;
			float center_y = pos.y + tile * 0.5f;

			//脉动效果：大小在 90% 到 110% 之间正弦变化
			float pulse = sinf(global_time * 5.0f) * 0.1f + 0.9f;
			float size = tile * 0.75f * pulse;

			//外层光晕
			DrawCircleGradient(static_cast<int>(center_x), static_cast<int>(center_y), size * 1.1f,
				Color{ 255, 120, 120, 60 }, Color{ 255, 0, 0, 0 });
			DrawCircleGradient(static_cast<int>(center_x), static_cast<int>(center_y), size * 0.7f,
				Color{ 255, 200, 200, 80 }, Color{ 255, 0, 0, 0 });

			//主体红色方块
			Rectangle rec = { pos.x + (tile - size) * 0.5f, pos.y + (tile - size) * 0.5f, size, size };
			DrawRectangleGradientEx(rec, Color{ 255, 60, 60, 255 }, Color{ 200, 0, 0, 255 },
				Color{ 255, 100, 100, 255 }, Color{ 180, 0, 0, 255 });

			//高光亮点
			DrawRectangle(static_cast<int>(rec.x + size * 0.1f), static_cast<int>(rec.y + size * 0.1f),
				static_cast<int>(size * 0.3f), static_cast<int>(size * 0.3f), Color{ 255, 255, 255, 150 });

			//旋转小星光
			float angle = global_time * 3.0f;
			float orbit = size * 0.8f;
			DrawCircleV({ center_x + cosf(angle) * orbit, center_y + sinf(angle) * orbit },
				3.0f, Color{ 255, 255, 200, 200 });
		}
	}

	void Screen::draw_corpses(void)
	{
		float tile = static_cast<float>(tile_size);

		for (const auto& c : cached_corpses)
		{
			Vector2 pos = world_to_screen(static_cast<float>(c.X), static_cast<float>(c.Y));

			//深灰方块
			DrawRectangle(static_cast<int>(pos.x) + 3, static_cast<int>(pos.y) + 3,
				tile_size - 6, tile_size - 6, Color{ 50, 50, 50, 220 });

			//按坐标种子生成裂纹
			int seed = (c.X * 73856093) ^ (c.Y * 19349663);
			srand(seed);
			for (int i = 0; i < 3; ++i)
			{
				int x1 = static_cast<int>(pos.x) + rand() % (tile_size - 8) + 4;
				int y1 = static_cast<int>(pos.y) + rand() % (tile_size - 8) + 4;
				int x2 = x1 + (rand() % 10 - 5);
				int y2 = y1 + (rand() % 10 - 5);
				DrawLine(x1, y1, x2, y2, Color{ 80, 80, 80, 150 });
			}

			//尸体边框
			DrawRectangleLines(static_cast<int>(pos.x) + 2, static_cast<int>(pos.y) + 2,
				tile_size - 4, tile_size - 4, Color{ 120, 120, 120, 150 });
			DrawRectangleLines(static_cast<int>(pos.x) + 1, static_cast<int>(pos.y) + 1,
				tile_size - 2, tile_size - 2, Color{ 70, 70, 80, 80 });
		}
	}

	void Screen::draw_snakes(void)
	{
		//未注入管理器则直接返回
		if (!char_mgr)
			return;

		float tile = static_cast<float>(tile_size);
		const vector<char_group_info>& groups = char_mgr->char_transmit();

		for (const auto& group : groups)
		{
			for (const auto& info : group.group)
			{
				//获取完整蛇身浮点坐标
				vector<coord_float> body{};
				info.entity->coord_transmit_all(body);
				if (body.empty())
					continue;

				//按角色类型选取配色
				bool is_player = (info.type == TYPE_PLAYER);
				Color head_color{};
				Color body_color{};
				if (is_player)
				{
					head_color = Color{ 50, 255, 100, 255 };
					body_color = Color{ 30, 200, 70, 255 };
				}
				else
				{
					head_color = Color{ 255, 180, 40, 255 };
					body_color = Color{ 220, 140, 20, 255 };
				}

				//蛇头屏幕方向
				Vector2 dir = { 1.0f, 0.0f };
				if (body.size() > 1)
				{
					dir.x = body[0].X - body[1].X;
					dir.y = body[0].Y - body[1].Y;
					float len = sqrtf(dir.x * dir.x + dir.y * dir.y);
					if (len > 0.001f)
					{
						dir.x /= len;
						dir.y /= len;
					}
					//世界 Y 向上 -> 屏幕 Y 向下
					dir.y = -dir.y;
				}

				//预计算每节屏幕中心
				vector<Vector2> centers(body.size());
				for (size_t i = 0; i < body.size(); ++i)
				{
					Vector2 pos = world_to_screen(body[i].X, body[i].Y);
					centers[i] = { pos.x + tile * 0.5f, pos.y + tile * 0.5f };
				}

				//——————绘制蛇头——————//
				{
					float head_size = tile * 0.9f;
					Rectangle head_rec = { centers[0].x - head_size / 2.0f,
										  centers[0].y - head_size / 2.0f,
										  head_size, head_size };
					DrawRectangle(static_cast<int>(head_rec.x), static_cast<int>(head_rec.y),
						static_cast<int>(head_rec.width), static_cast<int>(head_rec.height), head_color);
					DrawRectangle(static_cast<int>(head_rec.x + 2), static_cast<int>(head_rec.y + 2),
						static_cast<int>(head_rec.width - 4), 4, Color{ 255, 255, 255, 80 });

					//眼睛
					float eye_size = tile * 0.18f;
					float off = tile * 0.28f;
					Vector2 eye1{};
					Vector2 eye2{};
					if (fabsf(dir.x) > 0.5f)
					{
						eye1 = { centers[0].x + (dir.x > 0 ? head_size / 2 - off : -head_size / 2 + off), centers[0].y + off };
						eye2 = { centers[0].x + (dir.x > 0 ? head_size / 2 - off : -head_size / 2 + off), centers[0].y + head_size / 2 - off };
					}
					else
					{
						eye1 = { centers[0].x + off, centers[0].y + (dir.y > 0 ? head_size / 2 - off : -head_size / 2 + off) };
						eye2 = { centers[0].x + head_size / 2 - off, centers[0].y + (dir.y > 0 ? head_size / 2 - off : -head_size / 2 + off) };
					}
					DrawCircleV(eye1, eye_size, WHITE);
					DrawCircleV(eye2, eye_size, WHITE);
					DrawCircleV(eye1, eye_size * 0.55f, BLACK);
					DrawCircleV(eye2, eye_size * 0.55f, BLACK);
				}

				//——————绘制蛇身——————//
				float seg_size = tile * 0.85f;
				for (size_t i = 1; i < body.size(); ++i)
				{
					Rectangle seg_rec = { centers[i].x - seg_size / 2.0f,
										 centers[i].y - seg_size / 2.0f,
										 seg_size, seg_size };
					float t = static_cast<float>(i) / static_cast<float>(body.size());
					Color final_color = color_lerp(body_color, Color{ 20, 20, 30, 255 }, t * 0.6f);
					DrawRectangleGradientEx(seg_rec, final_color,
						Color{ static_cast<unsigned char>(final_color.r * 0.8f),
							   static_cast<unsigned char>(final_color.g * 0.8f),
							   static_cast<unsigned char>(final_color.b * 0.8f), 255 },
						final_color, final_color);
					DrawCircle(static_cast<int>(seg_rec.x + seg_size * 0.3f),
						static_cast<int>(seg_rec.y + seg_size * 0.3f),
						seg_size * 0.1f, Color{ 255, 255, 255, 60 });
				}

				//——————疾跑特效——————//
				if (info.entity->is_char_run())
				{
					//风刃特效
					float base_phase = global_time * 12.0f;
					for (size_t i = 0; i < body.size(); ++i)
					{
						float phase = base_phase + static_cast<float>(i) * 0.5f;
						float intensity = sinf(phase) * 0.35f + 0.65f;
						Vector2 seg_center = centers[i];
						float size = (i == 0) ? tile * 0.9f : tile * 0.85f;
						float half_size = size * 0.5f;

						Vector2 left_offset = { -dir.y * half_size * 1.3f,  dir.x * half_size * 1.3f };
						Vector2 right_offset = { dir.y * half_size * 1.3f, -dir.x * half_size * 1.3f };
						float blade_length = size * 0.7f * intensity;

						Vector2 left_start = { seg_center.x + left_offset.x, seg_center.y + left_offset.y };
						Vector2 left_end = { left_start.x - dir.x * blade_length, left_start.y - dir.y * blade_length };
						Vector2 right_start = { seg_center.x + right_offset.x, seg_center.y + right_offset.y };
						Vector2 right_end = { right_start.x - dir.x * blade_length, right_start.y - dir.y * blade_length };

						Color wind_color = { 180, 220, 255, static_cast<unsigned char>(160 * intensity) };
						DrawLineEx(left_start, left_end, 2.5f, wind_color);
						DrawLineEx(right_start, right_end, 2.5f, wind_color);
					}

					//喷气拖尾特效
					const int trail_count = 5;
					const float trail_max_length = tile * 1.5f;
					for (size_t i = 0; i < body.size(); ++i)
					{
						Vector2 seg_center = centers[i];
						for (int t = 0; t < trail_count; ++t)
						{
							float t_ratio = static_cast<float>(t) / trail_count;
							float trail_len = trail_max_length * (1.0f - t_ratio * 0.8f);
							float alpha = 120.0f * (1.0f - t_ratio);
							float pulse = sinf(global_time * 18.0f + static_cast<float>(i) * 0.6f + t) * 0.2f + 0.8f;
							alpha *= pulse;
							Vector2 start = seg_center;
							Vector2 end = { start.x - dir.x * trail_len, start.y - dir.y * trail_len };
							Color trail_color = { 180, 220, 255,
								static_cast<unsigned char>(alpha > 255 ? 255 : alpha) };
							DrawLineEx(start, end, 2.0f - t * 0.3f, trail_color);
						}
					}
				}
			}
		}
	}

	void Screen::draw_ui(void)
	{
		int panel_x = screen_width - ui_panel_width - ui_panel_padding;
		int panel_y = ui_panel_padding;
		int panel_height = 340;

		//面板背景与双层边框
		DrawRectangleGradientV(panel_x, panel_y, ui_panel_width, panel_height,
			Color{ 20, 25, 40, 220 }, Color{ 10, 12, 20, 240 });
		DrawRectangleLines(panel_x - 1, panel_y - 1, ui_panel_width + 2, panel_height + 2,
			Color{ 80, 160, 255, 180 });
		DrawRectangleLines(panel_x - 2, panel_y - 2, ui_panel_width + 4, panel_height + 4,
			Color{ 40, 80, 140, 80 });

		int text_x = panel_x + 20;
		int text_y = panel_y + 25;
		int line_height = 38;

		//标题（带阴影）
		DrawTextEx(font_manager.get_ui_font_cn(), "蛇蛇监控器",
			{ static_cast<float>(text_x) + 2, static_cast<float>(text_y) + 2 }, 36, 1, BLACK);
		DrawTextEx(font_manager.get_ui_font_cn(), "蛇蛇监控器",
			{ static_cast<float>(text_x), static_cast<float>(text_y) }, 36, 1, Color{ 100, 220, 255, 255 });
		text_y += line_height + 10;

		//标题下分隔线
		DrawLine(panel_x + 15, text_y - 5, panel_x + ui_panel_width - 15, text_y - 5,
			Color{ 80, 160, 255, 150 });

		//统计玩家长度、AI 数量与能量
		int player_length = 0;
		int ai_count = 0;
		int energy_now = 0;
		int energy_max = 5;
		if (char_mgr)
		{
			const auto& groups = char_mgr->char_transmit();
			for (const auto& group : groups)
			{
				for (const auto& info : group.group)
				{
					if (info.type == TYPE_PLAYER)
					{
						vector<coord_float> body{};
						info.entity->coord_transmit_all(body);
						player_length = static_cast<int>(body.size());
						info.entity->energe_info_transmit(energy_now, energy_max);
					}
					else
						ai_count++;
				}
			}
		}

		//玩家整数坐标
		coord_int player_grid = to_int(player_head);

		//分数（长度 * 10）
		DrawTextEx(font_manager.get_ui_font_cn(), TextFormat("分数: %d", player_length * 10),
			{ static_cast<float>(text_x), static_cast<float>(text_y) }, 28, 1, RAYWHITE);
		text_y += line_height;

		//长度
		DrawTextEx(font_manager.get_ui_font_cn(), TextFormat("长度: %d", player_length),
			{ static_cast<float>(text_x), static_cast<float>(text_y) }, 26, 1, LIGHTGRAY);
		text_y += line_height;

		//能量文本
		DrawTextEx(font_manager.get_ui_font_cn(), TextFormat("能量: %d / %d", energy_now, energy_max),
			{ static_cast<float>(text_x), static_cast<float>(text_y) }, 26, 1, LIGHTGRAY);
		text_y += 30;

		//能量进度条
		{
			int bar_x = text_x;
			int bar_y = text_y - 5;
			int bar_width = ui_panel_width - 40;
			int bar_height = 18;
			DrawRectangle(bar_x, bar_y, bar_width, bar_height, Color{ 30, 30, 50, 200 });
			float energy_percent = (energy_max > 0)
				? static_cast<float>(energy_now) / static_cast<float>(energy_max) : 0.0f;
			int fill_width = static_cast<int>(static_cast<float>(bar_width) * energy_percent);
			if (fill_width > 0)
			{
				Color energy_color{};
				if (energy_percent > 0.6f)
					energy_color = Color{ 50, 200, 50, 230 };
				else if (energy_percent > 0.3f)
					energy_color = Color{ 220, 220, 30, 230 };
				else
					energy_color = Color{ 220, 50, 50, 230 };
				DrawRectangle(bar_x, bar_y, fill_width, bar_height, energy_color);
			}
			DrawRectangleLines(bar_x, bar_y, bar_width, bar_height, Color{ 100, 120, 180, 180 });
		}
		text_y += 28;

		//AI 蛇数量
		DrawTextEx(font_manager.get_ui_font_cn(), TextFormat("AI蛇数: %d", ai_count),
			{ static_cast<float>(text_x), static_cast<float>(text_y) }, 26, 1, LIGHTGRAY);
		text_y += line_height;

		//玩家坐标
		DrawTextEx(font_manager.get_ui_font_cn(), TextFormat("坐标: (%d, %d)", player_grid.X, player_grid.Y),
			{ static_cast<float>(text_x), static_cast<float>(text_y) }, 26, 1, LIGHTGRAY);
		text_y += line_height;

		//帧率（按数值变色）
		int fps = GetFPS();
		Color fps_color = fps >= 55 ? LIME : (fps >= 30 ? YELLOW : RED);
		DrawTextEx(font_manager.get_ui_font_cn(), TextFormat("帧率: %d", fps),
			{ static_cast<float>(text_x), static_cast<float>(text_y) }, 28, 1, fps_color);
	}

	//====设置编辑器面板绘制====//
	void Screen::draw_settings_panel(void)
	{
		int w = screen_width;
		int h = screen_height;

		//全屏半透明遮罩
		DrawRectangle(0, 0, w, h, Color{ 0, 0, 0, 200 });

		auto page = Settings_Editor::get_current_page();

		//——————游戏主菜单——————//
		if (page == Settings_Editor::PAGE_MAIN_MENU)
		{
			//封面图片
			int cover_id = get_texture_id("封面.png");
			if (cover_id != -1)
			{
				Texture2D& cover = get_texture(cover_id);
				DrawTexturePro(cover,
					{ 0, 0, static_cast<float>(cover.width), static_cast<float>(cover.height) },
					{ 0, 0, static_cast<float>(w), static_cast<float>(h) },
					{ 0, 0 }, 0.0f, WHITE);
			}
			else
				DrawRectangle(0, 0, w, h, Color{ 20, 20, 50, 255 });

			const auto& items = Settings_Editor::get_main_menu_items();
			int start_y = h / 2;
			int item_h = 100;
			for (size_t i = 0; i < items.size(); ++i)
			{
				Color text_color = items[i].selected ? YELLOW : RAYWHITE;
				DrawTextEx(font_manager.get_ui_font_cn(), items[i].label.c_str(),
					{ static_cast<float>(w) / 2.0f - 100, static_cast<float>(start_y + static_cast<int>(i) * item_h) },
					60, 1, text_color);
				if (items[i].selected)
					DrawText(">", w / 2 - 150, start_y + static_cast<int>(i) * item_h, 60, YELLOW);
			}
			return;
		}

		//——————设置主菜单与子页面——————//
		string title = Settings_Editor::get_page_title();
		DrawTextEx(font_manager.get_ui_font_cn(), title.c_str(),
			{ static_cast<float>(w) / 2.0f - 150, 50 }, 80, 1, RAYWHITE);

		if (page == Settings_Editor::PAGE_MAIN)
		{
			const auto& items = Settings_Editor::get_main_menu_items();
			int start_y = 160;
			int item_h = 60;
			for (size_t i = 0; i < items.size(); ++i)
			{
				Color text_color = items[i].selected ? YELLOW : LIGHTGRAY;
				DrawTextEx(font_manager.get_ui_font_cn(), items[i].label.c_str(),
					{ static_cast<float>(w) / 2.0f - 150, static_cast<float>(start_y + static_cast<int>(i) * item_h) },
					60, 1, text_color);
				if (items[i].selected)
					DrawText(">", w / 2 - 200, start_y + static_cast<int>(i) * item_h, 60, YELLOW);
			}
		}
		else if (page >= Settings_Editor::PAGE_GENERAL && page <= Settings_Editor::PAGE_KEY_MAPPING)
		{
			const auto& items = Settings_Editor::get_current_setting_items();

			//键位设置采用四列布局
			if (page == Settings_Editor::PAGE_KEY_MAPPING)
			{
				const int player_count = 4;
				const int keys_per_player = 5;
				int col_width = 200;
				int gap = 40;
				int total_width = player_count * col_width + (player_count - 1) * gap;
				int start_x = (w - total_width) / 2;
				int start_y = 250;
				int item_h = 80;
				int header_h = 60;

				//列标题
				for (int p = 0; p < player_count; ++p)
				{
					string header = "玩家" + std::to_string(p + 1);
					int x = start_x + p * (col_width + gap);
					DrawTextEx(font_manager.get_ui_font_cn(), header.c_str(),
						{ static_cast<float>(x), static_cast<float>(start_y) }, 50, 1, ORANGE);
					if (p < player_count - 1)
					{
						int line_x = x + col_width + gap / 2;
						DrawLine(line_x, start_y, line_x, start_y + header_h + keys_per_player * item_h + 20,
							Color{ 100, 100, 100, 180 });
					}
				}

				//设置项
				for (size_t i = 0; i < items.size(); ++i)
				{
					int col = static_cast<int>(i) / keys_per_player;
					int row = static_cast<int>(i) % keys_per_player;
					int x = start_x + col * (col_width + gap);
					int y = start_y + header_h + row * item_h;
					Color text_color = items[i].selected ? YELLOW : LIGHTGRAY;
					//去掉 "P1 " 前缀
					string line = items[i].label.substr(3) + " : " + items[i].value;
					DrawTextEx(font_manager.get_ui_font_cn(), line.c_str(),
						{ static_cast<float>(x), static_cast<float>(y) }, 36, 1, text_color);
					if (items[i].editing)
						DrawText(">", x - 30, y, 36, ORANGE);
				}
			}
			//普通单列子页面
			else
			{
				int start_y = 250;
				int item_h = 80;
				for (size_t i = 0; i < items.size(); ++i)
				{
					Color text_color = items[i].selected ? YELLOW : LIGHTGRAY;
					string line = items[i].label + " : " + items[i].value;
					DrawTextEx(font_manager.get_ui_font_cn(), line.c_str(),
						{ static_cast<float>(w) / 2.0f - 250, static_cast<float>(start_y + static_cast<int>(i) * item_h) },
						42, 1, text_color);
					if (items[i].editing)
						DrawText(">", w / 2 - 290, start_y + static_cast<int>(i) * item_h, 42, ORANGE);
				}
			}

			//底部编辑提示
			string prompt = Settings_Editor::get_edit_prompt();
			if (!prompt.empty())
			{
				DrawTextEx(font_manager.get_ui_font_cn(), prompt.c_str(),
					{ static_cast<float>(w) / 2.0f - 250, static_cast<float>(h - 120) },
					42, 1, Color{ 255, 255, 100, 255 });
			}
		}
	}

	//====纹理管理====//

	int Screen::load_texture(const string& file_name)
	{
		string full_path = texture_root + file_name;

		//资源目录不存在则创建
		if (!DirectoryExists(texture_root.c_str()))
			MakeDirectory(texture_root.c_str());

		//转为宽字符路径以兼容中文
		int wide_len = MultiByteToWideChar(CP_UTF8, 0, full_path.c_str(), -1, NULL, 0);
		wstring wide_path(wide_len, L'\0');
		MultiByteToWideChar(CP_UTF8, 0, full_path.c_str(), -1, &wide_path[0], wide_len);

		//读入文件内存
		ifstream file(wide_path, ios::binary | ios::ate);
		if (!file.is_open())
		{
			TraceLog(LOG_WARNING, "[Texture] 文件不存在: %s", full_path.c_str());
			return -1;
		}

		streamsize size = file.tellg();
		file.seekg(0, ios::beg);
		vector<unsigned char> buffer(static_cast<size_t>(size));
		if (!file.read(reinterpret_cast<char*>(buffer.data()), size))
		{
			TraceLog(LOG_WARNING, "[Texture] 读取文件失败: %s", full_path.c_str());
			return -1;
		}

		//从内存加载图片
		Image img = LoadImageFromMemory(GetFileExtension(full_path.c_str()), buffer.data(), static_cast<int>(size));
		if (img.data == NULL)
		{
			TraceLog(LOG_WARNING, "[Texture] 图片解码失败: %s", full_path.c_str());
			return -1;
		}

		Texture2D tex = LoadTextureFromImage(img);
		UnloadImage(img);

		if (tex.id == 0)
		{
			TraceLog(LOG_WARNING, "[Texture] 纹理上传失败: %s", full_path.c_str());
			return -1;
		}

		int id = static_cast<int>(textures.size());
		textures.push_back(tex);
		texture_name_to_id[file_name] = id;
		return id;
	}

	void Screen::unload_texture(int id)
	{
		if (id < 0 || id >= static_cast<int>(textures.size()))
			return;
		//显式调用 raylib 全局函数
		::UnloadTexture(textures[id]);
		textures.erase(textures.begin() + id);
	}

	int Screen::get_texture_id(const string& file_name) const
	{
		auto it = texture_name_to_id.find(file_name);
		if (it != texture_name_to_id.end())
			return it->second;
		return -1;
	}

	Texture2D& Screen::get_texture(int id)
	{
		return textures[id];
	}

	void Screen::unload_all_textures(void)
	{
		for (auto& tex : textures)
			::UnloadTexture(tex);
		textures.clear();
		texture_name_to_id.clear();
	}
}