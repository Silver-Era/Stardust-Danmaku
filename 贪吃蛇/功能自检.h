#ifndef THIS_SELF_TEST_H
#define THIS_SELF_TEST_H

/*
功能自检

设计来源：旧实现 功能测试器.h / 功能测试器.cpp（旧实现仅保留零散手工测试，未纳入构建）
落点说明：
<1>由类 Tester 改为无头函数 run_self_test，便于以 --self-test 参数触发
<2>覆盖业务层可公开验证的关键路径：位段编码、方向映射、二分查找、
   四叉树智能创建/单点/范围/合并、角色管理器行动与履带队列稳定性

返回：失败项数量（0 表示全部通过）
*/

namespace Gluttonous_Snake
{
	//运行无头自检
	int run_self_test(void);
}

#endif