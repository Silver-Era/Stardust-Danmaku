#include"资源.h"

//使用资源类
using Gluttonous_Snake::Source;
//使用资源压缩编码常量表
using Gluttonous_Snake::Set_Soc;
//使用通用常量表
using Gluttonous_Snake::Set_Gen;
//使用全局设置实例
using Gluttonous_Snake::setter;
//使用相对位移向量
using Gluttonous_Snake::coord_vector;
//使用坐标类型别名
using Gluttonous_Snake::coord_int;
using Gluttonous_Snake::coord_double;
using Gluttonous_Snake::coord_range;
//静态随机数生成器定义
engine::Random_Generator Source::gen_food;

//====食物范围分布信息设置====//
void Source::set_food_info_range(const int& food_num)
{
	//简化表示路径
	auto& food_info = setter.source_set.food_info;

	//设置相关信息 
	food_info.num_range = food_num;
	//计算区块总数量
	int block_num = (food_info.range_size / food_info.block_size) * (food_info.range_size / food_info.block_size);
	//计算区块平均食物数量
	food_info.num_block = (double)food_num / block_num;
	//生成食物生成权重
	food_gen_weight();
}

//====食物区块分布信息设置====//
void Source::set_food_info_block(const double& food_num)
{
	//简化表示路径
	auto& food_info = setter.source_set.food_info;

	//设置相关信息 
	food_info.num_block = food_num;
	//生成食物生成权重
	food_gen_weight();
}

//====食物生成权重计算====//
void Source::food_gen_weight(void)
{
	//简化表示路径
	auto& food_info = setter.source_set.food_info;

	//二项分布结果存储
	double result_store{};

	//构造足量元素
	food_info.weight_store.assign(food_info.num_block_up + 1, {});

	//计算单次二项分布实验食物生成成功概率
	//公式:E = np
	double probability = food_info.num_block / food_info.num_block_up;
	//若概率大于等于一则直接设置特殊权重
	if (probability >= 1)
	{
		food_info.weight_store[food_info.num_block_up] += food_info.weight_all;
		return;
	}

	//计算权重分布
	for (int weight_time = 0; weight_time <= food_info.num_block_up; weight_time++)
	{
		//计算二项分布概率
		bino_distr_calcu(food_info.num_block_up, weight_time,
			probability, result_store);
		//乘大数加权
		food_info.weight_store[weight_time] = result_store * food_info.weight_all;
	}
}

//====相对坐标计算====//
void Source::rela_coord_calcu(coord_vector& receiver, const coord_double& node, const coord_int& object)
{
	//计算X轴坐标偏移量
	//区块中心为半整数，格子坐标为整数
	//故此处小数部分恰好为0.5，取整后落回格子坐标自身
	receiver.X_stlen = (int)(object.X - node.X);
	//若相对坐标为正数
	if (receiver.X_stlen > 0)
	{
		receiver.X_direct = Set_Soc.positive;
	}
	//若相对坐标为负数 
	else
	{
		receiver.X_stlen *= -1;
		receiver.X_direct = Set_Soc.negative;
	}

	//计算Y轴坐标偏移量
	receiver.Y_stlen = (int)(object.Y - node.Y);
	//若相对坐标为正数
	if (receiver.Y_stlen > 0)
	{
		receiver.Y_direct = Set_Soc.positive;
	}
	//若相对坐标为负数 
	else
	{
		receiver.Y_stlen *= -1;
		receiver.Y_direct = Set_Soc.negative;
	}
}

