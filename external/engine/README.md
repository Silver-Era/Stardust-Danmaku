# 引擎头快照（external/engine）

## 这是什么

白银纪元引擎层的头文件在星屑弹幕仓库内的一份**冻结副本**。

## 为什么要冻结

星屑弹幕原本在 CMake 里直接把引擎层的**源码目录**加进头文件搜索路径
（`ENGINE_ROOT = .../白银纪元/引擎层`）。

这条路子的问题是：编译期读的是引擎层源码目录里**活**的头文件，链接期用的却是某个
时间点编出来的 `EngineCore.lib`。引擎层还在演进，它的头随时可能被改动——头一变、
库没变，下一次编译就会因为接口对不上而失败。

冻结之后：**星屑弹幕只从本目录读引擎头**，引擎层怎么改都不会再波及本作编译。

## 内容与来源

**来源已变更**：不再是"从引擎层源码树递归复制头文件"，而是**整份复制引擎层构建产物里的
「对外头快照」**：

| 项 | 值 |
| --- | --- |
| 来源目录 | `D:\代码存储\代码仓库\白银纪元\引擎层\out\build\x64-Debug\include` |
| 生成者 | 引擎层 `cmake/导出头快照.cmake` ＋ 常驻目标 `EngineIncludeSnapshot` |
| 镜像范围 | 引擎层 `common/`、`src/`、`external/Json`、`external/glfw`、`external/bullet3/src` |
| 规模 | 235 个文件 / 约 2.5 MB（只含 `*.h` / `*.hpp` / `*.inl`，无 `.cpp`） |

这样做的三点好处：

1. **头与库同版次**：该快照由引擎层每轮构建时镜出，而本作链接的 `EngineCore.lib`
   同样出自那个构建目录，二者必然同源；
2. **不再含过期第三方库**：旧快照里那 420 个 `external/glm` 文件一并消失
   （引擎层已在 `构建机制修复与日志重构及配置加载器收口` 版次移除 glm）；
3. **不再需要本地补丁**：旧快照曾在 `src/core/event/Event_Broker/事件中转器.h` 里
   补回 `info_register` 声明，用的是"新头配旧库"的临时手段。本版次起本作已改用引擎新接口
   （`Event_Broker::attach`），**该补丁已整段删除**。

## 与静态库的绑定关系

| 项 | 值 |
| --- | --- |
| 静态库 | `引擎层/out/build/x64-Debug/lib/EngineCore.lib` |
| 配置 | x64-Debug（编译命令含 `-MDd`，`_ITERATOR_DEBUG_LEVEL=2`） |
| 对标引擎版次 | `f160f6a`（见引擎项目导航「构建机制修复与日志重构及配置加载器收口」） |

因该库是 Debug 配置，本作 `CMakeLists.txt` 的 `CMAKE_MSVC_RUNTIME_LIBRARY` 必须取
`MultiThreadedDebugDLL`（`/MDd`）与之配套，否则报 `LNK2038 RuntimeLibrary 不匹配`，
且跨 STL 边界属未定义行为。

## 重新拉取（引擎层又一次升级时）

在**本仓库根目录**执行（PowerShell）：

```powershell
Remove-Item -Recurse -Force "external\engine"
New-Item -ItemType Directory -Force -Path "external\engine" | Out-Null
Copy-Item -Recurse -Force "D:\代码存储\代码仓库\白银纪元\引擎层\out\build\x64-Debug\include\*" "external\engine\"
```

拉取之后：

1. 核对引擎层项目导航里本版次的「对外面」是否新增/删除了包含目录，
   如有变化同步 `CMakeLists.txt` 的 `target_include_directories(EngineCore INTERFACE ...)`；
2. 核对引擎层是否改了对外接口，如有变化本作源码需同步跟进（本版次已跟进的接口见
   《任务报告合集》中「引擎接口全面适配」版次的执行报告）；
3. 确认 `ENGINE_LIB` 指向的静态库与快照同一次构建；必要时用
   `-DENGINE_LIB=...` 覆盖；
4. 清空构建目录后重新配置（`Remove-Item -Recurse -Force build`），
   避免旧对象文件与新头文件混用。
