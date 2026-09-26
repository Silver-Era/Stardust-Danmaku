#ifndef THIS_PUBLIC_TYPES_H
#define THIS_PUBLIC_TYPES_H

#include "前置头文件包含.h"

/*
公共类型
统一约定业务层各模块之间的数据交换格式

设计来源：旧实现 公共命名空间使用.h / 总函数及宏或枚举声明.h
落点说明：
<1>坐标类型不再自建，统一复用引擎层 engine::Point2 / engine::Rect2
<2>旧实现缺失的角色/事件/资源枚举与结构体在此一次性补齐
<3>命名空间统一为 Gluttonous_Snake，彻底不出现悬空 snake
*/

namespace Gluttonous_Snake
{
	//角色类前向声明（char_info 需要持有其指针）
	class Character;

	//========================================================================
	// 一、坐标类型（复用引擎层模板，仅做业务别名）
	//========================================================================

	//整数坐标
	using coord_int = engine::Point2i;
	//双精度浮点坐标
	using coord_double = engine::Point2d;
	//单精度浮点坐标
	using coord_float = engine::Point2<float>;
	//整数范围
	using coord_range = engine::Rect2i;

	//========================================================================
	// 二、资源相对位移向量
	//    用于食物/尸体的八位压缩编码中间量
	//========================================================================

	//相对位移向量
	struct coord_vector
	{
		//横向偏移强度（格）
		int X_stlen = 0;
		//纵向偏移强度（格）
		int Y_stlen = 0;
		//横向偏移方向（Set_Soc.positive / Set_Soc.negative）
		int X_direct = 0;
		//纵向偏移方向（Set_Soc.positive / Set_Soc.negative）
		int Y_direct = 0;

		//等于运算符重载：用于生成阶段的位置去重
		bool operator==(const coord_vector& other) const
		{
			return X_stlen == other.X_stlen && Y_stlen == other.Y_stlen &&
				X_direct == other.X_direct && Y_direct == other.Y_direct;
		}
		//不等于运算符重载
		bool operator!=(const coord_vector& other) const
		{
			return !(*this == other);
		}
	};

	//========================================================================
	// 三、角色相关枚举
	//========================================================================

	//角色类型
	//说明：旧实现 char_sort 以 TYPE_NONE 表示"未归类"，故补该取值
	enum char_type
	{
		//未归类
		TYPE_NONE = -1,
		//玩家角色
		TYPE_PLAYER,
		//AI 角色
		TYPE_AI
	};

	//角色创建模式
	enum char_create_mode
	{
		//创建玩家
		CREATE_PLAYER,
		//创建 AI
		CREATE_AI
	};

	//角色感知/更新档位
	enum class char_update_mode
	{
		//无感知
		NONE = 0,
		//粗略感知
		COARSE = 1,
		//警戒感知
		ALERT = 2,
		//精确感知
		EXACT = 3
	};

	//资源分发模式
	enum class incident_mode
	{
		//食物
		FOOD,
		//尸体
		CORPSE
	};

	//同心环对象类型
	enum class ring_obj
	{
		//空
		NONE = 0,
		//敌人
		ENEMY,
		//食物
		FOOD,
		//尸体
		CORPSE
	};

	//角色信息单元（角色指针 + 角色类型）
	struct char_info
	{
		//角色实体指针
		Character* entity = nullptr;
		//角色类型
		char_type type = TYPE_AI;
	};

	//角色分组信息
	//角色按"蛇头所属四叉树"分组，组内角色两两进行碰撞/敌人事件比较
	struct char_group_info
	{
		//组内角色集合
		vector<char_info> group{};
		//本组所属四叉树编号（从 1 开始，0 为无效标记）
		uint16_t direct_tree_ID = 0;

		//重置分组归属（供二分查找前临时构造使用）
		void reset(uint16_t tree_ID)
		{
			direct_tree_ID = tree_ID;
		}
	};

