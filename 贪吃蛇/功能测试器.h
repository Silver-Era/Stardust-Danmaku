#ifndef THIS_FUNCTION_TESTER_H
#define THIS_FUNCTION_TESTER_H

#include "前置头文件包含.h"

/*
功能测试器
提供纯逻辑层的无头自检流程
不依赖窗口，可在命令行直接运行验证核心功能
*/

namespace snake
{
	//运行全部自检项目
	//返回失败项目数量，0 表示全部通过
	int run_self_test();
}

#endif