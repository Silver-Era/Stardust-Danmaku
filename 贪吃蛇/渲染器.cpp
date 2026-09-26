#include "渲染器.h"

namespace snake
{
	//界面中文文本合集
	//集中声明所有会显示的中文字符，用于构建字体图集
	const char* UI_TEXT =
		"贪吃蛇微型生态箱"
		"回车空格开始游戏"
		"退出"
		"方向键控制蛇的移动"
		"吃掉食物使蛇变长撞墙或撞到蛇身即死亡"
		"得分长度存活数量帧率难度"
		"已暂停继续返回主菜单"
		"游戏结束最终最大"
		"重新开始"
		"操作说明暂停中按可调整速度"
		"加减慢快";

	//冲突常量定义
	static const Color BACKGROUND_COLOR{ 16, 20, 28, 255 };
	static const Color GRID_COLOR{ 26, 32, 44, 255 };
	static const Color BORDER_COLOR{ 70, 96, 132, 255 };
	static const Color FOOD_COLOR{ 244, 200, 84, 255 };
	static const Color FOOD_CORE{ 255, 244, 196, 255 };
	static const Color HUD_BG{ 0, 0, 0, 130 };
	static const Color HUD_TEXT{ 226, 234, 246, 255 };
	static const Color ACCENT{ 96, 236, 140, 255 };
	static const Color MASK_COLOR{ 6, 8, 12, 200 };

	//从 UTF-8 文本中提取码点
	static void collect_codepoints(const char* text, std::unordered_set<int>& out)
	{
		const unsigned char* cursor = reinterpret_cast<const unsigned char*>(text);
		while (*cursor != 0)
		{
			//解析首字节，判断编码长度
			int codepoint = 0;
			int length = 0;
			if (*cursor < 0x80)
			{
				codepoint = *cursor;
				length = 1;
			}
			else if ((*cursor >> 5) == 0x06)
			{
				codepoint = *cursor & 0x1F;
				length = 2;
			}
			else if ((*cursor >> 4) == 0x0E)
			{
				codepoint = *cursor & 0x0F;
				length = 3;
			}
			else if ((*cursor >> 3) == 0x1E)
			{
				codepoint = *cursor & 0x07;
				length = 4;
			}
			else
			{
				cursor++;
				continue;
			}
			//拼接后续字节
			bool valid = true;
			for (int i = 1; i < length; i++)
			{
				if ((cursor[i] & 0xC0) != 0x80)
				{
					valid = false;
					break;
				}
				codepoint = (codepoint << 6) | (cursor[i] & 0x3F);
			}
			if (valid && codepoint > 0)
				out.insert(codepoint);
			cursor += length;
		}
	}

	//构造函数
	Renderer::Renderer()
	{
	}

	//析构函数
	Renderer::~Renderer()
	{
		//确保字体资源被释放
		if (cn_ready)
		{
			UnloadFont(cn_font);
			cn_ready = false;
		}
	}

	//初始化窗口与资源
	void Renderer::init(const int width, const int height, const char* title)
	{
		//创建窗口
		InitWindow(width, height, title);
		//限制渲染帧率
		SetTargetFPS(60);
		//加载中文字体
		load_cn_font();
	}

	//关闭窗口
	void Renderer::close()
	{
		//释放字体
		if (cn_ready)
		{
			UnloadFont(cn_font);
			cn_ready = false;
		}
		//关闭窗口
		if (IsWindowReady())
			CloseWindow();
	}

	//窗口是否应当关闭
	bool Renderer::should_close() const
	{
		return WindowShouldClose();
	}

	//加载中文字体
	void Renderer::load_cn_font()
	{
		//收集界面所需的全部码点
		std::unordered_set<int> point_set;
		collect_codepoints(UI_TEXT, point_set);
		//补充 ASCII 可见字符
		for (int code = 32; code < 127; code++)
			point_set.insert(code);
		//转为有序数组，便于字体加载
		std::vector<int> points(point_set.begin(), point_set.end());
		std::sort(points.begin(), points.end());

		//依次尝试候选字体文件
		for (const char* path : font_candidates)
		{
			if (!FileExists(path))
				continue;
			//仅栅格化需要的字符，控制显存占用
			Font loaded = LoadFontEx(path, static_cast<int>(base_size), points.data(),
				static_cast<int>(points.size()));
			//加载成功则采用
			if (loaded.texture.id != 0 && loaded.glyphCount > 0)
			{
				cn_font = loaded;
				cn_ready = true;
				return;
			}
			//加载失败，释放可能产生的残留资源
			if (loaded.texture.id != 0)
				UnloadFont(loaded);
		}
	}

