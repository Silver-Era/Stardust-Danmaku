# =============================================================================
# 《星屑弹幕》构建脚本
#
# 用法（工作区根目录）：
#   cmake -S . -B build -G "Visual Studio 18 2026" -A x64
#   cmake --build build --config Release
#
# 依赖：
#   <1>raylib：以源码子目录方式构建（原工程引用自制 raylib.lib，
#      运行库/工具集一变即报 LNK2038 / LNK2019，改由 CMake 从源码一并编译）；
#      源码取本仓库内副本 external/raylib-master
#   <2>白银纪元引擎层：库取预编译静态库 EngineCore.lib（x64-Debug），
#      头取本仓库内的冻结快照 external/engine（见 external/engine/README.md）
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
        # 与引擎层 EngineCore.lib 保持同一运行库，否则出现 LNK2038 / _ITERATOR_DEBUG_LEVEL 冲突。
        # 注意：本作链接的最新引擎静态库为 **Debug 版**（编译命令含 -MDd、_ITERATOR_DEBUG_LEVEL=2），
        # 故这里必须取 MultiThreadedDebugDLL（/MDd）而非 MultiThreadedDLL（/MD）；
        # 配置（Release）与运行库（调试版 CRT）是两件事，本作仍以 Release 配置构建，
        # 游戏自身代码保持 /O2 优化，仅要求本机具备 VS 的调试版 CRT。
        set(CMAKE_MSVC_RUNTIME_LIBRARY "MultiThreadedDebugDLL")
endif()

# -----------------------------------------------------------------------------
# 二、外部依赖位置（可在配置阶段用 -D 覆盖，便于换机重建）
# -----------------------------------------------------------------------------

set(RAYLIB_ROOT "${CMAKE_SOURCE_DIR}/external/raylib-master" CACHE PATH "raylib 源码根目录")
set(RAYGUI_ROOT "${CMAKE_SOURCE_DIR}/external/raygui-master" CACHE PATH "raygui 根目录（单头文件 GUI 库）")

# 引擎头快照（本地冻结）：引擎层仍在演进，其源码目录里的头文件随时可能变，
# 本作只从这份仓库内副本读引擎头，于是引擎层的任何改动都不会再波及本作编译。
# 快照内容 = 引擎层构建产物里的「对外头快照」（<引擎层构建目录>/include，
# 由引擎层 cmake/导出头快照.cmake 镜像 common/ + src/ + external/{Json,glfw,bullet3/src}，
# 共 235 个文件），因此快照头与静态库天然同版次（引擎已移除 external/glm）。
# 需要跟随引擎层时整份重新复制即可，做法写在那份 README 里。
set(ENGINE_INCLUDE_ROOT "${CMAKE_SOURCE_DIR}/external/engine"
        CACHE PATH "引擎头快照目录（本地冻结，随本仓库提交）")

# 引擎层静态库：仍直接引用引擎层的构建产物
# 该库为 x64-Debug 配置（调试版运行库），故上方 CMAKE_MSVC_RUNTIME_LIBRARY 取 /MDd 与其配套；
# 引擎层重建静态库后若接口有变，需同步重新复制快照
set(ENGINE_LIB "D:/代码存储/代码仓库/白银纪元/引擎层/out/build/x64-Debug/lib/EngineCore.lib"
        CACHE FILEPATH "引擎层静态库（x64-Debug）")

if(NOT EXISTS "${RAYLIB_ROOT}/CMakeLists.txt")
        message(FATAL_ERROR "未找到 raylib 源码：${RAYLIB_ROOT}")
endif()

if(NOT EXISTS "${RAYGUI_ROOT}/src/raygui.h")
        message(FATAL_ERROR "未找到 raygui 头文件：${RAYGUI_ROOT}/src/raygui.h")
endif()

if(NOT EXISTS "${ENGINE_LIB}")
        message(FATAL_ERROR "未找到引擎层静态库：${ENGINE_LIB}")
endif()

