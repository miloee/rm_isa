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

namespace {
// 把 |V| 拆成 lu12i 的 4K 单位 Q 和残差 R（R 用 addi 块补齐）。
// lu12i 的立即数是 18 位有符号（[-131072, 131071]），Q 落在该范围内。
void splitFrameOffset(int64_t V, int64_t &Q, int64_t &R) {
  Q = V >= 0 ? V / 4096 : -((-V + 4095) / 4096);
  R = V - Q * 4096;
  if (R >= 2048) {
    ++Q;
    R -= 4096;
  }
}

// 把常量 V 累加进 Reg（addi 只有 11 位有符号立即数，超出部分拆块）。
void addImmChunked(MachineBasicBlock &MBB, MachineBasicBlock::iterator I,
                   const DebugLoc &DL, const RMInstrInfo &TII, Register Reg,
                   int64_t V) {
  while (V > 1023) {
    BuildMI(MBB, I, DL, TII.get(RM::ADDI), Reg).addReg(Reg).addImm(1023);
    V -= 1023;
  }
  while (V < -1024) {
    BuildMI(MBB, I, DL, TII.get(RM::ADDI), Reg).addReg(Reg).addImm(-1024);
    V += 1024;
  }
  if (V)
    BuildMI(MBB, I, DL, TII.get(RM::ADDI), Reg).addReg(Reg).addImm(V);
}
} // namespace

bool RMRegisterInfo::eliminateFrameIndex(MachineBasicBlock::iterator II,
                                         int SPAdj, unsigned FIOperandNum,
                                         RegScavenger *RS) const {
  MachineInstr &MI = *II;
  MachineBasicBlock &MBB = *MI.getParent();
  MachineFunction &MF = *MBB.getParent();
  const RMFrameLowering *TFI = getFrameLowering(MF);
  const MachineFrameInfo &MFI = MF.getFrameInfo();
  const RMSubtarget &STI = MF.getSubtarget<RMSubtarget>();
  const RMInstrInfo &TII = *STI.getInstrInfo();
  const DebugLoc &DL = MI.getDebugLoc();
  int FrameIndex = MI.getOperand(FIOperandNum).getIndex();
  int64_t Offset = MFI.getObjectOffset(FrameIndex) +
                   (int64_t)MFI.getStackSize() + SPAdj;

  // 情形一：ADDI rd, sp, frameindex——"取局部对象地址"。ADDI 的立即数只有
  // 11 位有符号（[-1024, 1023]），大栈帧（filterbank 的 4 个 float[256]
  // 局部数组，偏移 3080）会被直接截断成 -1016，地址落到栈帧外面，运行期
  // 变成"野指针 + 越界访问"。这里改成 lu12i + addi 链 + add rd, rd, sp：
  // 只用目标寄存器 rd 本身做累加，不需要额外的临时寄存器。
  if (MI.getOpcode() == RM::ADDI && (Offset < -1024 || Offset > 1023)) {
    Register Rd = MI.getOperand(0).getReg();
    int64_t Q, R;
    splitFrameOffset(Offset, Q, R);
    BuildMI(MBB, MI, DL, TII.get(RM::LU12I), Rd).addImm(Q);
    addImmChunked(MBB, MI, DL, TII, Rd, R);
    // 原 ADDI 变成 add rd, rd, sp
    MI.setDesc(TII.get(RM::ADD));
    MI.getOperand(1).setReg(Rd);
    MI.getOperand(1).setIsKill(false);
    MI.getOperand(FIOperandNum).ChangeToRegister(RM::R18, /*isDef=*/false);
    return true;
  }

  // 情形二：访存的地址位移。LD/SD 等的 12 位立即数按访问宽度缩放，
  // 可用范围是 [-2048*Size, 2047*Size]。超出时借一个临时寄存器把基址
  // 算出来（PEI 阶段的 RegScavenger 负责挑一个不冲突的寄存器）。
  if (MI.getOpcode() != RM::ADDI && RS) {
    int64_t Size = 1;
    if (!MI.memoperands_empty())
      if (const MachineMemOperand *MMO = *MI.memoperands_begin())
        Size = (int64_t)MMO->getSize().getValue();
    int64_t Lo = -(int64_t)2048 * Size;
    int64_t Hi = 2047 * Size;
    if (Size && (Offset < Lo || Offset > Hi)) {
      Register Scratch = RS->scavengeRegisterBackwards(
          RM::GPRRegClass, MachineBasicBlock::iterator(MI), /*RestoreAfter=*/false,
          /*SPAdj=*/0, /*AllowSpill=*/false);
      if (Scratch) {
        int64_t Q, R;
        splitFrameOffset(Offset, Q, R);
        BuildMI(MBB, MI, DL, TII.get(RM::LU12I), Scratch).addImm(Q);
        addImmChunked(MBB, MI, DL, TII, Scratch, R);
        BuildMI(MBB, MI, DL, TII.get(RM::ADD), Scratch)
            .addReg(RM::R18)
            .addReg(Scratch);
        MI.getOperand(FIOperandNum).ChangeToRegister(Scratch, /*isDef=*/false);
        return true;
      }
    }
  }

  MI.getOperand(FIOperandNum).ChangeToImmediate(Offset);
  return false;
}

Register RMRegisterInfo::getFrameRegister(const MachineFunction &MF) const {
  return RM::R18;
}
