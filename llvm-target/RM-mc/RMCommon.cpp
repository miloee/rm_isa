//===- RMCommon.cpp - RM target common helpers ------------*- C++ -*-===//
//
// MC-only 阶段的组件库占位：LLVM 的 llvm_expand_pseudo_components 要求
// LLVM_TARGETS_TO_BUILD 里的每个 target 至少有一个 LLVMRM* 库。
// 进入 CodeGen（M2）后这里会被 RMCodeGen 取代。
//
//===----------------------------------------------------------------------===//

namespace llvm {
namespace RM {
// 避免空 TU。
int RMComponentAnchor = 0;
} // namespace RM
} // namespace llvm
