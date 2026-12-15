//===--- RM.h - Declare RM (RISC-V MILO) target feature support --*- C++ -*-===//
//
// Part of the LLVM Project, under the Apache License v2.0 with LLVM Exceptions.
// See https://llvm.org/LICENSE.txt for license information.
// SPDX-License-Identifier: Apache-2.0 WITH LLVM-exception
//
//===----------------------------------------------------------------------===//
//
// This file declares RM TargetInfo objects.
//
// RM 是 64 位统一寄存器 ISA：64 个 64 位通用寄存器 r0..r63（没有硬连零寄存
// 器，r63 由编译器保留作软件零），没有独立的浮点寄存器文件（f32/f64 直接放在
// GPR 里）。这些性质决定了 TargetInfo 的几个关键设置：
//
//   * 指针/长整型 64 位，LP64 布局；
//   * 只有一套寄存器类，所以 GCCRegNames 就是 r0..r63；
//   * MaxAtomicInlineWidth = 64（ISA 有 amo*.w/.d 与 cas.w/cas.d，没有 LR/SC；
//     编译器侧目前只把 i64 atomicrmw 选到 AMO，cmpxchg 尚未下沉）。
//
//===----------------------------------------------------------------------===//

#ifndef LLVM_CLANG_LIB_BASIC_TARGETS_RM_H
#define LLVM_CLANG_LIB_BASIC_TARGETS_RM_H

#include "clang/Basic/TargetInfo.h"
#include "clang/Basic/TargetOptions.h"
#include "llvm/Support/Compiler.h"
#include "llvm/TargetParser/Triple.h"

namespace clang {
namespace targets {

class LLVM_LIBRARY_VISIBILITY RMTargetInfo : public TargetInfo {
  std::string CPU;

  static const TargetInfo::GCCRegAlias GCCRegAliases[];
  static const char *const GCCRegNames[];

public:
  RMTargetInfo(const llvm::Triple &Triple, const TargetOptions &)
      : TargetInfo(Triple) {
    // RM 没有原生 f128（标量浮点只有 f16/f32/f64，都在 GPR 里）。
    // 若把 long double 定为 128 位，printf 这类用 long double 的库代码会
    // 需要 __floatsitf/__eqtf2 之类软浮点辅助函数，而 RM 没有 compiler-rt。
    // 因此 long double = double（64 位），与 32 位目标（如 arm）一致。
    LongDoubleWidth = 64;
    LongDoubleAlign = 64;
    LongDoubleFormat = &llvm::APFloat::IEEEdouble();
    SuitableAlign = 128;
    WCharType = SignedInt;
    WIntType = UnsignedInt;

    // 统一寄存器文件：f32/f64 也放在 GPR 里，所以没有独立的浮点寄存器类。
    LongWidth = LongAlign = PointerWidth = PointerAlign = 64;
    IntMaxType = SignedLong;
    Int64Type = SignedLong;

    SizeType = UnsignedLong;
    PtrDiffType = SignedLong;
    IntPtrType = SignedLong;
    ProcessIDType = SignedInt;

    // ISA 有 amo*.d（64 位原子读改写），但没有 CAS/LR-SC。
    MaxAtomicPromoteWidth = MaxAtomicInlineWidth = 64;

    MCountName = "_mcount";
    HasFloat16 = true;
    // RM **没有 FP 状态/控制寄存器**（没有 fcsr，也没有舍入模式/异常标志），
    // 所以不支持严格浮点：HasStrictFP 保持 false。
    // 若声明为 true，clang 会把 -frounding-math 变成 llvm.experimental.constrained.*
    // 内建，后端又不认识 STRICT_* 节点，选择阶段直接崩（musl 的 exp/exp2/fma/
    // fmaf/pow 就是这么挂的）。保持 false 时 clang 会打一条 warning 并禁用
    // RoundingMath，退回普通 FP 运算。
    resetDataLayout();
  }

  bool hasBitIntType() const override { return true; }

  size_t getMaxBitIntWidth() const override {
    return llvm::IntegerType::MAX_INT_BITS;
  }

  bool setCPU(StringRef Name) override {
    CPU = Name;
    return true;
  }

  bool isValidCPUName(StringRef Name) const override { return true; }

  void fillValidCPUList(SmallVectorImpl<StringRef> &Values) const override {}

  void getTargetDefines(const LangOptions &Opts,
                        MacroBuilder &Builder) const override;

  ArrayRef<const char *> getGCCRegNames() const override;

  ArrayRef<TargetInfo::GCCRegAlias> getGCCRegAliases() const override;

  BuiltinVaListKind getBuiltinVaListKind() const override {
    return TargetInfo::VoidPtrBuiltinVaList;
  }

  llvm::SmallVector<Builtin::InfosShard> getTargetBuiltins() const override {
    return {};
  }

  bool validateAsmConstraint(const char *&Name,
                             TargetInfo::ConstraintInfo &Info) const override {
    // 注意：这是纯虚函数，基类没有"通用约束"的 fallback。只放行 I/J 的话，
    // 'r' 会被当成未知约束，clang 在处理模板里的 %0 时把它当立即数展开，
    // 于是内联汇编操作数变成空串，报
    //   invalid operand in inline asm: 'mv r18, $1 ; jr $0'
    // （musl 的 __unmapself 用 CRTJMP 宏就是这种写法）。
    switch (*Name) {
    default:
      return false;
    case 'r':
      // 任意通用寄存器 r0..r63。
      Info.setAllowsRegister();
      return true;
    case 'm':
      // 内存操作数（后端 SelectInlineAsmMemoryOperand 已支持）。
      Info.setAllowsMemory();
      return true;
    case 'i':
    case 'n':
      // 编译期立即数。
      Info.setRequiresImmediate();
      return true;
    case 'I':
      // addi/lui 类 12 位有符号立即数。
      Info.setRequiresImmediate(-2048, 2047);
      return true;
    case 'J':
      // 整数零。
      Info.setRequiresImmediate(0);
      return true;
    }
  }

  std::string_view getClobbers() const override { return ""; }

  bool hasFeature(StringRef Feature) const override { return false; }

  // 调用约定：CC_RM 是 RM 自己的约定，C 和 fastcc 都接受。
  CallingConvCheckResult checkCallingConvention(CallingConv CC) const override {
    switch (CC) {
    case CC_C:
      return CCCR_OK;
    default:
      return CCCR_Warning;
    }
  }

  // 异常数据寄存器（_Unwind_Exception 的私有字段）。RM 用 r21/r22 传返回值，
  // 这里沿用相同的分配顺序。
  int getEHDataRegisterNumber(unsigned RegNo) const override {
    if (RegNo == 0)
      return 21;
    if (RegNo == 1)
      return 22;
    return -1;
  }
};

} // namespace targets
} // namespace clang

#endif // LLVM_CLANG_LIB_BASIC_TARGETS_RM_H
