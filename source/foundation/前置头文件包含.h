#ifndef 星屑弹幕_前置头文件包含_H
#define 星屑弹幕_前置头文件包含_H

/*
前置头文件包含
集中包含项目所需的全部标准库、依赖库公共头

变更（渲染层迁移）：
<1>raylib / raygui 已整体移除，呈现层改走白银纪元渲染核心（EngineRenderer）
<2>引擎头一律写「快照根相对全路径」：Engine/EngineFoundation/...、Engine/EngineSystem/...  
<3>渲染器公共头（零 Vulkan / SDL 类型）在此统一引入，实现文件按需再包含扩展头
*/

//============================================================================
// 1. C 标准库
//============================================================================
#include <stdio.h>
#include <stdint.h>
#include <stdlib.h>
#include <string.h>
#include <time.h>

//============================================================================
// 3. C++ 标准库
//============================================================================

// ----- 通用算法与工具 -----
#include <algorithm>
#include <functional>
#include <limits>
#include <memory>
#include <new>
#include <source_location>
#include <utility>

// ----- 容器 -----
#include <array>
#include <map>
#include <optional>
#include <set>
#include <span>
#include <unordered_map>
#include <unordered_set>
#include <vector>

// ----- 字符串与输入输出 -----
#include <format>
#include <fstream>
#include <iostream>
#include <string>

// ----- 数学与位操作 -----
#include <bit>
#include <cmath>
#include <numbers>

// ----- 范围与算法（C++20）-----
#include <ranges>

// ----- 时间 -----
#include <chrono>
#include <thread>

//============================================================================
// 4. 引擎层公共头（白银纪元 / EngineFoundation.lib，命名空间 engine）
//============================================================================

//Windows SDK 宏配置：禁用 min/max 宏与非必要子系统，避免与标准库、业务标识符冲突
#ifndef NOMINMAX
#define NOMINMAX
#endif
#ifndef WIN32_LEAN_AND_MEAN
#define WIN32_LEAN_AND_MEAN
#endif

//引擎层预编译头
#include "Engine/EngineFoundation/common/前置头文件包含.h"

//坐标类型：Point2 / Rect2 / point_to_int / point_to_l
#include "Engine/EngineFoundation/src/core/spatial/common/core/坐标类型.h"

//事件系统：Event / Event_Terminal / Event_Broker
#include "Engine/EngineFoundation/src/core/event/事件系统运行包.h"
#include "Engine/EngineFoundation/src/core/event/Event_Broker/事件中转器.h"

//对象系统：Object / Object_Pool
#include "Engine/EngineFoundation/src/core/object/对象系统运行包.h"

//空间划分：四叉树与四叉树管理器
#include "Engine/EngineFoundation/src/core/spatial/partition/Quadtree/四叉树.h"
#include "Engine/EngineFoundation/src/core/spatial/partition/Quadtree_Manager/四叉树管理器.h"

//辅助算法：binary_search / range_binary_search
#include "Engine/EngineFoundation/src/tools/Detail/二分查找.h"

//工具集：随机数生成器（PCG32）
#include "Engine/EngineFoundation/src/tools/Random_Generator/随机数生成器.h"

//引擎环境：Engine_Env（取可执行文件目录，配置基目录即由此而来）
#include "Engine/EngineFoundation/src/tools/Engine_Env/引擎环境.h"

//配置加载器：Config_Loader
#include "Engine/EngineFoundation/src/core/config/Config_Loader/配置加载器.h"

//网格数据类型（Vertex / Mesh_Data / Mesh_Section）
#include "Engine/EngineFoundation/src/tools/Mesh_Loader/网格加载器.h"

//============================================================================
// 5. 渲染核心公共头（EngineRenderer.lib，零 Vulkan / SDL 类型）
//============================================================================
#include "Engine/EngineRenderer/src/render/Renderer/渲染器.h"

//============================================================================
// 6. 标准库命名空间放行
//    必须放在所有系统头与引擎头之后：若提前放行，
//    windows.h 的 byte 等标识符会与 std::byte 产生二义
//============================================================================
using namespace std;

#endif
