#ifndef 星屑弹幕_前置头文件包含_H
#define 星屑弹幕_前置头文件包含_H

/*
前置头文件包含
集中包含项目所需的全部标准库、图形库与引擎层公共头
任何一个源文件只需包含本头文件即可获得全部基础能力

包含顺序（严格遵守，否则破坏宏守卫）：
<1>先定义 Windows 平台宏守卫，再放行 windows.h
<2>再包含 raylib，避免 GDI/USER 宏污染其函数名
<3>最后包含引擎层公共头（引擎层内部会再次包含 windows.h，但已被包含卫挡住）
*/

//============================================================================
// 1. Windows 平台宏守卫（必须先于任何 windows.h 定义）
//============================================================================

//禁止 windows.h 定义 min / max 宏，避免污染标准库
#define NOMINMAX
//禁止引入 GDI 图形函数（Rectangle、DrawText 等），防止与 raylib 冲突
#define NOGDI
//禁止引入 USER 用户界面函数（CloseWindow、ShowCursor 等），防止与 raylib 冲突
#define NOUSER
//精简 windows.h，排除不常用 API，减少编译时间与符号冲突
#define WIN32_LEAN_AND_MEAN

//============================================================================
// 2. C 标准库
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
#include <set>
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

//============================================================================
// 4. Windows API
//============================================================================
#include <windows.h>

//============================================================================
// 5. raylib 图形库
//============================================================================
#include "raylib.h"

//============================================================================
// 6. 防御性清理：取消可能仍被定义的冲突宏
//============================================================================
#ifdef Rectangle
#undef Rectangle
#endif

#ifdef DrawText
#undef DrawText
#endif

#ifdef CloseWindow
#undef CloseWindow
#endif

#ifdef ShowCursor
#undef ShowCursor
#endif

//============================================================================
// 7. 引擎层公共头（白银纪元引擎层 / EngineCore.lib，命名空间 engine）
//============================================================================

//引擎层预编译头（内部含 windows.h 与 GLFW，已被包含卫挡住）
#include "common/前置头文件包含.h"

//坐标类型：Point2 / Rect2 / point_to_int / point_to_l
#include "src/core/spatial/common/core/坐标类型.h"

//事件系统：Event / Event_Terminal / Event_Broker
#include "src/core/event/事件系统运行包.h"

//事件中转器：运行包只含 Event 与 Event_Terminal，中转器需显式引入
#include "src/core/event/Event_Broker/事件中转器.h"

//对象系统：Object / Object_Pool
#include "src/core/object/对象系统运行包.h"

//空间划分：四叉树
#include "src/core/spatial/partition/Quadtree/四叉树.h"

//空间划分：四叉树管理器
#include "src/core/spatial/partition/Quadtree_Manager/四叉树管理器.h"

//辅助算法：binary_search / range_binary_search
#include "src/tools/Detail/二分查找.h"

//工具集：随机数生成器（PCG32，按整数类型取随机数）
#include "src/tools/Random_Generator/随机数生成器.h"

//引擎环境：Engine_Env（取可执行文件目录，配置基目录即由此而来）
#include "src/tools/Engine_Env/引擎环境.h"

//配置加载器：Config_Loader（订阅可信根 / 路由 / 配置事件并按脏标记投递配置）
#include "src/core/config/Config_Loader/配置加载器.h"

//============================================================================
// 8. 标准库命名空间放行
//    必须放在所有系统头与引擎头之后：若提前放行，
//    windows.h 的 byte 等标识符会与 std::byte 产生二义
//============================================================================
using namespace std;

#endif