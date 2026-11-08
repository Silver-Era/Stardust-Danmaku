# =============================================================================
# 《星屑弹幕》构建脚本
#
# 用法（工作区根目录，需在 Visual Studio 开发人员环境中执行）：
#   cmake -S . -B build -G "Visual Studio 18 2026" -A x64
#   cmake --build build --config Release
#
# 依赖（全部为项目内冻结副本，位于 external/）：
#   <1>silver_era：白银纪元引擎三层已构建产物（x64-Release）
#       - EngineFoundation.lib / EngineSystem.lib / EngineRenderer.lib
#       - include/：三层对外头快照合并（与静态库同版次）
#       - third_party/：Json / glfw / bullet3 / Sol2 / Lua / SDL3 / VMA / Vulkan 头与导入库
#       - shaders/：渲染层 SPIR-V（随可执行文件同目录部署）
#   <2>Dear_ImGui：ImGui 核心 + SDL3 / Vulkan 后端（与依赖库 Test 层同一份副本）
#
# 说明：
#   - raylib / raygui 已整体移除，呈现层改走 EngineRenderer + Dear ImGui
#   - 静态库为 Release（/MD）产物，故本作统一取 MultiThreadedDLL
# =============================================================================

cmake_minimum_required(VERSION 3.25)

# 工程名与目标名一律使用 ASCII：CMake 不允许目标名含非 ASCII 字符
project(stardust_barrage LANGUAGES C CXX)

# -----------------------------------------------------------------------------
# 一、全局编译约定
# -----------------------------------------------------------------------------

set(CMAKE_CXX_STANDARD 20)
set(CMAKE_CXX_STANDARD_REQUIRED ON)
set(CMAKE_CXX_EXTENSIONS OFF)

if(MSVC)
        # 与外部静态库保持同一运行库（Release：/MD）
        set(CMAKE_MSVC_RUNTIME_LIBRARY "MultiThreadedDLL")
endif()

# -----------------------------------------------------------------------------
# 二、外部依赖位置（项目内冻结副本，均以相对路径引入）
# -----------------------------------------------------------------------------

set(SILVER_ERA_ROOT "${CMAKE_SOURCE_DIR}/external/silver_era")
set(IMGUI_ROOT "${CMAKE_SOURCE_DIR}/external/Dear_ImGui")

if(NOT EXISTS "${SILVER_ERA_ROOT}/lib/EngineRenderer.lib")
        message(FATAL_ERROR "未找到依赖库渲染核心：${SILVER_ERA_ROOT}/lib/EngineRenderer.lib")
endif()
if(NOT EXISTS "${SILVER_ERA_ROOT}/include/Engine/EngineRenderer/src/render/Renderer/渲染器.h")
        message(FATAL_ERROR "未找到依赖库头快照：${SILVER_ERA_ROOT}/include")
endif()
if(NOT EXISTS "${IMGUI_ROOT}/imgui/imgui.cpp")
        message(FATAL_ERROR "未找到 Dear ImGui：${IMGUI_ROOT}")
endif()

# -----------------------------------------------------------------------------
# 三、依赖库导入目标
# -----------------------------------------------------------------------------

add_library(EngineFoundation STATIC IMPORTED GLOBAL)
set_target_properties(EngineFoundation PROPERTIES
        IMPORTED_LOCATION "${SILVER_ERA_ROOT}/lib/EngineFoundation.lib")

add_library(EngineSystem STATIC IMPORTED GLOBAL)
set_target_properties(EngineSystem PROPERTIES
        IMPORTED_LOCATION "${SILVER_ERA_ROOT}/lib/EngineSystem.lib")

add_library(EngineRenderer STATIC IMPORTED GLOBAL)
set_target_properties(EngineRenderer PROPERTIES
        IMPORTED_LOCATION "${SILVER_ERA_ROOT}/lib/EngineRenderer.lib")

# 三层公共包含目录（合并后的头快照 + 第三方头）
set(SILVER_ERA_INC
        "${SILVER_ERA_ROOT}/include"
        "${SILVER_ERA_ROOT}/third_party/Json"
        "${SILVER_ERA_ROOT}/third_party/glfw"
        "${SILVER_ERA_ROOT}/third_party/bullet3/src"
        "${SILVER_ERA_ROOT}/third_party/Sol2/include"
        "${SILVER_ERA_ROOT}/third_party/Lua"
        "${SILVER_ERA_ROOT}/third_party/SDL3/include"
        "${SILVER_ERA_ROOT}/third_party/SDL3/include/build_config"
        "${SILVER_ERA_ROOT}/third_party/VulkanMemoryAllocator/include"
        "${SILVER_ERA_ROOT}/third_party/vulkan"
)

# 三层第三方链接库与系统库（口径同依赖库各层 cmake/对外接口.cmake）
set(SILVER_ERA_THIRD_LIBS
        "${SILVER_ERA_ROOT}/third_party/glfw/glfw3.lib"
        "${SILVER_ERA_ROOT}/third_party/vulkan/vulkan-1.lib"
)
set(SILVER_ERA_SYS_LIBS
        opengl32 user32 gdi32 shell32
        setupapi winmm imm32 version ole32 oleaut32 advapi32 uuid
)

