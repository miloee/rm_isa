//===- RMTargetTransformInfo.h - RM TTI --------------------*- C++ -*-===//
#ifndef LLVM_LIB_TARGET_RM_RMTARGETTRANSFORMINFO_H
#define LLVM_LIB_TARGET_RM_RMTARGETTRANSFORMINFO_H

#include "RMSubtarget.h"
#include "RMTargetMachine.h"
#include "llvm/Analysis/TargetTransformInfo.h"
#include "llvm/CodeGen/BasicTTIImpl.h"

#include <tuple>

namespace llvm {

class RMTTIImpl final : public BasicTTIImplBase<RMTTIImpl> {
  using BaseT = BasicTTIImplBase<RMTTIImpl>;
  friend BaseT;

  const RMSubtarget *ST;
  const RMTargetLowering *TLI;

  const RMSubtarget *getST() const { return ST; }
  const RMTargetLowering *getTLI() const { return TLI; }

public:
  explicit RMTTIImpl(const RMTargetMachine *TM, const Function &F)
      : BaseT(TM, F.getDataLayout()),
        ST(TM->getSubtargetImpl(F)),
        TLI(ST->getTargetLowering()) {}

  // 与 RISC-V 后端同样的 LSR 目标代价序：指令条数优先，并把"循环内要先算
  // 一条 add 才能得到基址"（NumBaseAdds）折算成一个额外寄存器。
  // 默认代价序（NumRegs 优先）会把两个指针归纳变量合并成一个 base+index，
  // 在 RM 上每个访存都要多一条 add（RM 没有寄存器变址寻址），动态指令数反而
  // 变多——strcpy 这类循环每轮白付一条 add。
  bool isLSRCostLess(const TargetTransformInfo::LSRCost &C1,
                     const TargetTransformInfo::LSRCost &C2) const {
    unsigned C1NumRegs = C1.NumRegs + (C1.NumBaseAdds != 0);
    unsigned C2NumRegs = C2.NumRegs + (C2.NumBaseAdds != 0);
    return std::tie(C1.Insns, C1NumRegs, C1.AddRecCost, C1.NumIVMuls,
                    C1.NumBaseAdds, C1.ScaleCost, C1.ImmCost, C1.SetupCost) <
           std::tie(C2.Insns, C2NumRegs, C2.AddRecCost, C2.NumIVMuls,
                    C2.NumBaseAdds, C2.ScaleCost, C2.ImmCost, C2.SetupCost);
  }
};

} // namespace llvm

#endif
