//===--- RM.cpp - RM ABI implementation -----------------------------------===//
//
// Part of the LLVM Project, under the Apache License v2.0 with LLVM Exceptions.
// See https://llvm.org/LICENSE.txt for license information.
// SPDX-License-Identifier: Apache-2.0 WITH LLVM-exception
//
//===----------------------------------------------------------------------===//
//
// This file implements the ABI for RM (RISC-V MILO), see docs/RM-ABI-v1.md.
//
//   * 8 argument registers r21..r28, returns in r21/r22; all scalar types
//     (integers and f16/bf16/f32/f64) use the same GPRs (unified register
//     file);
//   * aggregates (structs/unions/complex) of at most 16 bytes are passed and
//     returned in up to two integer registers; because FP values live in the
//     same GPRs every aggregate can be coerced to an integer type (no
//     integer/FP classification like the RISC-V or AArch64 ABIs);
//   * larger aggregates are passed by reference (byval pointer in one GPR)
//     and returned through a hidden sret pointer, which occupies r21;
//   * va_list is a single pointer (ARM32 AAPCS style) into the register save
//     area / stack argument area, 8-byte slots; variadic arguments follow the
//     same classification.
//
//===----------------------------------------------------------------------===//

#include "ABIInfoImpl.h"
#include "TargetInfo.h"

using namespace clang;
using namespace clang::CodeGen;

namespace {

class RMABIInfo : public DefaultABIInfo {
public:
  RMABIInfo(CodeGenTypes &CGT) : DefaultABIInfo(CGT) {}

  void computeInfo(CGFunctionInfo &FI) const override;

  RValue EmitVAArg(CodeGenFunction &CGF, Address VAListAddr, QualType Ty,
                   AggValueSlot Slot) const override;

private:
  ABIArgInfo classifyArgumentType(QualType Ty) const;
  ABIArgInfo classifyReturnType(QualType RetTy) const;
  ABIArgInfo coerceSmallAggregate(QualType Ty) const;
};

class RMTargetCodeGenInfo : public TargetCodeGenInfo {
public:
  RMTargetCodeGenInfo(CodeGenTypes &CGT)
      : TargetCodeGenInfo(std::make_unique<RMABIInfo>(CGT)) {}
};

} // namespace

// Aggregates of at most 16 bytes go in up to two GPRs.  With a unified
// register file every aggregate can be coerced to integers: no HFA / FP
// classification is needed.
ABIArgInfo RMABIInfo::coerceSmallAggregate(QualType Ty) const {
  uint64_t Size = getContext().getTypeSize(Ty);
  unsigned Alignment = getContext().getTypeAlign(Ty);
  if (Size <= 64)
    return ABIArgInfo::getDirect(
        llvm::IntegerType::get(getVMContext(), Size));
  if (Alignment == 128)
    return ABIArgInfo::getDirect(
        llvm::IntegerType::get(getVMContext(), 128));
  return ABIArgInfo::getDirect(
      llvm::ArrayType::get(llvm::IntegerType::get(getVMContext(), 64), 2));
}

ABIArgInfo RMABIInfo::classifyArgumentType(QualType Ty) const {
  Ty = useFirstFieldIfTransparentUnion(Ty);

  if (isAggregateTypeForABI(Ty)) {
    // Records with non-trivial copy constructors / destructors are passed
    // indirectly (C++ ABI hook; for C it is always RAA_Default).
    if (CGCXXABI::RecordArgABI RAA = getRecordArgABI(Ty, getCXXABI()))
      return getNaturalAlignIndirect(Ty, getDataLayout().getAllocaAddrSpace(),
                                     RAA == CGCXXABI::RAA_DirectInMemory);
    // Empty records occupy no argument register.
    if (isEmptyRecord(getContext(), Ty, true) &&
        getContext().getTypeSize(Ty) == 0)
      return ABIArgInfo::getIgnore();
    if (getContext().getTypeSize(Ty) <= 128)
      return coerceSmallAggregate(Ty);
    // Larger aggregates are passed by reference (byval pointer in one GPR).
    return getNaturalAlignIndirect(
        Ty, /*AddrSpace=*/getDataLayout().getAllocaAddrSpace(),
        /*ByVal=*/true);
  }

  // Scalars follow the default C rules (same as DefaultABIInfo).
  if (const auto *ED = Ty->getAsEnumDecl())
    Ty = ED->getIntegerType();

  ASTContext &Context = getContext();
  if (const auto *EIT = Ty->getAs<BitIntType>())
    if (EIT->getNumBits() >
        Context.getTypeSize(Context.getTargetInfo().hasInt128Type()
                                ? Context.Int128Ty
                                : Context.LongLongTy))
      return getNaturalAlignIndirect(Ty, getDataLayout().getAllocaAddrSpace());

  return (isPromotableIntegerTypeForABI(Ty)
              ? ABIArgInfo::getExtend(Ty, CGT.ConvertType(Ty))
              : ABIArgInfo::getDirect());
}

ABIArgInfo RMABIInfo::classifyReturnType(QualType RetTy) const {
  if (RetTy->isVoidType())
    return ABIArgInfo::getIgnore();

  if (isAggregateTypeForABI(RetTy)) {
    if (isEmptyRecord(getContext(), RetTy, true) &&
        getContext().getTypeSize(RetTy) == 0)
      return ABIArgInfo::getIgnore();
    if (getContext().getTypeSize(RetTy) <= 128)
      return coerceSmallAggregate(RetTy);
    // Large aggregates are returned via a hidden sret pointer in r21.
    return getNaturalAlignIndirect(RetTy,
                                   getDataLayout().getAllocaAddrSpace());
  }

  if (const auto *ED = RetTy->getAsEnumDecl())
    RetTy = ED->getIntegerType();
  if (const auto *EIT = RetTy->getAs<BitIntType>())
    if (EIT->getNumBits() > getContext().getTypeSize(getContext().Int128Ty))
      return getNaturalAlignIndirect(RetTy,
                                     getDataLayout().getAllocaAddrSpace());

  return (isPromotableIntegerTypeForABI(RetTy) ? ABIArgInfo::getExtend(RetTy)
                                               : ABIArgInfo::getDirect());
}

void RMABIInfo::computeInfo(CGFunctionInfo &FI) const {
  if (!getCXXABI().classifyReturnType(FI))
    FI.getReturnInfo() = classifyReturnType(FI.getReturnType());
  for (auto &I : FI.arguments())
    I.info = classifyArgumentType(I.type);
}

RValue RMABIInfo::EmitVAArg(CodeGenFunction &CGF, Address VAListAddr,
                            QualType Ty, AggValueSlot Slot) const {
  // The RM va_list is a single pointer into the 8-byte argument slots of the
  // register save area (which is followed by the stack argument area).
  // Aggregates of at most 16 bytes are stored directly in one/two slots;
  // larger ones are passed by reference, so a pointer is stored in the slot.
  CharUnits SlotSize = CharUnits::fromQuantity(8);
  if (isEmptyRecord(getContext(), Ty, true))
    return Slot.asRValue();
  auto TInfo = getContext().getTypeInfoInChars(Ty);
  bool IsIndirect = TInfo.Width > 2 * SlotSize;
  return emitVoidPtrVAArg(CGF, VAListAddr, Ty, IsIndirect, TInfo, SlotSize,
                          /*AllowHigherAlign=*/true, Slot);
}

std::unique_ptr<TargetCodeGenInfo>
CodeGen::createRMTargetCodeGenInfo(CodeGenModule &CGM) {
  return std::make_unique<RMTargetCodeGenInfo>(CGM.getTypes());
}
