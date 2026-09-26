#include"角色.h"

//使用角色类
using Gluttonous_Snake::Character;
//使用玩家视口更新模式枚举
using enum Gluttonous_Snake::char_update_mode;

namespace Gluttonous_Snake
{

//====默认构造函数====//
Character::Character(void)
{}

//====构造函数====//
Character::Character(const vector<coord_float>& coord)
{
	//记录出生坐标
	body = coord;
	//计算初始帧速度与履带节距索引
	frame_speed_calcu();

	//建立履带队列并填充出生位置
	caterpillar_ensure();

	//计算粗略感知视口范围
	view_range_update(COARSE);
	//更新警戒感知范围
	view_range_update(ALERT);
	//计算精确感知视口范围
	view_range_update(EXACT);
	//计算视口分割线
	view_split_line_calcu();

	//计算事件接收间隔
	//初始状态默认启用最高频率接收
	incident_receive_gap(EXACT);
}

//====帧速度计算====//
void Character::frame_speed_calcu(void)
{
	//构造角色及其衍生类时自动读取设置进行更新
	//之后在速度变化或帧率变化时由上级函数调用更新
	move_info.frame_speed = move_info.second_speed / setter.general_set.frametime;

	/*
	履带节距索引计算
	设计说明：节距索引固定基于"非疾跑基准速度"计算
	         疾跑时改为每帧记录两次位置（每次前进 frame_speed/2）
	         故记录密度翻倍而索引间隔不变
	         从而疾跑开闭时蛇身索引不跳变，蛇身长度恒定
	*/
	//非疾跑基准速度存储
	float base_speed = move_info.second_speed;
	//疾跑时恢复为基准速度
	if (move_info.is_run == true)
		base_speed /= 2.0f;
	//计算相邻两节相差的记录次数
	//记录次数须不小于 1，否则蛇身各节坐标将退化重合
	int gap = static_cast<int>(lround(setter.general_set.frametime / base_speed));
	if (gap < 1)
		gap = 1;
	caterpillar_queue.gap_index_next_body = gap;
}

//====蛇身距离计算====//
double Character::distance_calcu(const coord_float& subject, const coord_float& object)
{
	//X轴距离存储
	double dx = subject.X - object.X;
	//Y轴距离存储
	double dy = subject.Y - object.Y;
	//返回蛇身距离
	return sqrt(dx * dx + dy * dy);
}

//====履带队列容量确保====//
void Character::caterpillar_ensure(void)
{
	//简化表示路径
	auto& queue = caterpillar_queue;

	//计算所需容量：蛇身节数 × 节距 + 余量
	size_t needed = static_cast<size_t>(queue.gap_index_next_body) * body.size() + 64;
	//当前容量已足够则无需扩容
	if (queue.pos.empty() == false && queue.pos.size() >= needed)
		return;

	//计算新的 2 的幂容量
	size_t new_capacity = 64;
	while (new_capacity < needed)
		new_capacity <<= 1;

	//记录旧容量与旧掩码
	size_t old_capacity = queue.pos.size();

	//以蛇头坐标填充新缓冲（尚无可读历史时退化为蛇头坐标）
	vector<coord_float> fresh(new_capacity, body.front());

	//迁移旧缓冲中仍可能被读取的历史位置
	//迁移范围：最近 old_capacity 次记录
	if (old_capacity > 0)
	{
		//旧掩码
		size_t old_mask = old_capacity - 1;
		//迁移起点绝对索引
		int64_t begin = queue.head_index > static_cast<int64_t>(old_capacity)
			? queue.head_index - static_cast<int64_t>(old_capacity) : 0;
		for (int64_t index = begin; index < queue.head_index; index++)
			fresh[index & (new_capacity - 1)] = queue.pos[index & old_mask];
	}

	//继承新缓冲
	queue.pos.swap(fresh);
}

//====履带队列指定节坐标读取====//
coord_float Character::caterpillar_pos_get(const int& body_index) const
{
	//简化表示路径
	const auto& queue = caterpillar_queue;

	//尚无历史数据时退化为蛇头坐标
	if (queue.pos.empty() == true)
		return body.front();

	//计算目标记录绝对索引
	int64_t index = queue.head_index - 1 -
		static_cast<int64_t>(body_index) * queue.gap_index_next_body;
	//索引为负说明历史尚未积累到该节，退化为蛇头坐标
	if (index < 0)
		return body.front();

	//按环形缓冲掩码读取
	return queue.pos[index & static_cast<int64_t>(queue.pos.size() - 1)];
}

//====视口范围更新====//
void Character::view_range_update(const char_update_mode& mode)
{
	//视口范围大小存储
	int size = 0;
	//更新对象指针
	coord_range* view = nullptr;

	//若为粗略感知范围计算
	if (mode == COARSE)
	{
		//粗略感知范围大小为当前移动速度的 10 倍
		size = static_cast<int>(move_info.second_speed * 10);
		view = &coarse_sense_range;
	}
	//若为警戒感知范围计算
	else if (mode == ALERT)
	{
		//警戒感知范围大小为当前移动速度的 1 倍
		size = static_cast<int>(move_info.second_speed * 1);
		view = &alert_sense_range;
	}
	//若为精确感知范围计算
	else if (mode == EXACT)
	{
		//精确感知范围大小为当前移动速度的 1 倍
		size = static_cast<int>(move_info.second_speed * 1);
		view = &exact_sense_range;
	}
	else
		return;

	//若当前处于疾跑
	//则收缩感知范围
	if (move_info.is_run == true)
		size /= 2;

	//当前蛇头整数坐标
	coord_int head = to_int(body.front());

	view->left = head.X - (size / 2);
	view->right = head.X + (size / 2);
	view->up = head.Y + (size / 2);
	view->down = head.Y - (size / 2);
}

//====视口分割线计算====//
void Character::view_split_line_calcu(void)
{
	//简化表示路径
	auto& head = body.front();
	//使用粗略感知范围作为视口大小
	auto& range = coarse_sense_range;

	//若当前尚未初始化则进行初始化
	if (view_split_line.size() < Set_Inc.View_Split_Line_Num)
		view_split_line.assign(Set_Inc.View_Split_Line_Num, {});

	//计算视口四分之一边长
	float quarter = (range.right - range.left + 1) * 0.25f;

	/*
	设计说明：旧实现把 8 条四等分线写入仅 4 个名字（相互覆盖），且把斜率阈值常量
	         当作数组下标使用（越界），属旧实现缺陷
	         本实现按 0..7 依次存放 8 条线，供渲染与方向判定按索引读取
	*/

	//北边靠近西角点的四等分点切割线
	view_split_line[Set_Inc.View_Line_North_Left] = (range.up - head.Y) /
		(range.left + quarter - head.X);
	//北边靠近东角点的四等分点切割线
	view_split_line[Set_Inc.View_Line_North_Right] = (range.up - head.Y) /
		(range.right - quarter - head.X);
	//东边靠近北角点的四等分点切割线
	view_split_line[Set_Inc.View_Line_East_Up] = (range.up - quarter - head.Y) /
		(range.right - head.X);
	//东边靠近南角点的四等分点切割线
	view_split_line[Set_Inc.View_Line_East_Down] = (range.down + quarter - head.Y) /
		(range.right - head.X);
	//南边靠近东角点的四等分点切割线
	view_split_line[Set_Inc.View_Line_South_Right] = (range.down - head.Y) /
		(range.right - quarter - head.X);
	//南边靠近西角点的四等分点切割线
	view_split_line[Set_Inc.View_Line_South_Left] = (range.down - head.Y) /
		(range.left + quarter - head.X);
	//西边靠近南角点的四等分点切割线
	view_split_line[Set_Inc.View_Line_West_Down] = (range.down + quarter - head.Y) /
		(range.left - head.X);
	//西边靠近北角点的四等分点切割线
	view_split_line[Set_Inc.View_Line_West_Up] = (range.up - quarter - head.Y) /
		(range.left - head.X);
}

//====事件接收间隔计算====//
void Character::incident_receive_gap(const char_update_mode& mode)
{
	//若本轮未接收到任何事件
	if (mode == char_update_mode::NONE)
	{
		//重新计算事件接受间隔
		//每行动0.5格接受一次事件
		incident_info.receive_gap = static_cast<int>(2.0 / move_info.frame_speed);
	}
	//若本轮最高只接收到粗糙事件
	else if (mode == char_update_mode::COARSE)
	{
		//重新计算事件接受间隔
		//每行动0.5格接受一次事件
		incident_info.receive_gap = static_cast<int>(1.5 / move_info.frame_speed);
	}
	//若本轮最高只接收到警戒事件
	else if (mode == char_update_mode::ALERT)
	{
		//重新计算事件接受间隔
		//每行动0.5格接受一次事件
		incident_info.receive_gap = static_cast<int>(1.0 / move_info.frame_speed);
	}
	//若本轮接收到精确事件
	else if (mode == char_update_mode::EXACT)
	{
		//重新计算事件接受间隔
		//每行动0.5格接受一次事件
		incident_info.receive_gap = static_cast<int>(0.5 / move_info.frame_speed);
	}

	//接收间隔至少为 1 帧，否则事件接收节奏失去意义
	if (incident_info.receive_gap < 1)
		incident_info.receive_gap = 1;
}

//====蛇身坐标更新====//
void Character::coord_update(void)
{
	//简化表示路径
	auto& queue = caterpillar_queue;

	//确保履带队列容量足够（成长后可能不足）
	caterpillar_ensure();

	//当前移动方向的单位位移向量
	coord_int offset = direct_offset(direct_compose(move_direct.main, move_direct.auxi));

	/*
	设计说明：疾跑时单帧位移被拆分为两次记录
	         每次前进 frame_speed/2
	         故相邻两次记录间距与非疾跑一致
	         配合固定节距索引，蛇身长度恒定且无跳变
	*/
	//本帧坐标记录次数
	int store_time = (move_info.is_run == true) ? 2 : 1;
	//单次记录的位移步长
	float step = move_info.frame_speed / store_time;
	//当前缓冲掩码
	int64_t mask = static_cast<int64_t>(queue.pos.size() - 1);

	//蛇头按步长前进并记录位置
	for (int store = 0; store < store_time; store++)
	{
		//蛇头坐标前进
		body.front().X += offset.X * step;
		body.front().Y += offset.Y * step;
		//记录蛇头位置
		queue.pos[queue.head_index & mask] = body.front();
		//记录总数自增
		queue.head_index++;
	}

	//蛇身各节由履带历史坐标还原
	for (int body_index = 1; body_index < body.size(); body_index++)
		body[body_index] = caterpillar_pos_get(body_index);
}

//====能量累计与成长处理====//
void Character::energe_grow(void)
{
	//能量存储加1
	energe_info.energe += 1;
	//若能量存储到达身体增长要求
	if (energe_info.energe >= energe_info.energe_conv)
	{
		//能量储备扣除增长所需
		energe_info.energe -= energe_info.energe_conv;
		//身体长度增加1
		body.push_back(body.back());
		//确保履带队列容量足够
		//成长无需重算索引，闪烁根因由此消除
		caterpillar_ensure();
	}
}

}