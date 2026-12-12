//===- RMInstrInfo.h - RM Instruction Information ---------*- C++ -*-===//
#ifndef LLVM_LIB_TARGET_RM_RMINSTRINFO_H
#define LLVM_LIB_TARGET_RM_RMINSTRINFO_H

#include "RMRegisterInfo.h"
#include "MCTargetDesc/RMMCTargetDesc.h"
#include "llvm/CodeGen/TargetInstrInfo.h"

#define GET_INSTRINFO_HEADER
#include "RMGenInstrInfo.inc"

namespace llvm {

class RMSubtarget;

class RMInstrInfo : public RMGenInstrInfo {
  const RMRegisterInfo RegisterInfo;

public:
  explicit RMInstrInfo(const RMSubtarget &STI);

  const RMRegisterInfo &getRegisterInfo() const { return RegisterInfo; }

  void copyPhysReg(MachineBasicBlock &MBB, MachineBasicBlock::iterator Position,
                   const DebugLoc &DL, Register DestinationRegister,
                   Register SourceRegister, bool KillSource,
                   bool RenamableDest = false,
                   bool RenamableSrc = false) const override;

  void storeRegToStackSlot(MachineBasicBlock &MBB,
                           MachineBasicBlock::iterator Position,
                           Register SourceRegister, bool IsKill, int FrameIndex,
                           const TargetRegisterClass *RegisterClass,
                           Register VReg,
                           MachineInstr::MIFlag Flags = MachineInstr::NoFlags) const override;

  bool analyzeBranch(MachineBasicBlock &MBB, MachineBasicBlock *&TBB,
                     MachineBasicBlock *&FBB,
                     SmallVectorImpl<MachineOperand> &Cond,
                     bool AllowModify) const override;

  bool reverseBranchCondition(
      SmallVectorImpl<MachineOperand> &Cond) const override;

  unsigned removeBranch(MachineBasicBlock &MBB,
                        int *BytesRemoved = nullptr) const override;

  unsigned insertBranch(MachineBasicBlock &MBB, MachineBasicBlock *TBB,
                        MachineBasicBlock *FBB, ArrayRef<MachineOperand> Cond,
                        const DebugLoc &DL,
                        int *BytesAdded = nullptr) const override;

  void loadRegFromStackSlot(MachineBasicBlock &MBB,
                            MachineBasicBlock::iterator Position,
                            Register DestinationRegister, int FrameIndex,
                            const TargetRegisterClass *RegisterClass,
                            Register VReg, unsigned SubReg = 0,
                            MachineInstr::MIFlag Flags = MachineInstr::NoFlags) const override;

  // --- 分支放松（BranchRelaxation）需要的钩子 ---
  // 注意：BranchRelaxation 会对块尾的**任意**终止指令调用这些钩子，
  // 包括没有目标块的 RET / BRIND，所以必须返回"没有目标块"而不是断言。
  // 条件分支的 off12 只能编码 ±2048 字节，大函数里跨整个函数的条件分支会溢出。
  // 没有这些钩子时 BranchRelaxation 无法工作，溢出会被 patchImm 静默截断成
  // 一个完全不同的目标（Embench nsichneu 的 benchmark_body 有 16.6 KB，正是
  // 这样跑成了死循环）。
  // BranchRelaxation 用它算基本块大小。不实现时基类返回 ~0U，
  // 块大小变成天文数字，放松循环永远收敛不了（表现为 llc 挂死）。
  unsigned getInstSizeInBytes(const MachineInstr &MI) const override;

  bool isBranchOffsetInRange(unsigned BranchOpc, int64_t BrOffset) const override;

  MachineBasicBlock *getBranchDestBlock(const MachineInstr &MI) const override;

  void insertIndirectBranch(MachineBasicBlock &MBB, MachineBasicBlock &DestBB,
                            MachineBasicBlock &RestoreBB, const DebugLoc &DL,
                            int64_t BrOffset, RegScavenger *RS) const override;
};

} // namespace llvm

#endif
