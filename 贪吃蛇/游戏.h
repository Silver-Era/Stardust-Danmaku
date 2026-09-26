#ifndef THIS_GAME_H
#define THIS_GAME_H

#include "前置头文件包含.h"
#include "公共类型.h"
#include "世界.h"
#include "蛇.h"

/*
游戏
负责逻辑帧调度、蛇的创建与销毁、碰撞判定、食物维持
是唯一持有世界与全部蛇的对象
*/

namespace snake
{
	//游戏核心类
	class Game
	{
	public:
		//构造函数
		//headless 为真时不创建玩家蛇，用于无头逻辑自检
		explicit Game(bool headless = false);

		//重置到初始状态
		void reset();

		//按真实时间推进逻辑帧
		void update(float delta_time);

		//执行一个逻辑帧
		void tick();

		//---------- 配置 ----------//
		//设置逻辑帧率（蛇的移动速度）
		void set_logic_hz(float hz);
		//获取逻辑帧率
		float logic_hz() const { return 1.0f / logic_dt; }
		//当前逻辑帧插值进度（0 到 1）
		float tick_progress() const { return accumulator / logic_dt; }

		//---------- 状态查询 ----------//
		//只读世界
		const World& world() const { return world_data; }
		//全部蛇
		const std::vector<std::unique_ptr<Snake>>& snakes() const { return snake_pool; }
		//玩家蛇指针（无头模式下为 nullptr）
		Snake* player() const { return player_ptr; }
		//玩家是否存活
		bool player_alive() const { return player_ptr != nullptr && player_ptr->alive(); }
		//玩家得分（吃到的食物数量）
		int score() const { return score_num; }
		//已执行逻辑帧数
		int tick_count() const { return ticks; }
		//存活蛇数量
		int alive_snake_count() const;
		//是否无头模式
		bool headless() const { return is_headless; }

	private:
		//创建玩家蛇
		void spawn_player();
		//创建一条 AI 蛇
		void spawn_ai();
		//寻找一个空闲的出生点
		bool find_spawn_point(coord_int& receiver, const int margin, const bool avoid_food) const;
		//维持 AI 数量
		void maintain_ai();
		//维持食物数量
		void maintain_food();

		//世界数据
		World world_data;
		//蛇容器，玩家蛇始终位于首位（若存在）
		std::vector<std::unique_ptr<Snake>> snake_pool;
		//玩家蛇指针
		Snake* player_ptr = nullptr;

		//逻辑帧间隔（秒）
		float logic_dt = 1.0f / 8.0f;
		//逻辑帧累加器
		float accumulator = 0.0f;
		//已执行逻辑帧数
		int ticks = 0;
		//玩家得分
		int score_num = 0;
		//蛇编号分配
		int next_id = 0;
		//AI 目标数量
		int ai_target = 14;
		//食物目标数量
		int food_target = 150;
		//无头模式标记
		bool is_headless = false;
	};
}

#endif