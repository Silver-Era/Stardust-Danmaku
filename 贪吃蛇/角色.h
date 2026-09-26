#ifndef THIS_CHARACTER_H
#define THIS_CHARACTER_H

#include "通用算法.h"

/*
角色模块

设计来源：旧实现 角色.h
落点说明：
<1>命名空间由悬空 snake 统一为 Gluttonous_Snake
<2>履带位置队列重写：旧实现以"环形历史缓冲 + 每节读写索引"记录蛇身，
   成长时需整体重算索引，导致成长瞬间蛇身坐标闪烁（待办.txt ①）；
   本实现改为"单调 head_index + 2 的幂环形缓冲"：
   - head_index 每记录一次位置自增 1，永不回绕，写入 pos[head_index & mask]
   - gap_index_next_body 基于非疾跑基准帧速计算，疾跑切换时索引不跳变
   - 第 i 节坐标 = pos[head_index - 1 - i * gap]
   - 成长仅需保证容量，无需重算索引，闪烁根因消除
<3>移动方向由旧实现依赖失传枚举值的 -direct 取反、(main+auxi)*3 合成，
   改为 direct_opposite / direct_compose 显式映射
<4>Player::ID 由旧实现 player_ID++（首玩家得 0，键位未初始化）改为 ++player_ID
*/

namespace Gluttonous_Snake
{
	//角色基类
	class Character
	{
	public:
		//默认构造函数
		Character();
		//构造函数：以给定蛇身坐标序列出生
		Character(const vector<coord_float>& coord);
		//析构函数
		virtual ~Character()
		{

		}
		//移动函数（由玩家/AI 实现）
		virtual void move(void) = 0;

		//========外部信息接收========//
	public:
		//死亡回调管理注入
		void callback_sign(function<void(Character* entity)> way);
		//事件接收
		void incident_receive(const vector<incident>& input);

		//========内部信息发送========//
	public:
		//角色速度发送
		void speed_transmit(int& receiver);
		//角色移动状态发送
		bool is_char_run(void);
		//角色当前能量值发送
		void energe_info_transmit(int& energe_now, int& energe_up);
		//视口分割线信息发送
		void view_split_line_transmit(vector<float>& receiver);
		//粗略感知视口范围信息发送
		void viewport_transmit_corase(coord_range& view);
		//警戒感知视口范围信息发送
		void viewport_transmit_alert(coord_range& view);
		//精确感知视口范围信息发送
		void viewport_transmit_exact(coord_range& view);
		//事件接收许可发送
		bool is_incient_need(void);
		//蛇头坐标发送——浮点数版本
		void coord_transmit_head(coord_float& receiver);
		//蛇头坐标发送——整数版本
		void coord_transmit_head(coord_int& receiver);
		//完全蛇身坐标发送——浮点数版本
		void coord_transmit_all(vector<coord_float>& receiver);
		//完全蛇身坐标发送——整数版本
		void coord_transmit_all(vector<coord_int>& receiver);
		//部分蛇身坐标发送——浮点数版本
		void coord_transmit_part(const coord_range& range, vector<coord_float>& receiver);
		//部分蛇身坐标发送——整数版本
		void coord_transmit_part(const coord_range& range, vector<coord_int>& receiver);

	//========内部数据========//
	protected:
		//死亡信息结构体
		struct
		{
			//蛇死亡状态存储
			bool is_alive = true;
			//蛇死亡事件索引
			int index = -1;
		}death_info;
		//蛇身地图坐标存储
		vector<coord_float> body{};
		//移动信息结构体
		struct
		{
			//蛇秒行动速度
			float second_speed = 8.0f;
			//蛇帧行动速度
			float frame_speed = 0.0f;
			//蛇行动模式标记
			bool is_run = false;
			//蛇历史行动方向
			//说明：旧实现默认 0（恰为 Dir_NW，错误），改为无效方向
			int history_direct = Set_Gen.None_Move_Dire;
		}move_info;
		//移动方向结构体
		struct
		{
			//主方向（轴向）
			int main = Set_Gen.None_Move_Dire;
			//副方向（轴向）
			int auxi = Set_Gen.None_Move_Dire;
		}move_direct;
		//履带位置队列结构体
		struct
		{
			//历史位置记录（2 的幂容量环形缓冲）
			vector<coord_float> pos{};
			//已记录位置总数（单调递增，永不回绕）
			int64_t head_index = 0;
			//相邻两节蛇身相差的记录次数
			int gap_index_next_body = 0;
		}caterpillar_queue;
		//能量信息结构体
		struct
		{
			//蛇存储能量
			double energe = 0.0;
			//蛇身能量转化比（每积累该值能量则增长一节）
			//说明：旧实现成员默认 4 但进食与发送处均硬编码 5，本实现统一为 5
			double energe_conv = 5.0;
		}energe_info;
		//视口分割线存储
		vector<float> view_split_line{};
		//粗略感知范围存储
		coord_range coarse_sense_range{};
		//警戒感知范围存储
		coord_range alert_sense_range{};
		//精确感知范围存储
		coord_range exact_sense_range{};
		//事件信息结构体
		struct
		{
			//事件存储
			vector<incident> receiver{};
			//事件接收标志
			bool is_incident_need = true;
			//事件接受间隔
			int receive_gap = 0;
			//当前间隔帧数
			int now_gap_time = 0;
			//当前最近事件发生距离
			char_update_mode least_disetence_now = char_update_mode::NONE;
		}incident_info;
		//死亡回调管理函数
		function<void(Character* entity)> callback;

