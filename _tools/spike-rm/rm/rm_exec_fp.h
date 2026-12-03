//===- rm_exec_fp.h - FP 算术 / FMA / 比较 / 转换 / fclass 执行 -*- C++ -*-===//
#ifndef RM_EXEC_FP_H
#define RM_EXEC_FP_H

#include "rm_insn.h"

namespace rm {

class Processor;

// 执行一组指令；返回 false 表示该 (group,op) 未实现/非法（调用方按非法指令陷阱处理）。
// 执行器只通过 Processor 的公开接口读写架构状态与内存（rm_processor.h）。
bool exec_fp(Processor& proc, const Insn& insn);

}  // namespace rm

#endif  // RM_EXEC_FP_H