//====绝对坐标计算====//
void Source::abso_coord_calcu(coord_int& receiver, const coord_double& node, const coord_vector& object)
{
	//若X轴为正向偏移
	if (object.X_direct == Set_Soc.positive)
		receiver.X = (int)(node.X + (object.X_stlen + Set_Soc.align_displace));
	//若X轴为负向偏移
	else
		receiver.X = (int)(node.X - (object.X_stlen + Set_Soc.align_displace));
	//若Y轴为正向偏移
	if (object.Y_direct == Set_Soc.positive)
		receiver.Y = (int)(node.Y + (object.Y_stlen + Set_Soc.align_displace));
	//若Y轴为负向偏移
	else
		receiver.Y = (int)(node.Y - (object.Y_stlen + Set_Soc.align_displace));
}

//====食物/尸体信息压缩====//
void Source::compress_food_corpse_info(const coord_vector& vector, uint8_t& bits)
{
	//设置偏移方向
	bit_set(bits, Set_Soc.X_displace_direct, Set_Soc.X_displace_direct, vector.X_direct);
	//设置偏移量
	bit_set(bits, Set_Soc.X_displace_stlen_begin, Set_Soc.X_displace_stlen_end, vector.X_stlen);

	//设置偏移方向
	bit_set(bits, Set_Soc.Y_displace_direct, Set_Soc.Y_displace_direct, vector.Y_direct);
	//设置偏移量
	bit_set(bits, Set_Soc.Y_displace_stlen_begin, Set_Soc.Y_displace_stlen_end, vector.Y_stlen);
}

//====食物/尸体信息解压====//
void Source::decompress_food_corpse_info(coord_vector& vector, const uint8_t& bits)
{
	//计算X轴偏移量
	vector.X_stlen = bit_calcu(bits, Set_Soc.X_displace_stlen_begin, Set_Soc.X_displace_stlen_end);
	//计算X轴偏移方向
	vector.X_direct = bit_calcu(bits, Set_Soc.X_displace_direct);

	//计算Y轴偏移量
	vector.Y_stlen = bit_calcu(bits, Set_Soc.Y_displace_stlen_begin, Set_Soc.Y_displace_stlen_end);
	//计算Y轴偏移方向
	vector.Y_direct = bit_calcu(bits, Set_Soc.Y_displace_direct);
}

//====单区块食物生成====//
void Source::gen_food_block(void)
{
	//简化表示路径
	auto& food_info = setter.source_set.food_info;

	//若权重表尚未建立则先行建立
	//引擎层叶区块可在任意时刻创建，故此处必须自足
	if (food_info.weight_store.empty())
		food_gen_weight();

	//当前区块食物数量存储
	int food_num = 0;
	//本次食物生成权重存储
	int64_t weight = gen_food(1, static_cast<int64_t>(food_info.weight_all));
	//计算当前区块食物生成数量
	//注意：必须先行判断下标合法性，否则最后一轮会越界读取权重表
	for (int calcu_time = 0;
		calcu_time < static_cast<int>(food_info.weight_store.size()) &&
		(weight -= food_info.weight_store[calcu_time]) > 0;
		calcu_time++)
	{
		food_num++;
	}
	//设置当前区块食物数量信息
	bit_set(food_corpse_num, Set_Soc.food_num_memory_begin, Set_Soc.food_num_memory_end, food_num);
	//分配相应食物内存
	poi_food = new(std::nothrow) uint8_t[food_num];
	//若内存分配失败则返回
	if (poi_food == nullptr)
	{
		//重置当前区块食物数量信息
		bit_set(food_corpse_num, Set_Soc.food_num_memory_begin, Set_Soc.food_num_memory_end, Set_Gen.None_Count);
		return;
	}
	//设置当前区块食物内存信息
	bit_set(food_corpse_memory, Set_Soc.food_num_memory_begin, Set_Soc.food_num_memory_end, food_num);

	//当前食物相对坐标存储
	coord_vector food_pos{};
	//检测食物相对坐标存储
	coord_vector exam_pos{};
	//检测标志
	bool is_pos_same = false;

	//食物位置生成
	for (int gen_time = 0; gen_time < food_num; gen_time++)
	{
		//生成X轴偏移量
		food_pos.X_stlen = (int)gen_food(Set_Soc.displace_least, Set_Soc.displace_most);
		//生成X轴位移方向
		food_pos.X_direct = (int)gen_food(Set_Soc.negative, Set_Soc.positive);
		//生成Y轴偏移量
		food_pos.Y_stlen = (int)gen_food(Set_Soc.displace_least, Set_Soc.displace_most);
		//生成Y轴位移方向
		food_pos.Y_direct = (int)gen_food(Set_Soc.negative, Set_Soc.positive);

		//重置标记
		is_pos_same = false;

		//检测该坐标是否已经存在食物
		for (int exam_time = 0; exam_time < gen_time; exam_time++)
		{
			//解压当前位置食物信息
			decompress_food_corpse_info(exam_pos, poi_food[exam_time]);
			//若位移方式相同则重新生成
			if (food_pos == exam_pos)
			{
				//标记坐标重叠
				is_pos_same = true;
				break;
			}
		}

		//若当前坐标已经存在食物
		if (is_pos_same == true)
		{
			//提前自减抵消循环末尾自增
			gen_time--;
			//重置循环
			continue;
		}

		//食物信息压缩
		compress_food_corpse_info(food_pos, poi_food[gen_time]);
	}

	//将食物位置按照降序排列
	sort(poi_food, poi_food + food_num, greater());
}

