#ifndef 星屑弹幕_配置装载_H
#define 星屑弹幕_配置装载_H

#include "../foundation/前置头文件包含.h"

/*
配置装载
设置的持久化入口：启动时装载，改动后延迟合并写回

装载链路（引擎 → 本作）：
先把本模块以"与路由文件 module 字段完全一致的名字"注册进事件中转站，
再接线引擎 Config_Loader 并执行一次扫描。Config_Loader 会把每条路由读出的
JSON 包装成 category="Config"/tag="Load"/target_object=<模块名> 的事件发出，
target_object 已在册，故该事件走"定向投递"直送本模块的接收回调。

退路：
引擎链路不可用（缺失路由文件、模块名对不上等）时自动回退为直接读取配置文件，
并打印实际读取路径。装载失败只会退化为"不经过引擎"，不会让游戏失去设置能力。

写回：
设置界面任何一项改动后调用 mark_dirty()，此后每帧 tick(dt) 累计时间，
累计满 write_delay 秒才落盘一次——连续拖动滑条只产生一次写入；
退出前调用 flush() 强制落盘，避免最后一刻的改动丢失。

配置文件位置（引擎 Config_Loader 的基目录固定为可执行文件所在目录）：
<可执行文件目录>/assets/config/设置.json
清理构建目录会连同设置一并删除，此时缺失的文件按默认值重建。
*/

namespace Stardust_Barrage::config
{
        //装载设置：先走引擎 Config_Loader，未送达则回退直接读取文件
        //至少一条通路成功返回 true
        bool load(engine::Event_Broker& broker);

        //标记设置已改动：安排一次延迟写回
        void mark_dirty(void);
        //逐帧推进：延迟到点则写回文件
        void tick(float dt);
        //立即写回（退出前调用；无改动则不写）
        void flush(void);

        //配置文件绝对路径（供日志与排查）
        string file_path(void);
}

#endif