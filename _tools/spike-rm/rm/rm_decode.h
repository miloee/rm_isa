//===- rm_decode.h - RM v1.3.1 表驱动译码（class/funct -> Insn）--*- C++ -*-===//
#ifndef RM_RM_DECODE_H
#define RM_RM_DECODE_H

#include <cstdint>
#include <string>

#include "rm_insn.h"

namespace rm {

// 把一条 32 位 RM 指令译码成 Insn。返回 false 表示：
//   - bit0 = 1（64 位扩展，预留）；
//   - class 7（预留）；
//   - 类内 funct/subop 未定义（预留槽位）。
// 译码只做字段拆分 + 立即数缩放，不访问架构状态。
bool decode(uint32_t word, Insn& out);

// 反汇编形式（trace / --dump-trace 用），例如 "add r1, r2, r3"。
std::string format_insn(const Insn& insn);

}  // namespace rm

#endif  // RM_RM_DECODE_H