//====单区块尸体生成=====//
void Source::gen_corpse_block(engine::tree_chunk_data<Source>* node, const vector<coord_int>& body)
{
	//若指针为空则直接返回
	if (node == nullptr)
		return;

	//简化表示路径
	auto& data = node->ptr_data;
	//若资源对象指针为空则直接返回
	if (data == nullptr)
		return;

	//当前尸体相对坐标存储
	coord_vector corpse_pos_now = { 0,0 };
	//全部尸体相对坐标存储
	vector<coord_vector> corpse_pos_all{};

	//计算尸体区块内分布
	for (int screen_time = 0; screen_time < body.size(); screen_time++)
	{
		//简化表示路径
		auto& coord = body[screen_time];

		//计算尸体相对坐标
		data->rela_coord_calcu(corpse_pos_now, node->node, coord);

		//若尸体坐标位于区块内则进行记录
		//int值存在自动截断故此处能够正确处理
		if (corpse_pos_now.X_stlen <= Set_Soc.displace_most &&
			corpse_pos_now.Y_stlen <= Set_Soc.displace_most)
		{
			corpse_pos_all.push_back(corpse_pos_now);
		}
	}

	//若本区块内无尸体则直接返回
	//符合"区块内不存在尸体时不为尸体指针分配内存"的设计
	if (corpse_pos_all.empty())
		return;

	//若尚未分配内存则分配足量内存
	if (data->poi_corpse == nullptr)
	{
		data->poi_corpse = new(std::nothrow) uint8_t[corpse_pos_all.size()];
		//若内存分配失败则直接返回
		if (data->poi_corpse == nullptr)
			return;
		//记录尸体占用内存
		bit_set(data->food_corpse_memory, Set_Soc.corpse_num_memory_begin,
			Set_Soc.corpse_num_memory_end, corpse_pos_all.size());
	}
	//若已经分配内存则检查剩余内存是否足够
	else
	{
		//当前区块尸体数量存储
		int now_corpse_num = bit_calcu(data->food_corpse_num,
			Set_Soc.corpse_num_memory_begin, Set_Soc.corpse_num_memory_end);
		//当前区块尸体内存存储
		int now_corpse_memory = bit_calcu(data->food_corpse_memory,
			Set_Soc.corpse_num_memory_begin, Set_Soc.corpse_num_memory_end);
		//若剩余内存不够本次尸体生成则分配内存
		if (now_corpse_memory - now_corpse_num < corpse_pos_all.size())
		{
			//分配内存
			uint8_t* poi_temp = new(std::nothrow) uint8_t[now_corpse_memory + corpse_pos_all.size()];
			//若内存分配失败则直接返回
			if (poi_temp == nullptr)
				return;
			//记录尸体占用内存
			bit_set(data->food_corpse_memory, Set_Soc.corpse_num_memory_begin,
				Set_Soc.corpse_num_memory_end, now_corpse_memory + corpse_pos_all.size());
			//若内存分配成功则转移数据
			copy(data->poi_corpse, data->poi_corpse + now_corpse_num, poi_temp);
			//销毁原指针并继承新指针
			delete[] data->poi_corpse;
			data->poi_corpse = poi_temp;
		}
	}

	//记录当前尸体数量 
	int now_corpse_num = bit_calcu(data->food_corpse_num,
		Set_Soc.corpse_num_memory_begin, Set_Soc.corpse_num_memory_end);
	//开始生成尸体
	for (int gen_time = 0; gen_time < corpse_pos_all.size(); gen_time++)
	{
		//尸体信息压缩
		data->compress_food_corpse_info
		(corpse_pos_all[gen_time], data->poi_corpse[gen_time + now_corpse_num]);
	}
	//记录尸体数量
	bit_set(data->food_corpse_num,
		Set_Soc.corpse_num_memory_begin, Set_Soc.corpse_num_memory_end, now_corpse_num + corpse_pos_all.size());

	//将尸体位置按照降序排列
	sort(data->poi_corpse, data->poi_corpse + now_corpse_num + corpse_pos_all.size(), greater());
}

