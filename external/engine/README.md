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

从引擎层复制而来，只取头文件（不含任何 `.cpp`，故不会被本作误编译）：

| 来源 | 内容 |
| --- | --- |
| `引擎层/common/` | 引擎层预编译头 |
| `引擎层/src/` | 引擎各模块头 |
| `引擎层/external/` | bullet3 / glm / Json / glfw 的对外头 |

合计约 655 个文件、4.6 MB。

## 本地补丁

本快照并非逐字复制，含以下本地补丁。**重新拉取快照后需要重新施加**：

### 1. `src/core/event/Event_Broker/事件中转器.h`

补回 `Event_Broker::info_register` 声明。

原因：引擎层工作区已把 `info_register` 并入 `attach`，但本作链接的 `EngineCore.lib`
（2026-09-26 构建）中仍是 `info_register` 的实现，且本作
`source/communication/事件总线.cpp` 与 `source/communication/配置装载.cpp`
两处都在调用它。

移除条件：引擎层重建静态库、且本作跟进新接口（改用 `attach`）之后。

## 重新拉取

引擎层稳定后，在**本仓库根目录**执行（cmd）：

```
robocopy "D:\代码存储\代码仓库\白银纪元\引擎层\common" "external\engine\common" *.h *.hpp /S /NFL /NDL /NJH /NJS
robocopy "D:\代码存储\代码仓库\白银纪元\引擎层\src" "external\engine\src" *.h *.hpp /S /NFL /NDL /NJH /NJS
robocopy "D:\代码存储\代码仓库\白银纪元\引擎层\external" "external\engine\external" *.h *.hpp *.inl /S /NFL /NDL /NJH /NJS
```

拉取之后：

1. 重新施加本文档「本地补丁」一节里的改动。
2. 确认 `EngineCore.lib` 与快照头的接口版本一致。引擎层若改了对外接口，本作源码需同步跟进。
3. 清理构建目录后重新配置（`rmdir /s /q build`），避免旧的对象文件与新头文件混用。