	//绘制中文文本
	void Renderer::text_cn(const char* content, const Vector2 pos, const float size, const Color color) const
	{
		//优先使用中文字体，缺失时回退到默认字体
		const Font& font = cn_ready ? cn_font : GetFontDefault();
		DrawTextEx(font, content, pos, size, size / 16.0f, color);
	}

	//测量中文文本宽度
	float Renderer::measure_cn(const char* content, const float size) const
	{
		const Font& font = cn_ready ? cn_font : GetFontDefault();
		return MeasureTextEx(font, content, size, size / 16.0f).x;
	}

	//居中绘制中文文本
	void Renderer::text_cn_centered(const char* content, const float center_x, const float y,
		const float size, const Color color) const
	{
		//按文本宽度计算左侧起点
		const float width = measure_cn(content, size);
		text_cn(content, Vector2{ center_x - width * 0.5f, y }, size, color);
	}

	//绘制背景网格
	void Renderer::draw_background() const
	{
		//清屏为深色背景
		ClearBackground(BACKGROUND_COLOR);
		//绘制纵向网格线
		for (int x = 1; x < GRID_W; x++)
			DrawLine(x * CELL_PX, 0, x * CELL_PX, WINDOW_H, GRID_COLOR);
		//绘制横向网格线
		for (int y = 1; y < GRID_H; y++)
			DrawLine(0, y * CELL_PX, WINDOW_W, y * CELL_PX, GRID_COLOR);
		//绘制边框
		DrawRectangleLinesEx(Rectangle{ 0.0f, 0.0f, static_cast<float>(WINDOW_W), static_cast<float>(WINDOW_H) },
			2.0f, BORDER_COLOR);
	}

	//绘制食物
	void Renderer::draw_food(const Game& game) const
	{
		//获取食物网格
		const std::vector<uint8_t>& grid = game.world().food_grid();
		//使用全局时间驱动脉动效果
		const float time_now = static_cast<float>(GetTime());
		const float pulse = 3.4f + 1.3f * std::sin(time_now * 4.0f);
		for (int y = 0; y < GRID_H; y++)
		{
			for (int x = 0; x < GRID_W; x++)
			{
				if (grid[cell_index(x, y)] == 0)
					continue;
				//计算格子中心
				const Vector2 center{ (x + 0.5f) * CELL_PX, (y + 0.5f) * CELL_PX };
				//绘制光晕与核心
				DrawCircleV(center, pulse, FOOD_COLOR);
				DrawCircleV(center, pulse * 0.45f, FOOD_CORE);
			}
		}
	}