//====单区块食物/尸体复制====//
void Source::copy_food_corpse_block(engine::tree_chunk_data<Source>& receiver,
	engine::tree_chunk_data<Source>& transmiter)
{
	//新旧区块资源对象指针有效性检查
	if (receiver.ptr_data == nullptr || transmiter.ptr_data == nullptr)
		return;

	//接收区块资源对象
	auto* receive_data = receiver.ptr_data;
	//迁移区块资源对象
	auto* transmit_data = transmiter.ptr_data;

	/*
	设计说明：
	引擎层叶区块的 T 由 union Node 内部 placement new 构造
	并非堆上对象，故不可对其执行 delete
	此处只能转移 Source 内部的资源缓冲区所有权
	接收区块原有缓冲区（建叶时自动生成的食物）先释放
	接收区块的 node 由引擎层稳定查询按 64 位范围精确给出
	较迁移区块更精确，故不复制迁移区块的 node
	*/
	delete[] receive_data->poi_food;
	delete[] receive_data->poi_corpse;
	receive_data->poi_food = nullptr;
	receive_data->poi_corpse = nullptr;

	//接管迁移区块的资源缓冲区
	receive_data->poi_food = transmit_data->poi_food;
	receive_data->poi_corpse = transmit_data->poi_corpse;
	receive_data->food_corpse_num = transmit_data->food_corpse_num;
	receive_data->food_corpse_memory = transmit_data->food_corpse_memory;

	//置空迁移区块指针与计数，避免其析构时重复释放
	transmit_data->poi_food = nullptr;
	transmit_data->poi_corpse = nullptr;
	transmit_data->food_corpse_num = 0;
	transmit_data->food_corpse_memory = 0;
}

//====单区块食物/尸体清除====//
void Source::delete_food_corpse_block(const uint8_t& type, const uint8_t& num,
	const uint8_t& idex, const uint8_t& compress_mode)
{
	if (type == Set_Soc.food_type)
	{
		//清除食物信息
		poi_food[idex] = Set_Gen.None_Count;
		//将原有数据左移
		for (int move_now = idex, move_time = num;
			move_now < move_time - 1; move_now++)
			poi_food[move_now] = poi_food[move_now + 1];
		//更新食物数量信息
		bit_set(food_corpse_num, Set_Soc.food_num_memory_begin, Set_Soc.food_num_memory_end, num - 1);
	}
	else if (type == Set_Soc.corpse_type)
	{
		//清除尸体信息
		poi_corpse[idex] = Set_Gen.None_Count;
		//将原有数据左移
		for (int move_now = idex, move_time = num;
			move_now < move_time - 1; move_now++)
			poi_corpse[move_now] = poi_corpse[move_now + 1];
		//更新尸体数量信息
		bit_set(food_corpse_num, Set_Soc.corpse_num_memory_begin, Set_Soc.corpse_num_memory_end, num - 1);
	}
}

