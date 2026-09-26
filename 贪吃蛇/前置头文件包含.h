#ifndef THIS_DEFINE_BEFORE
#define THIS_DEFINE_BEFORE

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
// 1. Windows 平台宏守卫
//    必须先于任何 windows.h 定义，否则宏污染无法阻挡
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
#include <ctype.h>
#include <string.h>
#include <stdlib.h>
#include <stdint.h>
#include <time.h>

//============================================================================
// 3. C++ 标准库
//============================================================================

// ----- 通用算法与工具 -----
#include <algorithm>
#include <source_location>
#include <functional>
#include <memory>
#include <limits>
#include <utility>
//定位 new（业务层 new(nothrow) 依赖）
#include <new>
//迭代器适配（istreambuf_iterator / std::size 依赖）
#include <iterator>

// ----- 容器 -----
#include <vector>
#include <array>
#include <set>
#include <map>
#include <unordered_map>
#include <unordered_set>

// ----- 字符串与输入输出 -----
#include <string>
#include <iostream>
#include <fstream>
#include <format>

// ----- 数学与位操作 -----
#include <cmath>
#include <bit>
#include <numbers>

// ----- 范围与算法（C++20）-----
#include <ranges>

// ----- 时间与并发 -----
#include <chrono>
#include <thread>
#include <mutex>
#include <atomic>
#include <future>

//============================================================================
// 4. Windows API 与编译器内置函数
//============================================================================
#include <windows.h>
#include <intrin.h>

//============================================================================
// 5. raylib 图形库
//============================================================================
#include "raylib.h"

//============================================================================
// 6. 防御性清理：取消可能仍被定义的冲突宏
//============================================================================
#ifdef Rectangle
#undef Rectangle
#endif // Rectangle

#ifdef DrawText
#undef DrawText
#endif // DrawText

#ifdef CloseWindow
#undef CloseWindow
#endif // CloseWindow

#ifdef ShowCursor
#undef ShowCursor
#endif // ShowCursor

#ifdef LoadImage
#undef LoadImage
#endif // LoadImage

//============================================================================
// 7. 引擎层公共头（白银纪元引擎层 / EngineCore.lib）
//    命名空间统一为 engine
//============================================================================

//引擎层预编译头（内部含 windows.h 与 GLFW，已被包含卫挡住）
#include "common/前置头文件包含.h"

//坐标类型：Point2 / Rect2 / point_to_int / point_to_l 等
#include "src/core/spatial/common/core/坐标类型.h"

//事件系统：event / Event_Terminal / Event_Broker
#include "src/core/event/事件系统运行包.h"

//对象系统：Object / Object_Pool
#include "src/core/object/对象系统运行包.h"

//空间划分：四叉树
#include "src/core/spatial/partition/Quadtree/四叉树.h"

//空间划分：四叉树管理器
#include "src/core/spatial/partition/Quadtree_Manager/四叉树管理器.h"

//辅助算法：binary_search / range_binary_search
#include "src/tools/Auxi_Algorithm/二分查找.h"

//工具集：随机数生成器（PCG32）
#include "src/tools/Random/随机数生成器.h"

//工具集：计时器
#include "src/tools/Timer/计时器.h"

//============================================================================
// 8. 标准库命名空间放行
//    必须放在所有系统头（windows.h / raylib）与引擎头之后：
//    若提前放行，windows.h 的 byte 等标识符会与 std::byte 产生二义
//    旧业务实现全程以非限定形式书写 vector / sort / greater / copy 等
//    故此处统一放行，保证移植后的业务代码与旧实现书写形式一致
//============================================================================
using namespace std;

#endif // THIS_DEFINE_BEFORE