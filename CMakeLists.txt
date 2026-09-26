# =============================================================================
# 《星屑弹幕》构建脚本
#
# 用法（工作区根目录）：
#   cmake -S . -B 构建产物 -G "Visual Studio 18 2026" -A x64
#   cmake --build 构建产物 --config Release
#
# 依赖：
#   <1>raylib：以源码子目录方式构建（原工程引用自制 raylib.lib，
#      运行库/工具集一变即报 LNK2038 / LNK2019，改由 CMake 从源码一并编译）
#   <2>白银纪元引擎层：以导入目标引用预编译静态库 EngineCore.lib（Release x64）
# =============================================================================

cmake_minimum_required(VERSION 3.25)

# 工程名与目标名一律使用 ASCII：CMake 不允许目标名含非 ASCII 字符
# （"星屑弹幕"会触发"The target name ... is reserved or not valid"）
# 产物名另由 OUTPUT_NAME 指定为中文，仍得到 <构建目录>/bin/Release/星屑弹幕.exe
project(stardust_barrage LANGUAGES C CXX)

# -----------------------------------------------------------------------------
# 一、全局编译约定
# -----------------------------------------------------------------------------

set(CMAKE_CXX_STANDARD 20)
set(CMAKE_CXX_STANDARD_REQUIRED ON)
set(CMAKE_CXX_EXTENSIONS OFF)

if(MSVC)
        # 与引擎层 EngineCore.lib 保持同一运行库，否则出现 _ITERATOR_DEBUG_LEVEL 等链接冲突
        set(CMAKE_MSVC_RUNTIME_LIBRARY "MultiThreadedDLL")
endif()

# -----------------------------------------------------------------------------
# 二、外部依赖位置（可在配置阶段用 -D 覆盖，便于换机重建）
# -----------------------------------------------------------------------------

set(RAYLIB_ROOT "D:/rely/raylib-master/raylib-master" CACHE PATH "raylib 源码根目录")
set(ENGINE_ROOT "D:/代码存储/代码仓库/白银纪元/引擎层" CACHE PATH "白银纪元引擎层根目录")
set(ENGINE_LIB "D:/代码存储/代码仓库/白银纪元/引擎层/out/build/vs2026/lib/Release/EngineCore.lib"
        CACHE FILEPATH "引擎层静态库（Release x64）")

if(NOT EXISTS "${RAYLIB_ROOT}/CMakeLists.txt")
        message(FATAL_ERROR "未找到 raylib 源码：${RAYLIB_ROOT}")
endif()

if(NOT EXISTS "${ENGINE_LIB}")
        message(FATAL_ERROR "未找到引擎层静态库：${ENGINE_LIB}")
endif()

# -----------------------------------------------------------------------------
# 三、raylib：源码子目录方式构建
#     说明：raylib 自带的 GLFW 以 OBJECT 库并入 raylib 目标，
#           故本工程无需也不应再链接任何自备的 glfw3.lib
# -----------------------------------------------------------------------------

set(BUILD_EXAMPLES OFF CACHE BOOL "" FORCE)
set(BUILD_GAMES OFF CACHE BOOL "" FORCE)
set(CUSTOMIZE_BUILD OFF CACHE BOOL "" FORCE)
set(BUILD_SHARED_LIBS OFF CACHE BOOL "" FORCE)
set(SUPPORT_MODULE_RAYGUI OFF CACHE BOOL "" FORCE)
add_subdirectory("${RAYLIB_ROOT}" "${CMAKE_BINARY_DIR}/raylib" EXCLUDE_FROM_ALL)

# -----------------------------------------------------------------------------
# 四、引擎层：导入目标（含其对外头文件搜索路径）
# -----------------------------------------------------------------------------

add_library(EngineCore STATIC IMPORTED GLOBAL)
set_target_properties(EngineCore PROPERTIES IMPORTED_LOCATION "${ENGINE_LIB}")
target_include_directories(EngineCore INTERFACE
        "${ENGINE_ROOT}"
        "${ENGINE_ROOT}/external/Json"
        "${ENGINE_ROOT}/external/glfw"
        "${ENGINE_ROOT}/external/glm"
        "${ENGINE_ROOT}/external/bullet3/src"
)

# -----------------------------------------------------------------------------
# 五、本作源码（按架构分层逐层列明）
#     七个层目录一并进入头文件搜索路径：层与层之间的包含一律写"文件名"，
#     跨层包含则额外写 "../基础层/xxx.h"，两种写法都能解析，
#     从而在"分层隔离"与"改动成本"之间取得平衡
# -----------------------------------------------------------------------------

# 基础层：类型、常量、文案、视口
set(SRC_FOUNDATION
        源码/基础层/视口.cpp
)

# 世界层：四叉树空间索引
set(SRC_WORLD
        源码/世界层/世界.cpp
)

# 实体层：玩家 / 敌人 / 投射物与对象池
set(SRC_ENTITY
        源码/实体层/实体.cpp
)

# 通信层：事件总线与订阅者
set(SRC_EVENT
        源码/通信层/事件总线.cpp
)

# 系统层：战斗 / 武器 / 波次 / 帧推进
set(SRC_SYSTEM
        源码/系统层/战斗系统.cpp
        源码/系统层/武器.cpp
        源码/系统层/波次系统.cpp
        源码/系统层/帧推进.cpp
)

# 表现层：字体 / 渲染器 / 界面
set(SRC_PRESENT
        源码/表现层/字体.cpp
        源码/表现层/渲染器.cpp
        源码/表现层/界面.cpp
)

# 应用层：唯一入口与无头自检
set(SRC_APP
        源码/应用层/功能自检.cpp
        源码/应用层/主调函数.cpp
)

add_executable(stardust_barrage
        ${SRC_FOUNDATION}
        ${SRC_WORLD}
        ${SRC_ENTITY}
        ${SRC_EVENT}
        ${SRC_SYSTEM}
        ${SRC_PRESENT}
        ${SRC_APP}
)

# 分层头文件搜索路径（顺序与架构自下而上一致，便于人工核对层次关系）
target_include_directories(stardust_barrage PRIVATE
        源码/基础层
        源码/世界层
        源码/实体层
        源码/通信层
        源码/系统层
        源码/表现层
        源码/应用层
)

# /utf-8：源码与执行字符集统一 UTF-8（本作文件名、标识符、文案均含中文）
target_compile_options(stardust_barrage PRIVATE /utf-8 /MP /EHsc)
target_compile_definitions(stardust_barrage PRIVATE _CRT_SECURE_NO_WARNINGS GLFW_STATIC)

target_link_libraries(stardust_barrage PRIVATE raylib EngineCore)

# 产物名与产物目录：<构建目录>/bin/<配置>/星屑弹幕.exe
set_target_properties(stardust_barrage PROPERTIES
        OUTPUT_NAME "星屑弹幕"
        RUNTIME_OUTPUT_DIRECTORY "${CMAKE_BINARY_DIR}/bin"
)