# 星屑弹幕（Stardust Danmaku）

> 组织：`Silver-Era`　仓库：`Stardust-Danmaku`　默认分支：`main`

基于白银引擎与 Vulkan 渲染实现构建的弹幕游戏。界面统一走引擎原生 UI（`Ui_Context`），不再引入 Dear ImGui；早期 raylib / raygui 与 Dear ImGui 均已移除。

---

## 一、工程结构

```text
Stardust-Danmaku/
├── CMakeLists.txt
├── assets/                 # 游戏资源
├── external/
│   ├── silver_era/         # 引擎三层已构建产物（x64-Release）与第三方头 / 库
│   │   ├── lib/            # EngineFoundation / EngineSystem / EngineRenderer
│   │   ├── include/        # 三层合并头快照
│   │   ├── third_party/    # Json / glfw / bullet3 / Sol2 / Lua / SDL3 / VMA / Vulkan
│   │   └── shaders/        # 渲染层 SPIR-V
│   └── （无其他第三方副本：Dear ImGui 已移除）
└── source/
    ├── app/
    ├── communication/
    ├── entity/
    ├── foundation/
    ├── presentation/
    ├── system/
    └── world/
```

构建目标：`stardust_barrage`（可执行）。

---

## 二、模块职责

### 2.1 app（应用层）

| 文件 | 职责 |
| --- | --- |
| `功能自检.h` | 启动期功能自检 |

### 2.2 communication（通信与配置）

| 文件 | 职责 |
| --- | --- |
| `事件总线.h` | 游戏内事件总线 |
| `生涯记录.h` | 生涯 / 战绩记录 |
| `配置装载.h` | 配置读取 |

### 2.3 entity（实体与成长）

| 文件 | 职责 |
| --- | --- |
| `实体.h` | 游戏实体 |
| `成长.h` | 成长数值 |

### 2.4 foundation（公共基础）

| 文件 | 职责 |
| --- | --- |
| `事件词汇.h` | 事件名与载荷约定 |
| `公共类型.h` | 公共类型别名 |
| `前置头文件包含.h` | 统一预编译头 |
| `常量表.h` | 游戏常量 |
| `界面文案.h` | 界面文本 |
| `视口.h` | 视口与分辨率 |
| `设置数据.h` | 用户设置数据 |

### 2.5 presentation（呈现）

| 文件 | 职责 |
| --- | --- |
| `渲染上下文.h` / `渲染器.h` | 渲染器持有与每帧绘制 |
| `几何体.h` | 程序化几何与图元 |
| `地形.h` | 地形绘制 |
| `特效.h` | 弹幕与命中特效 |
| `界面.h` / `设置界面.h` / `升级界面.h` | 引擎原生 UI 界面 |
| `配色.h` | 配色方案 |

### 2.6 system（游戏系统）

| 文件 | 职责 |
| --- | --- |
| `帧推进.h` | 帧步进 |
| `战斗系统.h` | 战斗判定 |
| `武器.h` | 武器与射击 |
| `波次系统.h` | 波次生成 |
| `Boss系统.h` | Boss 行为 |
| `成长系统.h` | 成长结算 |

### 2.7 world（世界）

| 文件 | 职责 |
| --- | --- |
| `世界.h` | 世界状态与关卡容器 |

---

## 三、依赖

| 依赖 | 说明 |
| --- | --- |
| silver_era 引擎 | `EngineFoundation.lib` / `EngineSystem.lib` / `EngineRenderer.lib`（Release /MD）及合并头快照 |
| 第三方 | Json、glfw、bullet3、Sol2、Lua、SDL3、VMA、Vulkan（随引擎依赖提供） |
| 界面 | 引擎原生 UI（`Ui_Context`），无外部 UI 依赖 |

> 引擎静态库为 Release（/MD）产物，本作统一使用 `MultiThreadedDLL`；Release / Debug 的 CRT 口径必须一致。

---

## 四、构建

```powershell
cmake -S . -B build -G "Visual Studio 18 2026" -A x64
cmake --build build --config Release
```

> 需在 Visual Studio 开发人员环境中执行；需先准备好 `external/silver_era` 的引擎产物。着色器随可执行文件同目录部署。

---

## 五、文档

开发过程文档见本仓库 `Doc` 分支：截图、崩溃与调试记录、任务报告、项目导航。

## 六、相关仓库

- 引擎总仓：https://github.com/Silver-Era/Silver-Engine
- 游戏本体：https://github.com/Silver-Era/Silver-Era
- 个人渲染实现：https://github.com/yuxingyuzhong/SilverEra-Renderer
- 测试编排：https://github.com/Silver-Era/Silver-Tester

---

## 七、2026-12 变更

- **界面迁移到引擎原生 UI**：移除 Dear ImGui 冻结副本与 `StardustImGui` 目标，界面统一由渲染层的 `Ui_Context` 绘制。
- **external 收敛**：现仅保留 `silver_era`（引擎三层产物与第三方头 / 库）。
- **引擎改名同步**：引擎命名空间已改为 `SilverEngine`，本作引擎快照同步更新。
- **构建**：仅 `stardust_barrage` 一个可执行目标；引擎静态库仍为 Release /MD，本作统一 `MultiThreadedDLL`。