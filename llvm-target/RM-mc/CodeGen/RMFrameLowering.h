//===- RMFrameLowering.h - RM Frame Lowering ---------------*- C++ -*-===//
#ifndef LLVM_LIB_TARGET_RM_RMFRAMELOWERING_H
#define LLVM_LIB_TARGET_RM_RMFRAMELOWERING_H

#include "llvm/CodeGen/TargetFrameLowering.h"

namespace llvm {
class RMSubtarget;

class RMFrameLowering : public TargetFrameLowering {
  const RMSubtarget &STI;

public:
  explicit RMFrameLowering(const RMSubtarget &Subtarget)
      : TargetFrameLowering(StackGrowsDown, /*StackAlignment=*/Align(8),
                            /*LocalAreaOffset=*/0),
        STI(Subtarget) {}

  void processFunctionBeforeFrameFinalized(MachineFunction &MF,
                                           RegScavenger *RS) const override;

  // 让 callee-saved 溢出槽按"寄存器号递增 -> 偏移递增"分配。这样序言里的
  // 保存序列天然是 (r8@8, r9@16, ...) 的形式，成对访存 pass 就能把它们合并
  // 成 stp（尾声明同样合并成 ldp）。默认实现给出的是递增寄存器配递减偏移，
  // 无法合并。
  bool assignCalleeSavedSpillSlots(
      MachineFunction &MF, const TargetRegisterInfo *TRI,
      std::vector<CalleeSavedInfo> &CSI) const override;
  void emitPrologue(MachineFunction &MF, MachineBasicBlock &MBB) const override;
  void emitEpilogue(MachineFunction &MF, MachineBasicBlock &MBB) const override;

  // M6: the outgoing argument area of every call site is reserved as part of
  // this function's stack frame (hasReservedCallFrame() defaults to
  // !hasFP(), and hasFP() is always false for RM), so the call-frame pseudos
  // only have to disappear: the prologue already subtracted the whole frame,
  // including MaxCallFrameSize.
  MachineBasicBlock::iterator
  eliminateCallFramePseudoInstr(MachineFunction &MF, MachineBasicBlock &MBB,
                                MachineBasicBlock::iterator MI) const override;

protected:
  bool hasFPImpl(const MachineFunction &MF) const override { return false; }
};

} // namespace llvm

#endif
