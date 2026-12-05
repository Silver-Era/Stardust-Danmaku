# 星屑弹幕（Stardust Danmaku）

> 组织：`Silver-Era`　仓库：`Stardust-Danmaku`　默认分支：`main`

基于「白银纪元」引擎渲染层与 Dear ImGui 构建的弹幕游戏。呈现层走 `EngineRenderer + Dear ImGui`，早期 raylib / raygui 已整体移除。

---

## 一、目录结构

```text
Stardust-Danmaku/
├── CMakeLists.txt
├── assets/                 # 游戏资源
├── external/               # 冻结依赖副本
│   ├── silver_era/         # 引擎三层已构建产物（x64-Release）与第三方头/库
│   └── Dear_ImGui/         # ImGui 核心 + SDL3/Vulkan 后端
└── source/
    ├── app/                # 应用入口与主循环
    ├── communication/      # 通信与事件
    ├── entity/             # 游戏实体
    ├── foundation/         # 公共基础（Common）
    ├── presentation/       # 呈现与界面
    ├── system/             # 游戏系统
    └── world/              # 世界与关卡
```

---

## 二、依赖

| 依赖 | 说明 |
| --- | --- |
| silver_era 引擎 | `EngineFoundation.lib` / `EngineSystem.lib` / `EngineRenderer.lib`（Release /MD）及合并头快照 |
| 第三方 | Json、glfw、bullet3、Sol2、Lua、SDL3、VMA、Vulkan（随引擎依赖提供） |
| Dear ImGui | 核心 + SDL3 / Vulkan 后端（与测试层同一份副本） |

> 引擎静态库为 Release（/MD）产物，本作统一使用 `MultiThreadedDLL`；Release 与 Debug 的 CRT 口径必须一致。

---

## 三、构建

```powershell
cmake -S . -B build -G "Visual Studio 18 2026" -A x64
cmake --build build --config Release
```

> 需要在 Visual Studio 开发人员环境中执行；需先准备好 `external/silver_era` 的引擎产物。

---

## 四、运行资源

- `assets/`：关卡与美术资源。
- 引擎着色器：随 `external/silver_era` 提供的 SPIR-V，与可执行文件同目录部署。

---

## 五、文档

开发过程文档见本仓库 `Doc` 分支（截图、崩溃与调试记录、任务报告、项目导航）。

## 六、相关仓库

- 引擎总仓：https://github.com/Silver-Era/Silver-Engine
- 游戏本体：https://github.com/Silver-Era/Silver-Era
- 渲染层：https://github.com/yuxingyuzhong/SilverEra-Renderer
- 测试编排：https://github.com/Silver-Era/Silver-Tester