	//绘制单条蛇
	void Renderer::draw_snake(const Snake& one, const float alpha) const
	{
		//非存活蛇不绘制
		if (!one.alive())
			return;
		//蛇身数据
		const std::deque<coord_int>& body = one.body();
		//移动前快照，用于插值
		const std::vector<coord_int>& previous = one.previous_body();
		//基础颜色
		const Color base = one.color();

		for (size_t i = 0; i < body.size(); i++)
		{
			//起始坐标（上一逻辑帧位置）
			const coord_int from = (i < previous.size()) ? previous[i] : body[i];
			//目标坐标（当前逻辑帧位置）
			const coord_int to = body[i];
			//在两者之间做线性插值，得到平滑移动效果
			const float pixel_x = (from.X + (to.X - from.X) * alpha) * CELL_PX;
			const float pixel_y = (from.Y + (to.Y - from.Y) * alpha) * CELL_PX;

			//蛇头单独绘制，稍大并带眼睛
			if (i == 0)
			{
				//绘制头部圆角方块
				const Rectangle head_rect{ pixel_x + 0.5f, pixel_y + 0.5f,
					static_cast<float>(CELL_PX) - 1.0f, static_cast<float>(CELL_PX) - 1.0f };
				DrawRectangleRounded(head_rect, 0.4f, 6, base);

				//根据方向绘制眼睛
				const coord_int step_dir = direct_step(one.direction());
				const float eye_offset = CELL_PX * 0.22f;
				const Vector2 head_center{ pixel_x + CELL_PX * 0.5f, pixel_y + CELL_PX * 0.5f };
				const Vector2 forward{ step_dir.X * 1.0f, step_dir.Y * 1.0f };
				const Vector2 side{ -step_dir.Y * 1.0f, step_dir.X * 1.0f };
				for (const float sign : { -1.0f, 1.0f })
				{
					//眼睛位置
					const Vector2 eye_pos
					{
						head_center.x + forward.x * eye_offset + side.x * eye_offset * sign,
						head_center.y + forward.y * eye_offset + side.y * eye_offset * sign
					};
					DrawCircleV(eye_pos, CELL_PX * 0.16f, RAYWHITE);
					//瞳孔
					DrawCircleV(Vector2{ eye_pos.x + forward.x * 1.6f, eye_pos.y + forward.y * 1.6f },
						CELL_PX * 0.08f, Color{ 20, 20, 26, 255 });
				}
				continue;
			}

			//蛇身其他节点按索引渐隐，形成层次感
			const float ratio = 1.0f - static_cast<float>(i) / static_cast<float>(body.size() + 1);
			const float shrink = 1.0f * (0.72f + 0.28f * ratio);
			const float offset = (CELL_PX - shrink * CELL_PX) * 0.5f;
			const Rectangle part_rect{ pixel_x + offset, pixel_y + offset, shrink * CELL_PX, shrink * CELL_PX };
			DrawRectangleRounded(part_rect, 0.35f, 4, base);
		}
	}

	//绘制顶部信息栏
	void Renderer::draw_hud(const Game& game) const
	{
		//绘制半透明信息底板
		DrawRectangle(0, 0, WINDOW_W, 44, HUD_BG);

		//玩家得分信息
		const char* score_text = TextFormat("得分 %d", game.score());
		text_cn(score_text, Vector2{ 16.0f, 8.0f }, 26.0f, HUD_TEXT);

		//玩家长度信息
	int length_now = 0;
		if (game.player() != nullptr)
			length_now = game.player()->length();
		const char* length_text = TextFormat("长度 %d", length_now);
		text_cn(length_text, Vector2{ 180.0f, 8.0f }, 26.0f, HUD_TEXT);

		//存活蛇数量
		const char* alive_text = TextFormat("存活 %d", game.alive_snake_count());
		text_cn(alive_text, Vector2{ 340.0f, 8.0f }, 26.0f, HUD_TEXT);

		//难度（逻辑帧率）
		const char* speed_text = TextFormat("帧率 %.0f", game.logic_hz());
		text_cn(speed_text, Vector2{ 500.0f, 8.0f }, 26.0f, HUD_TEXT);

		//操作提示
		text_cn("回车暂停", Vector2{ static_cast<float>(WINDOW_W) - 140.0f, 8.0f }, 26.0f, ACCENT);
	}

	//绘制一帧游戏画面
	void Renderer::draw(const Game& game)
	{
		//开启绘制
		BeginDrawing();
		//绘制背景
		draw_background();
		//绘制食物
		draw_food(game);
		//绘制全部蛇，使用逻辑帧插值进度
		const float alpha = std::clamp(game.tick_progress(), 0.0f, 1.0f);
		for (const std::unique_ptr<Snake>& one : game.snakes())
			draw_snake(*one, alpha);
		//绘制信息栏
		draw_hud(game);
		//结束绘制
		EndDrawing();
	}