if(NOT EXISTS "${ENGINE_INCLUDE_ROOT}/src/core/event/Event_Broker/事件中转器.h")
        message(FATAL_ERROR "未找到引擎头快照：${ENGINE_INCLUDE_ROOT}")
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
# 四、引擎层：导入目标
#     头文件搜索路径全部指向本地快照（external/engine），不指向引擎层的源码目录，
#     故引擎层开发中的任何改动都不会波及本作；库文件仍取引擎层的构建产物
# -----------------------------------------------------------------------------

add_library(EngineCore STATIC IMPORTED GLOBAL)
set_target_properties(EngineCore PROPERTIES IMPORTED_LOCATION "${ENGINE_LIB}")
# 四个包含目录与引擎层 cmake/对外接口.cmake 声明的对外面一致；
# 引擎层已移除 external/glm，故此处不再列出 glm
target_include_directories(EngineCore INTERFACE
        "${ENGINE_INCLUDE_ROOT}"
        "${ENGINE_INCLUDE_ROOT}/external/Json"
        "${ENGINE_INCLUDE_ROOT}/external/glfw"
        "${ENGINE_INCLUDE_ROOT}/external/bullet3/src"
)

# -----------------------------------------------------------------------------
# 五、本作源码（按架构分层逐层列明）
#     七个层目录一并进入头文件搜索路径：层与层之间的包含一律写"文件名"，
#     跨层包含则额外写 "../foundation/xxx.h"，两种写法都能解析，
#     从而在"分层隔离"与"改动成本"之间取得平衡
# -----------------------------------------------------------------------------

# foundation：类型、常量、文案、设置数据、视口
set(SRC_FOUNDATION
        source/foundation/设置数据.cpp
        source/foundation/视口.cpp
)

# world：四叉树空间索引
set(SRC_WORLD
        source/world/世界.cpp
)

# entity：玩家 / 敌人 / 投射物与对象池
set(SRC_ENTITY
        source/entity/实体.cpp
        source/entity/成长.cpp
)

# communication：事件总线与订阅者、配置装载、生涯记录
set(SRC_EVENT
        source/communication/事件总线.cpp
        source/communication/配置装载.cpp
        source/communication/生涯记录.cpp
)

# system：战斗 / 武器 / 波次 / 首领 / 成长 / 帧推进
set(SRC_SYSTEM
        source/system/战斗系统.cpp
        source/system/武器.cpp
        source/system/波次系统.cpp
        source/system/Boss系统.cpp
        source/system/成长系统.cpp
        source/system/帧推进.cpp
)

# presentation：字体 / 渲染器 / 几何体 / 地形 / 特效 / 界面 / 设置界面 / 升级界面 / 控件库实现
set(SRC_PRESENT
        source/presentation/字体.cpp
        source/presentation/渲染器.cpp
        source/presentation/几何体.cpp
        source/presentation/地形.cpp
        source/presentation/特效.cpp
        source/presentation/界面.cpp
        source/presentation/设置界面.cpp
        source/presentation/升级界面.cpp
        source/presentation/控件库实现.cpp
)

# app：唯一入口与无头自检
set(SRC_APP
        source/app/功能自检.cpp
        source/app/主调函数.cpp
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
        source/foundation
        source/world
        source/entity
        source/communication
        source/system
        source/presentation
        source/app
        "${RAYGUI_ROOT}/src"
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

# -----------------------------------------------------------------------------
# 六、运行时资产（assets/config）
#     引擎 Config_Loader 以"可执行文件所在目录"为配置基目录，
#     故 assets/ 必须与可执行文件同目录；此处仅在目标缺失时播种默认值，
#     避免每次重新配置都覆盖玩家已经保存过的设置
# -----------------------------------------------------------------------------

foreach(config_name Debug Release MinSizeRel RelWithDebInfo)
        set(asset_root "${CMAKE_BINARY_DIR}/bin/${config_name}/assets")
        if(NOT EXISTS "${asset_root}/config/设置.json")
                file(COPY "${CMAKE_SOURCE_DIR}/assets" DESTINATION "${CMAKE_BINARY_DIR}/bin/${config_name}")
        endif()
endforeach()