		//========内部数据计算========//
	protected:
		//帧速度计算（同时计算履带节距索引）
		void frame_speed_calcu(void);
		//蛇身距离计算
		double distance_calcu(const coord_float& subject, const coord_float& object);
		//事件接收间隔计算
		void incident_receive_gap(const char_update_mode& mode);
		//履带队列容量确保（2 的幂环形缓冲扩容与历史重映射）
		void caterpillar_ensure(void);
		//履带队列指定节坐标读取
		coord_float caterpillar_pos_get(const int& body_index) const;
		//视口范围更新
		void view_range_update(const char_update_mode& mode);
		//视口分割线计算
		void view_split_line_calcu(void);
		//蛇身坐标更新
		void coord_update(void);
		//能量累计与成长处理
		void energe_grow(void);
		//进食逻辑处理
		virtual void eat(const int& index = -1);
		//死亡逻辑处理
		virtual void death(const int& index = -1);
	};

	//玩家角色
	class Player : public Character
	{
	public:
		//构造函数
		Player(const vector<coord_float>& coord) :Character(coord)
		{
			//分配玩家编号
			//说明：旧实现 ID = player_ID++ 使首玩家得 0，而键位映射只处理 1..4，
			//      导致键位从未初始化；此处改为前置自增
			ID = ++setter.char_set.player_ID;
		}
		//移动逻辑
		void move();
	private:
		//本轮输入命令存储
		vector<uint16_t> player_order{};
		//输入键位信息结构体
		struct
		{
			//左移键位
			uint16_t left = 0;
			//右移键位
			uint16_t right = 0;
			//上移键位
			uint16_t rise = 0;
			//下移键位
			uint16_t down = 0;
			//疾跑键位
			uint16_t run = 0;
		}key_map_info;
		//玩家编号存储
		uint8_t ID = 0;
		//输入命令获取
		void order_get(void);
		//键位映射转换
		void key_map_transform(void);
		//移动命令转换
		void order_trans_move(void);
	};

	//AI 角色
	class AI : public Character
	{
	public:
		//构造函数
		AI(const vector<coord_float>& coord) :Character(coord)
		{
			//生成勇锐度（0 - 100）
			grit_level = static_cast<uint8_t>(gen_AI(0, 100));
			//初始化各方向评估水平
			level_store.assign(Set_Chr.move_direct_num, {});
		}
		//移动逻辑
		void move();
	private:
		//随机数生成器（全对象共享）
		static engine::Random_Generator gen_AI;
		//勇锐度
		uint8_t grit_level = 0;
		//精确事件获取标志
		bool is_anything_exact = false;
		//精确坐标同心环存储
		vector<vector<coord_ring>> concentric_ring{};
		//各方向评估水平存储
		vector<block_level> level_store{};
		//探查范围内敌人精确坐标存储
		vector<vector<coord_int>> enemy_group{};
		//探查范围内食物精确坐标存储
		vector<coord_int> food_coord{};
		//探查范围内尸体精确坐标存储
		vector<coord_int> corpse_coord{};

		//敌人出现事件处理
		void incident_ememy_appear(const incident& incident, const int& incident_type);
		//食物出现事件处理
		void incident_food_appear(const incident& incident, const int& incident_type);
		//尸体出现事件处理
		void incident_corpse_appear(const incident& incident, const int& incident_type);
		//快速逼近事件处理
		void incident_apporching_fast(const incident& incident, const int& incident_type);
		//事件处理总函数
		void incident_process(void);
		//勇锐度加权
		void grit_level_weight(void);
		//区块方向转换
		void block_direct_trans(const int& block_direct, int& move_direct_now,
			int& main_direct, int& auxi_direct);
		//移动方向转换
		void move_direct_trans(int& block_direct, const int& move_direct_now);
		//移动方向设置
		void move_direct_set(const int& block_direct);
		//环坐标填充
		void ring_coord_set(const int& ring_index, const int& direct, const int& set_index);
		//环坐标匹配
		void ring_coord_match(const coord_int& subject, const coord_int& object,
			const int& ring_index, int& matched_direct, int& matched_index);
		//同心环建立
		void concentric_ring_build(void);
		//嵌套环建立
		void nested_ring_build(vector<coord_ring>& receiver, const coord_int& center);
		//嵌套环方向比较
		bool nested_ring_dire_comp(const int& chosen_direct, const int& chosen_index,
			const int& now_direct, const int& now_index, const int& ring_index);
		//精确坐标决策
		void exact_coord_decesion(void);
		//粗糙事件决策
		void corase_incident_decesion(void);
	};
}

#endif