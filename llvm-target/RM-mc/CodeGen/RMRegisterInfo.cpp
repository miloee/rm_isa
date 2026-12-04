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
  // 由 RMCallingConv.td 的 CSR_RM 生成（sp + 若干通用寄存器）。
  // 之前手写为只有 R18，导致跨调用几乎所有值都要溢出到栈。
  return CSR_RM_SaveList;
}

const uint32_t *RMRegisterInfo::getCallPreservedMask(const MachineFunction &MF,
                                                     CallingConv::ID) const {
  // 调用保留寄存器掩码与 CSR_RM 保持一致；之前返回全 0（调用破坏一切），
  // 这是 CoreMark 指令数偏多的另一个主因。
  return CSR_RM_RegMask;
}

BitVector RMRegisterInfo::getReservedRegs(const MachineFunction &MF) const {
  BitVector Reserved(getNumRegs());
  Reserved.set(RM::R18);  // sp
  // r16 是链接/返回地址寄存器：若让寄存器分配器把它当普通可分配寄存器，
  // 无调用的叶子函数不会保存 ra，任何用到 r16 的虚拟寄存器都会覆盖返回地址，
  // 函数返回时跳到垃圾地址（CoreMark 的 core_init_matrix 暴露了这一点）。
  Reserved.set(RM::R16);  // ra
  // r15(c15) 作为条件执行（csel/cmov）的"条件传送寄存器"：CSEL_CG 伪指令
  // 展开为 "mv r15, cond; csel ..., r15"，把任意 GPR 条件值搬进 c0-c15 区。
  // 保留它，避免寄存器分配器在其上放活值。
  Reserved.set(RM::R15);  // c15 条件传送寄存器
  // r63 作为"编译器零寄存器"：由 emitPrologue 在入口清零，之后只读。
  // RM 的 r0 不是硬连零，但编译器可以自己保留一个恒为零的寄存器，
  // 让 li rd, small 变成一条 addi rd, r63, imm（而不是 lu12i+addi 两条）。
  Reserved.set(RM::R63);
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
