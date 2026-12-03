//===- RMRegisterInfo.cpp - RM Register Information --------*- C++ -*-===//
#include "RMRegisterInfo.h"
#include "RMFrameLowering.h"
#include "RMSubtarget.h"
#include "llvm/CodeGen/MachineFrameInfo.h"
#include "llvm/CodeGen/MachineFunction.h"
#include "llvm/CodeGen/MachineInstrBuilder.h"
#include "llvm/CodeGen/MachineRegisterInfo.h"
#include "llvm/CodeGen/RegisterScavenging.h"

using namespace llvm;

#define GET_REGINFO_TARGET_DESC
#include "RMGenRegisterInfo.inc"

RMRegisterInfo::RMRegisterInfo() : RMGenRegisterInfo(RM::R16) {}

const uint16_t *RMRegisterInfo::getCalleeSavedRegs(const MachineFunction *MF) const {
  static const uint16_t CalleeSavedRegs[] = {RM::R18, 0};
  return CalleeSavedRegs;
}

const uint32_t *RMRegisterInfo::getCallPreservedMask(const MachineFunction &MF,
                                                     CallingConv::ID) const {
  static const uint32_t Mask = 0;
  return &Mask;
}

BitVector RMRegisterInfo::getReservedRegs(const MachineFunction &MF) const {
  BitVector Reserved(getNumRegs());
  Reserved.set(RM::R18);  // sp
  // r16 是链接/返回地址寄存器：若让寄存器分配器把它当普通可分配寄存器，
  // 无调用的叶子函数不会保存 ra，任何用到 r16 的虚拟寄存器都会覆盖返回地址，
  // 函数返回时跳到垃圾地址（CoreMark 的 core_init_matrix 暴露了这一点）。
  Reserved.set(RM::R16);  // ra
  return Reserved;
}

bool RMRegisterInfo::eliminateFrameIndex(MachineBasicBlock::iterator II,
                                         int SPAdj, unsigned FIOperandNum,
                                         RegScavenger *RS) const {
  MachineInstr &MI = *II;
  MachineFunction &MF = *MI.getParent()->getParent();
  const RMFrameLowering *TFI = getFrameLowering(MF);
  const MachineFrameInfo &MFI = MF.getFrameInfo();
  int FrameIndex = MI.getOperand(FIOperandNum).getIndex();
  int Offset = MFI.getObjectOffset(FrameIndex) + (int)MFI.getStackSize() + SPAdj;
  MI.getOperand(FIOperandNum).ChangeToImmediate(Offset);
  return false;
}

Register RMRegisterInfo::getFrameRegister(const MachineFunction &MF) const {
  return RM::R18;
}
