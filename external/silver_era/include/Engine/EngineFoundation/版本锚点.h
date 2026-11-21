// =============================================================================
// engine_foundation 版本锚点（构建期生成物，勿手改）
// -----------------------------------------------------------------------------
// 哈希覆盖：对外头集合（相对路径 + 内容）、构建类型、运行库口径。
// 上层由导入目标强制包含本头；头与静态库不同版次时链接期报 LNK2019。
//   哈希：b2c72425278e47cc9d89c06aee55a91df642ef62bf7b5035e1dc89ea754efbed
//   构建：Release / MD
// =============================================================================
#pragma once

/*
C / C++ 双兼容
本头会被导入目标以 /FI 强制包含进**每个**消费 TU，其中包含 C 源（如渲染层就地编入的 SDL3）。
故声明与强制引用必须分开：
  - 纯 C TU：只保留函数声明 ＋ /include 链接指令（C 语法无法承载命名空间）；
  - C++ TU：追加 inline 函数指针，保证每个 TU 都产生对该符号的引用。
*/
#ifdef __cplusplus
extern "C"
{
#endif
void byjy_stamp_engine_foundation_b2c72425278e(void);
#ifdef __cplusplus
}

namespace byjy_anchor
{
#if defined(__GNUC__) || defined(__clang__)
    __attribute__((used))
#endif
    inline void (*const engine_foundation)(void) = &byjy_stamp_engine_foundation_b2c72425278e;
}
#endif

#if defined(_MSC_VER) && defined(_M_X64)
#pragma comment(linker, "/include:byjy_stamp_engine_foundation_b2c72425278e")
#endif
