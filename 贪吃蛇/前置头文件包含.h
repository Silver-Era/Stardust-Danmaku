#ifndef THIS_BEFORE_INCLUDE_H
#define THIS_BEFORE_INCLUDE_H

/*
前置头文件包含
集中包含项目所需的全部标准库与图形库头文件
任何一个源文件只需包含本头文件即可获得全部基础能力

设计说明：
<1>项目为纯 UTF-8 源码，编译选项已开启 /utf-8
<2>项目不直接依赖 windows.h，避免与 raylib 产生宏冲突
    随机数种子改用 std::chrono 提供，无需 __rdtsc
<3>raylib 在 Windows 平台内部自行处理 UTF-8 路径转换
*/

// ----- C 标准库 -----
#include <cstdint>
#include <cstdio>
#include <cmath>
#include <cstdlib>

// ----- C++ 容器与字符串 -----
#include <string>
#include <vector>
#include <deque>
#include <array>
#include <unordered_set>
#include <unordered_map>

// ----- C++ 通用工具 -----
#include <memory>
#include <functional>
#include <algorithm>
#include <optional>
#include <limits>

// ----- C++ 时间 -----
#include <chrono>
#include <iostream>

// ----- raylib 图形库 -----
#include "raylib.h"

#endif