	//绘制主菜单
	void Renderer::draw_menu() const
	{
		//开启绘制
		BeginDrawing();
		//清屏
		ClearBackground(BACKGROUND_COLOR);
		//绘制装饰网格
		for (int x = 1; x < GRID_W; x++)
			DrawLine(x * CELL_PX, 0, x * CELL_PX, WINDOW_H, GRID_COLOR);
		for (int y = 1; y < GRID_H; y++)
			DrawLine(0, y * CELL_PX, WINDOW_W, y * CELL_PX, GRID_COLOR);

		//标题
		text_cn_centered("贪吃蛇 · 微型生态箱", WINDOW_W * 0.5f, 180.0f, 64.0f, ACCENT);
		//副标题
		text_cn_centered("在同一个生态箱中，与 AI 蛇群争夺生存空间", WINDOW_W * 0.5f, 270.0f, 26.0f, HUD_TEXT);

		//开始提示
		text_cn_centered("回车 / 空格   开始游戏", WINDOW_W * 0.5f, 400.0f, 34.0f, RAYWHITE);
		//退出提示
		text_cn_centered("ESC   退出游戏", WINDOW_W * 0.5f, 450.0f, 30.0f, HUD_TEXT);

		//操作说明
		text_cn_centered("方向键 / WASD   控制蛇的移动", WINDOW_W * 0.5f, 560.0f, 26.0f, HUD_TEXT);
		text_cn_centered("吃到食物会变长，撞墙或撞到蛇身即死亡", WINDOW_W * 0.5f, 600.0f, 26.0f, HUD_TEXT);
		text_cn_centered("暂停时可用 加 / 减 调整游戏速度", WINDOW_W * 0.5f, 640.0f, 26.0f, HUD_TEXT);

		//结束绘制
		EndDrawing();
	}

	//绘制暂停界面
	void Renderer::draw_pause(const Game& game) const
	{
		//开启绘制
		BeginDrawing();
		//背景直接沿用上一帧画面
		DrawRectangle(0, 0, WINDOW_W, WINDOW_H, MASK_COLOR);

		//半透明面板
		const Rectangle panel{ WINDOW_W * 0.5f - 260.0f, 200.0f, 520.0f, 360.0f };
		DrawRectangleRounded(panel, 0.12f, 12, Color{ 20, 26, 36, 235 });
		DrawRectangleRoundedLinesEx(panel, 0.12f, 12, 2.0f, BORDER_COLOR);

		//标题
		text_cn_centered("已暂停", WINDOW_W * 0.5f, 230.0f, 48.0f, ACCENT);

		//当前数据
		const char* score_text = TextFormat("得分 %d", game.score());
		text_cn_centered(score_text, WINDOW_W * 0.5f, 300.0f, 28.0f, HUD_TEXT);
		const char* speed_text = TextFormat("当前速度 %.0f", game.logic_hz());
		text_cn_centered(speed_text, WINDOW_W * 0.5f, 340.0f, 28.0f, HUD_TEXT);

		//操作提示
		text_cn_centered("回车   继续游戏", WINDOW_W * 0.5f, 410.0f, 30.0f, RAYWHITE);
		text_cn_centered("加 / 减   调整速度", WINDOW_W * 0.5f, 455.0f, 28.0f, HUD_TEXT);
		text_cn_centered("ESC   返回主菜单", WINDOW_W * 0.5f, 500.0f, 28.0f, HUD_TEXT);

		//结束绘制
		EndDrawing();
	}

	//绘制游戏结束界面
	void Renderer::draw_game_over(const Game& game) const
	{
		//开启绘制
		BeginDrawing();
		//暗化背景
		DrawRectangle(0, 0, WINDOW_W, WINDOW_H, MASK_COLOR);

		//半透明面板
		const Rectangle panel{ WINDOW_W * 0.5f - 260.0f, 220.0f, 520.0f, 320.0f };
		DrawRectangleRounded(panel, 0.12f, 12, Color{ 30, 20, 26, 235 });
		DrawRectangleRoundedLinesEx(panel, 0.12f, 12, 2.0f, Color{ 200, 90, 90, 255 });

		//标题
		text_cn_centered("游戏结束", WINDOW_W * 0.5f, 250.0f, 52.0f, Color{ 236, 108, 108, 255 });

		//成绩统计
		const char* score_text = TextFormat("最终得分 %d", game.score());
		text_cn_centered(score_text, WINDOW_W * 0.5f, 330.0f, 32.0f, HUD_TEXT);
		int max_length = 0;
		if (game.player() != nullptr)
			max_length = game.player()->length();
		const char* length_text = TextFormat("最大长度 %d", max_length);
		text_cn_centered(length_text, WINDOW_W * 0.5f, 375.0f, 32.0f, HUD_TEXT);

		//操作提示
		text_cn_centered("回车   重新开始", WINDOW_W * 0.5f, 450.0f, 30.0f, RAYWHITE);
		text_cn_centered("ESC   返回主菜单", WINDOW_W * 0.5f, 495.0f, 28.0f, HUD_TEXT);

		//结束绘制
		EndDrawing();
	}
}