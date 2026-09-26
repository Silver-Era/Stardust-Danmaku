#ifndef THIS_RENDERER_H
#define THIS_RENDERER_H

#include "前置头文件包含.h"
#include "公共类型.h"
#include "游戏.h"

/*
渲染器
只负责把游戏数据画到屏幕上，不参与任何游戏逻辑
同时负责中文字体加载与界面文本绘制
*/

namespace snake
{
	//渲染器
	class Renderer
	{
	public:
		//构造函数
		Renderer();
		//析构函数
		~Renderer();

		//初始化窗口与资源
		void init(int width, int height, const char* title);
		//关闭窗口并释放资源
		void close();
		//窗口是否应当关闭
		bool should_close() const;

		//绘制一帧游戏画面
		void draw(const Game& game);

		//---------- 文本绘制 ----------//
		//绘制中文文本
		void text_cn(const char* content, Vector2 pos, float size, Color color) const;
		//测量中文文本宽度
		float measure_cn(const char* content, float size) const;
		//居中绘制中文文本
		void text_cn_centered(const char* content, float center_x, float y, float size, Color color) const;

		//---------- 界面覆盖层 ----------//
		//绘制主菜单
		void draw_menu() const;
		//绘制暂停界面
		void draw_pause(const Game& game) const;
		//绘制游戏结束界面
		void draw_game_over(const Game& game) const;

		//基础字号
		float base_font_size() const { return base_size; }

	private:
		//加载中文字体
		void load_cn_font();
		//绘制背景网格
		void draw_background() const;
		//绘制食物
		void draw_food(const Game& game) const;
		//绘制单条蛇
		void draw_snake(const Snake& one, float alpha) const;
		//绘制顶部信息栏
		void draw_hud(const Game& game) const;

		//中文字体
		Font cn_font{};
		//中文字体是否可用
		bool cn_ready = false;
		//基础字号
		float base_size = 30.0f;
		//字体候选路径
		const char* font_candidates[3] =
		{
			"assets/character/font/Flying_Dragon_Tianxiao.ttf",
			"assets/character/font/liter_stream.ttf",
			"assets/character/font/Wendao_Surf.ttf"
		};
	};
}

#endif