	//四叉树合并反馈信息
	//说明：旧实现使用该类型但从未定义（旧 四叉树管理器.h 为空壳），属缺失补齐
	struct merge_feedback
	{
		//被合并的旧四叉树编号（每 4 个连续元素为一组，对应一棵新树）
		vector<uint16_t> old_tree_ID{};
		//合并后产生的新四叉树编号（与旧编号分组一一对应）
		vector<uint16_t> new_tree_ID{};
	};

	//========================================================================
	// 四、事件结构体
	//    事件采用位压缩存储于 main 中，位段划分见 设置系统.h Set_Inc
	//========================================================================

	//事件单元
	struct incident
	{
		//位压缩事件主体
		//bit 0 - 3  ：事件类型
		//bit 4 - 6  ：事件方向
		//bit 7 - 8  ：感知距离档位
		//bit 9 - 12 ：同方向尸体数量
		//bit 13 - 20：其余实体蛇身节数
		//bit 21     ：其余实体蛇身完整性
		//bit 22     ：其余实体蛇头可见性
		uint32_t main = 0;
		//事件精确负载：精确感知档位（EXACT）事件的坐标集合
		//说明：旧实现使用该字段但从未定义，属缺失补齐
		vector<coord_int> auxi{};
	};

	//========================================================================
	// 五、AI 同心环辅助结构体
	//========================================================================

	//同心环单元：某方向、某环上的坐标序列与对象类型序列
	struct coord_ring
	{
		//该方向该环上的坐标集合
		vector<coord_int> coord{};
		//该方向该环上的对象类型集合（与 coord 一一对应）
		vector<ring_obj> type{};
	};

	//方向评估水平（危险度越高越应回避，价值度越高越应趋近）
	struct block_level
	{
		//危险水平
		float danger = 0.0f;
		//价值水平
		float value = 0.0f;
		//可行水平（价值减危险）
		//说明：旧实现使用 level_store[i].go 但结构体缺该字段，属缺失补齐
		float go = 0.0f;
	};

	//========================================================================
	// 六、四叉树管理器句柄（业务层自建）
	//    引擎层 tree_record 不携带编号，业务层自行维护编号映射
	//========================================================================

	//四叉树句柄：编号 + 区块数据指针
	//所有权说明：ptr_data 由引擎在查询时 new 出，必须由调用方 delete
	//故本句柄为持有型：析构释放区块、禁止拷贝、允许移动
	template<typename T>
	struct tree_manager_handle
	{
		//四叉树编号（从 1 开始，0 为无效标记）
		uint16_t ID = 0;
		//查找目标区块（持有所有权）
		engine::tree_chunk_data<T>* ptr_data = nullptr;

		//默认构造
		tree_manager_handle() = default;
		//构造：直接接管区块所有权
		tree_manager_handle(const uint16_t& id, engine::tree_chunk_data<T>* ptr)
		{
			ID = id;
			ptr_data = ptr;
		}
		//析构：释放所持区块
		~tree_manager_handle()
		{
			delete ptr_data;
		}

		//禁止拷贝（避免重复释放）
		tree_manager_handle(const tree_manager_handle&) = delete;
		tree_manager_handle& operator=(const tree_manager_handle&) = delete;

		//移动构造：所有权转移
		tree_manager_handle(tree_manager_handle&& other) noexcept
		{
			ID = other.ID;
			ptr_data = other.ptr_data;
			other.ID = 0;
			other.ptr_data = nullptr;
		}
		//移动赋值：先释放自身再接管
		tree_manager_handle& operator=(tree_manager_handle&& other) noexcept
		{
			if (this != &other)
			{
				delete ptr_data;
				ID = other.ID;
				ptr_data = other.ptr_data;
				other.ID = 0;
				other.ptr_data = nullptr;
			}
			return *this;
		}

		//重置：释放旧区块并接管新区块
		void reset(const uint16_t& id, engine::tree_chunk_data<T>* ptr)
		{
			delete ptr_data;
			ID = id;
			ptr_data = ptr;
		}
		//释放所持区块
		void release(void)
		{
			delete ptr_data;
			ptr_data = nullptr;
			ID = 0;
		}
	};
}

#endif