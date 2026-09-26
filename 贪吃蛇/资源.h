#ifndef THIS_FOOD_H
#define THIS_FOOD_H

#include "设置系统.h"
#include "通用算法.h"

/*
资源模块

设计来源：旧实现 资源.h / 资源.cpp
落点说明：
<1>旧实现自建 tree_block_data<T>，此处一律改用引擎层 engine::tree_chunk_data<T>
   引擎层该结构体自带 node（区块中心，双精度）与 ptr_data（承载 T）
<2>copy_food_corpse_block 由"指针偷换"改为"缓冲区所有权转移"：
   引擎层叶区块的 T 由 union Node 内部 placement new 构造，非堆指针，
   对其执行 delete 属未定义行为，故只能转移 Source 内部缓冲区
<3>gen_food_block 增加权重表惰性初始化，避免引擎层在任意时刻建叶区块时
   因权重表为空而越界读取
*/

namespace Gluttonous_Snake
{
	//四叉树区块句柄前向声明
	template<typename T> struct tree_manager_handle;

	//叶节点信息结构体
	class Source
	{
	private:
		//静态随机数生成器成员（全对象共享）
		static engine::Random_Generator gen_food;

	public:
		//构造函数
		Source()
		{
			//生成食物
			gen_food_block();
		}
		//析构函数
		~Source()
		{
			delete[] poi_food;
			delete[] poi_corpse;
		}

		//——————食物/尸体操作——————//
	public:
		//食物范围分布信息设置
		static void set_food_info_range(const int& food_num);
		//食物区块分布信息设置
		static void set_food_info_block(const double& food_num);
	private:
		//食物生成权重计算
		static void food_gen_weight(void);
		//相对坐标计算
		void rela_coord_calcu(coord_vector& receiver, const coord_double& node, const coord_int& object);
		//绝对坐标计算
		void abso_coord_calcu(coord_int& receiver, const coord_double& node, const coord_vector& object);
		//食物/尸体信息压缩
		void compress_food_corpse_info(const coord_vector& vector, uint8_t& bits);
		//食物/尸体信息解压
		void decompress_food_corpse_info(coord_vector& vector, const uint8_t& bits);
		//单区块食物生成
		void gen_food_block(void);
	public:
		//单区块尸体生成
		static void gen_corpse_block(engine::tree_chunk_data<Source>* node, const vector<coord_int>& body);
		//单区块食物/尸体复制
		static void copy_food_corpse_block(engine::tree_chunk_data<Source>& receiver,
			engine::tree_chunk_data<Source>& transmiter);
	private:
		//单区块食物/尸体清除
		void delete_food_corpse_block(const uint8_t& type, const uint8_t& num,
			const uint8_t& idex, const uint8_t& compress_mode);
	public:
		//实体进食结果反馈
		static bool is_eat_food(engine::tree_chunk_data<Source>* handle, const coord_int& coord);
		//区块内全部食物/尸体位置信息发送
		static void coord_transmit_all(const uint8_t& type, vector<coord_int>& receiver,
			const engine::tree_chunk_data<Source>* handle);
		//区块内部分食物/尸体位置信息发送
		static void coord_transmit_part(const uint8_t& type, vector<coord_int>& receiver,
			const engine::tree_chunk_data<Source>* handle, const coord_range& range);

	private:
		//食物信息指针
		uint8_t* poi_food = nullptr;
		//尸体信息指针
		uint8_t* poi_corpse = nullptr;
		//食物/尸体数量记录
		uint16_t food_corpse_num = 0;
		//食物/尸体占用内存记录
		uint16_t food_corpse_memory = 0;

		/*/
		<1>poi_food指针：
			该指针用于指向为存储食物分配的内存，一个食物占用八位
			存储方式如下：
			第1位：表示当前食物的横坐标与食物对象的节点横坐标的偏移方向
			1 - 向左偏移；2 - 向右偏移
			第2 - 4位：表示食物横坐标与食物对象的节点横坐标的偏移量
			因单个食物对象为16 * 16区块，所以单侧偏移量上限为8
			第5 - 第8位逻辑参考第1 - 4位

		<2>poi_corpse指针：
			该指针用于存储区块内的尸体（即蛇死去后变成的食物）
			因为尸体往往具有大量聚集的特点，且其本身会触发事件
			所以尸体单独存储是必要的
			该指针没有浪费！
			当区块内不存在尸体时，不为该指针分配内存
			当区块内尸体被吃完后，释放该指针指向的内存
			PS：poi_corpse指针的存储方式与poi_food指针相同

		<3>food_corpse_num：
			该变量用于存储当前食物区块内的食物数量与尸体食物数量
			存储方式如下：
			第1 - 8位：食物数量
			第9 - 16位：尸体食物数量

		<4>food_corpse_memory：
			该变量用于存储当前食物区块内的食物数量与食物占用内存
			存储方式如下：
			第1 - 8位：食物内存数量
			第9 - 16位：尸体食物内存数量

		 PS：因单区块只有256个格子，所以八位即可完整表示
		/**/
	};
}

#endif