//====进食结果反馈====//
bool Source::is_eat_food(engine::tree_chunk_data<Source>* handle, const coord_int& coord)
{
	//若句柄为空则直接返回
	if (handle == nullptr || handle->ptr_data == nullptr)
		return false;

	//简化表示路径
	auto& data = handle->ptr_data;
	auto& node = handle->node;

	//若蛇头已离开本区块则直接返回
	//区块中心为半整数坐标
	//故需对其粒度
	if (coord.X > (node.X + Set_Soc.displace_most + Set_Soc.align_displace) ||
		coord.X < (node.X - Set_Soc.displace_most - Set_Soc.align_displace) ||
		coord.Y > (node.Y + Set_Soc.displace_most + Set_Soc.align_displace) ||
		coord.Y < (node.Y - Set_Soc.displace_most - Set_Soc.align_displace))
	{
		//返回未进食食物
		return false;
	}
	else
	{
		//相对蛇头坐标存储
		coord_vector rela_coord{};

		//计算蛇头相对坐标
		data->rela_coord_calcu(rela_coord, node, coord);

		//当前食物个数计算
		uint8_t food_num_now = (uint8_t)bit_calcu(data->food_corpse_num,
			Set_Soc.food_num_memory_begin, Set_Soc.food_num_memory_end);
		//当前尸体个数计算
		uint8_t corpse_num_now = (uint8_t)bit_calcu(data->food_corpse_num,
			Set_Soc.corpse_num_memory_begin, Set_Soc.corpse_num_memory_end);

		//位压缩方式存储
		uint8_t copress_mode = 0;
		//压缩位移信息
		data->compress_food_corpse_info(rela_coord, copress_mode);

		//二分查找筛选蛇头坐标是否存在食物
		//显式给出投影参数以选定引擎层的迭代器重载，避免与容器重载二义
		int index = binary_search(data->poi_food, data->poi_food + food_num_now, copress_mode,
			greater(), std::identity{});
		//若返回索引为-1则未进食食物
		if (index == -1)
		{
			//检测是否进食尸体
			index = binary_search(data->poi_corpse, data->poi_corpse + corpse_num_now, copress_mode,
				greater(), std::identity{});
			//若返回索引为-1则未进食尸体
			if (index == -1)
				return false;
			else
			{
				//删除尸体
				data->delete_food_corpse_block(Set_Soc.corpse_type, corpse_num_now, index, copress_mode);
				//返回进食尸体
				return true;
			}
		}
		else
		{
			//删除食物
			data->delete_food_corpse_block(Set_Soc.food_type, food_num_now, index, copress_mode);
			//返回进食食物
			return true;
		}
	}
}

