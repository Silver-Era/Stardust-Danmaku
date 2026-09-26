#ifndef THIS_SNAKE_H
#define THIS_SNAKE_H

#include "前置头文件包含.h"
#include "公共类型.h"
#include "世界.h"
#include "随机数生成器.h"

/*
蛇
定义蛇的公共数据与移动规则
派生类只负责决策（think），移动与碰撞由游戏统一调度
*/

namespace snake
{
	//蛇基类
	class Snake
	{
	public:
		//构造函数
		//参数分别为：类型、初始蛇头坐标、初始方向、初始长度、颜色、唯一编号
		Snake(const snake_kind kind, const coord_int& head, const direct dir,
			const int start_len, const Color color, const int id);

		//虚析构函数
		virtual ~Snake() = default;

		//决策函数：每逻辑帧调用一次，仅设置待执行方向
		virtual void think(const World& world, const std::vector<std::unique_ptr<Snake>>& all) = 0;

		//设置待执行方向（禁止直接掉头）
		void set_pending(direct way);

		//记录移动前的蛇身，供渲染插值使用
		void snapshot();

		//执行一步移动
		//next 为新的蛇头坐标，ate 表示本次是否吃到食物
		void apply_move(const coord_int& next, const bool ate);

		//将蛇标记为死亡
		void kill() { is_alive = false; }

		//判断某格子是否被本蛇占用
		bool occupies(const coord_int& cell) const;

		//---------- 状态查询 ----------//
		//蛇是否存活
		bool alive() const { return is_alive; }
		//蛇身长度
		int length() const { return static_cast<int>(body_cells.size()); }
		//蛇头坐标
		const coord_int& head() const { return body_cells.front(); }
		//蛇身只读访问（前端为蛇头）
		const std::deque<coord_int>& body() const { return body_cells; }
		//移动前蛇身，供渲染插值
		const std::vector<coord_int>& previous_body() const { return prev_body; }
		//当前方向
		direct direction() const { return now_dir; }
		//待执行方向
		direct pending_direction() const { return next_dir; }
		//蛇的类型
		snake_kind kind() const { return type; }
		//蛇的编号
		int id() const { return ident; }
		//蛇的显示颜色
		Color color() const { return body_color; }

	protected:
		//蛇身坐标队列，前端为蛇头
		std::deque<coord_int> body_cells;
		//移动前蛇身快照
		std::vector<coord_int> prev_body;
		//当前方向
		direct now_dir = direct::right;
		//待执行方向
		direct next_dir = direct::right;
		//存活标记
		bool is_alive = true;
		//类型标记
		snake_kind type = snake_kind::ai;
		//唯一编号
		int ident = 0;
		//显示颜色
		Color body_color = GREEN;

		//查询距离蛇头最近的食物坐标
		static bool nearest_food(const World& world, const coord_int& from, coord_int& receiver);
		//判断格子是否被任意蛇身占用
		static bool cell_occupied(const coord_int& cell,
			const std::vector<std::unique_ptr<Snake>>& all);
	};

	//玩家蛇：读取键盘输入
	class Player_Snake : public Snake
	{
	public:
		//构造函数
		Player_Snake(const coord_int& head, const direct dir, const int start_len, const Color color, const int id);
		//决策：读取键盘方向键与 WASD
		void think(const World& world, const std::vector<std::unique_ptr<Snake>>& all) override;
	};

	//AI 蛇：自主觅食与避险
	class AI_Snake : public Snake
	{
	public:
		//构造函数
		AI_Snake(const coord_int& head, const direct dir, const int start_len, const Color color, const int id);
		//决策：向最近食物靠近，同时规避墙体与蛇身
		void think(const World& world, const std::vector<std::unique_ptr<Snake>>& all) override;
	};
}

#endif