# -----------------------------------------------------------------------------
# 四、Dear ImGui（核心 + SDL3 / Vulkan 后端；静态库）
# -----------------------------------------------------------------------------

add_library(StardustImGui STATIC
        "${IMGUI_ROOT}/imgui/imgui.cpp"
        "${IMGUI_ROOT}/imgui/imgui_draw.cpp"
        "${IMGUI_ROOT}/imgui/imgui_tables.cpp"
        "${IMGUI_ROOT}/imgui/imgui_widgets.cpp"
        "${IMGUI_ROOT}/backends/imgui_impl_sdl3.cpp"
        "${IMGUI_ROOT}/backends/imgui_impl_vulkan.cpp"
)
target_include_directories(StardustImGui PUBLIC
        "${IMGUI_ROOT}/imgui"
        "${IMGUI_ROOT}/backends"
        ${SILVER_ERA_INC}
)
target_compile_definitions(StardustImGui PUBLIC GLFW_STATIC)
target_compile_options(StardustImGui PRIVATE /utf-8)
target_link_libraries(StardustImGui PUBLIC EngineRenderer ${SILVER_ERA_THIRD_LIBS} ${SILVER_ERA_SYS_LIBS})

# -----------------------------------------------------------------------------
# 五、本作源码（按架构分层逐层列明）
# -----------------------------------------------------------------------------

set(SRC_FOUNDATION
        source/foundation/设置数据.cpp
        source/foundation/视口.cpp
)

set(SRC_WORLD
        source/world/世界.cpp
)

set(SRC_ENTITY
        source/entity/实体.cpp
        source/entity/成长.cpp
)

set(SRC_EVENT
        source/communication/事件总线.cpp
        source/communication/配置装载.cpp
        source/communication/生涯记录.cpp
)

set(SRC_SYSTEM
        source/system/战斗系统.cpp
        source/system/武器.cpp
        source/system/波次系统.cpp
        source/system/Boss系统.cpp
        source/system/成长系统.cpp
        source/system/帧推进.cpp
)

set(SRC_PRESENT
        source/presentation/渲染上下文.cpp
        source/presentation/渲染器.cpp
        source/presentation/几何体.cpp
        source/presentation/地形.cpp
        source/presentation/特效.cpp
        source/presentation/界面.cpp
        source/presentation/设置界面.cpp
        source/presentation/升级界面.cpp
)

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

target_include_directories(stardust_barrage PRIVATE
        source/foundation
        source/world
        source/entity
        source/communication
        source/system
        source/presentation
        source/app
        ${SILVER_ERA_INC}
        "${IMGUI_ROOT}/imgui"
        "${IMGUI_ROOT}/backends"
)

# /utf-8：源码与执行字符集统一 UTF-8（本作文件名、标识符、文案均含中文）
target_compile_options(stardust_barrage PRIVATE /utf-8 /MP /EHsc)
target_compile_definitions(stardust_barrage PRIVATE _CRT_SECURE_NO_WARNINGS GLFW_STATIC)

target_link_libraries(stardust_barrage PRIVATE
        StardustImGui
        EngineSystem
        EngineFoundation
        EngineRenderer
        ${SILVER_ERA_THIRD_LIBS}
        ${SILVER_ERA_SYS_LIBS}
)

# 产物名与产物目录：<构建目录>/bin/<配置>/星屑弹幕.exe
set_target_properties(stardust_barrage PROPERTIES
        OUTPUT_NAME "星屑弹幕"
        RUNTIME_OUTPUT_DIRECTORY "${CMAKE_BINARY_DIR}/bin"
)

# -----------------------------------------------------------------------------
# 六、运行时资产与着色器部署
#     Engine_Env 以「可执行文件所在目录」为配置基目录；渲染层默认在
#     「可执行文件目录/shaders」取 SPIR-V，故两者都必须与可执行文件同目录。
# -----------------------------------------------------------------------------

# assets/config：仅在目标缺失时播种默认值，避免覆盖玩家已保存的设置
foreach(config_name Debug Release MinSizeRel RelWithDebInfo)
        set(asset_root "${CMAKE_BINARY_DIR}/bin/${config_name}/assets")
        if(NOT EXISTS "${asset_root}/config/设置.json")
                file(COPY "${CMAKE_SOURCE_DIR}/assets" DESTINATION "${CMAKE_BINARY_DIR}/bin/${config_name}")
        endif()
endforeach()

# 着色器：每次构建后覆盖，保证与 EngineRenderer.lib 同版次
add_custom_command(TARGET stardust_barrage POST_BUILD
        COMMAND ${CMAKE_COMMAND} -E copy_directory
                "${SILVER_ERA_ROOT}/shaders"
                "$<TARGET_FILE_DIR:stardust_barrage>/shaders"
        COMMENT "部署渲染层着色器 → $<TARGET_FILE_DIR:stardust_barrage>/shaders"
        VERBATIM
)