//====区块内全部食物/尸体位置信息发送====//
void Source::coord_transmit_all(const uint8_t& type, vector<coord_int>& receiver,
	const engine::tree_chunk_data<Source>* handle)
{
	//检查传入的四叉树信息指针是否有效
	if (!handle)
		return;
	//检查资源对象指针是否有效
	if (!handle->ptr_data)
		return;

	//取出当前区块的资源对象指针
	//方便后续调用成员函数
	auto* source = handle->ptr_data;

	//获取食物/尸体数量
	int food_corpse_num = 0;
	//若为食物坐标读取模式
	if (type == Set_Soc.food_type)
	{
		food_corpse_num = bit_calcu(source->food_corpse_num,
			Set_Soc.food_num_memory_begin, Set_Soc.food_num_memory_end);
	}
	//若为尸体坐标读取模式
	else if (type == Set_Soc.corpse_type)
	{
		food_corpse_num = bit_calcu(source->food_corpse_num,
			Set_Soc.corpse_num_memory_begin, Set_Soc.corpse_num_memory_end);
	}

	//若食物/尸体数量为零则直接返回
	if (food_corpse_num == 0)
		return;

	//预分配足量内存
	receiver.reserve(receiver.size() + food_corpse_num);
	//食物/尸体相对坐标存储
	coord_vector vector;
	//食物/尸体绝对坐标存储
	coord_int food_corpse_pos{};
	//食物/尸体编码方式存储
	uint8_t code = Set_Gen.None_Count;

	//遍历每一个食物/尸体的压缩编码
	for (int decompress_time = 0; decompress_time < food_corpse_num; decompress_time++)
	{
		//简化表示路径
		if (type == Set_Soc.food_type)
			code = source->poi_food[decompress_time];
		else if (type == Set_Soc.corpse_type)
			code = source->poi_corpse[decompress_time];

		//解压偏移量及方向信息
		source->decompress_food_corpse_info(vector, code);
		//计算食物绝对坐标
		source->abso_coord_calcu(food_corpse_pos, handle->node, vector);
		//将绝对坐标存入接收数组
		receiver.push_back(food_corpse_pos);
	}
}

//====区块内部分食物/尸体位置信息发送（范围筛选）====//
void Source::coord_transmit_part(const uint8_t& type, vector<coord_int>& receiver,
	const engine::tree_chunk_data<Source>* handle, const coord_range& range)
{
	//检查传入的四叉树信息指针是否有效
	if (!handle)
		return;
	//检查资源对象指针是否有效
	if (!handle->ptr_data)
		return;

	//取出当前区块的资源对象指针
	//方便后续调用成员函数
	auto* data = handle->ptr_data;

	//获取食物/尸体数量
	int food_corpse_num = 0;
	//若为食物坐标读取模式
	if (type == Set_Soc.food_type)
	{
		food_corpse_num = bit_calcu(data->food_corpse_num,
			Set_Soc.food_num_memory_begin, Set_Soc.food_num_memory_end);
	}
	//若为尸体坐标读取模式
	else if (type == Set_Soc.corpse_type)
	{
		food_corpse_num = bit_calcu(data->food_corpse_num,
			Set_Soc.corpse_num_memory_begin, Set_Soc.corpse_num_memory_end);
	}

	//若食物/尸体数量为零则直接返回
	if (food_corpse_num == 0)
		return;

	//预分配足量内存
	receiver.reserve(receiver.size() + food_corpse_num);
	//食物/尸体相对坐标存储
	coord_vector vector;
	//食物/尸体绝对坐标存储
	coord_int food_corpse_pos{};
	//食物/尸体编码方式存储
	uint8_t code = Set_Gen.None_Count;

	//遍历每一个食物/尸体的压缩编码
	for (int decompress_time = 0; decompress_time < food_corpse_num; decompress_time++)
	{
		//简化表示路径
		if (type == Set_Soc.food_type)
			code = data->poi_food[decompress_time];
		else if (type == Set_Soc.corpse_type)
			code = data->poi_corpse[decompress_time];

		//解压偏移量及方向信息
		data->decompress_food_corpse_info(vector, code);
		//计算食物绝对坐标
		data->abso_coord_calcu(food_corpse_pos, handle->node, vector);
		//若食物坐标位于筛选范围内则放入接收数组
		if (food_corpse_pos.X >= range.left &&
			food_corpse_pos.X <= range.right &&
			food_corpse_pos.Y >= range.down &&
			food_corpse_pos.Y <= range.up)
			//将绝对坐标存入接收数组
			receiver.push_back(food_corpse_pos);
	}
}