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
//   * MaxAtomicInlineWidth = 64（ISA 有 amo*.d，但没有 CAS/LR-SC）。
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
    LongDoubleWidth = 128;
    LongDoubleAlign = 128;
    LongDoubleFormat = &llvm::APFloat::IEEEquad();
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
    HasStrictFP = true;
    HasBitIntType = true;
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
    // r0..r63 由 GCCRegNames 统一处理；这里只放行通用立即数约束。
    switch (*Name) {
    default:
      return false;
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
    case CC_Fast:
    case CC_Swift:
    case CC_PreserveMost:
    case CC_PreserveAll:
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
