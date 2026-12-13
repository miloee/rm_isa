//===- RMFrameLowering.cpp - RM Frame Lowering -------------*- C++ -*-===//
#include "RMFrameLowering.h"
#include "RMMachineFunctionInfo.h"
#include "RMSubtarget.h"
#include "llvm/CodeGen/MachineFrameInfo.h"
#include "llvm/CodeGen/MachineFunction.h"
#include "llvm/CodeGen/MachineInstrBuilder.h"
#include "llvm/CodeGen/MachineRegisterInfo.h"
#include "llvm/CodeGen/TargetOpcodes.h"
#include "llvm/MC/MCDwarf.h"

using namespace llvm;

static void adjustSP(MachineBasicBlock &MBB, MachineBasicBlock::iterator I,
                     const DebugLoc &DL, const RMFrameLowering &TFI,
                     int64_t Amount, const RMInstrInfo &TII) {
  // ADDI 的立即数是 11 位有符号（[-1024, 1023]）；之前错用 [-2048, 2047]，
  // 1280 之类的帧大小会被截断成 +768，导致 esp 漂移/栈帧错位（CoreMark -O0 触发）。
  if (Amount >= -1024 && Amount <= 1023) {
    BuildMI(MBB, I, DL, TII.get(RM::ADDI), RM::R18)
        .addReg(RM::R18)
        .addImm(Amount);
    return;
  }
  // 大偏移：lu12i hi + 若干 addi 块物化常量，再加到 sp 上。
  // addi 只有 11 位有符号立即数（[-1024, 1023]），残余部分要拆块。
  int64_t V = Amount;
  int64_t Q = V >= 0 ? V / 4096 : -((-V + 4095) / 4096);
  int64_t R = V - Q * 4096;
  if (R >= 2048) {
    ++Q;
    R -= 4096;
  }
  // 大帧调整的 scratch。adjustSP 只出现在序言/尾声（此时没有本函数的活值），
  // 所以直接用它不需要 scavenger。注意 r53 目前在调用指令的 Defs 里
  // （caller-clobbered），但**没有**在 getReservedRegs 里保留——如果将来
  // 出现 shrink-wrapping 或多个尾声夹着活值的情况，需要把它也保留掉。
  BuildMI(MBB, I, DL, TII.get(RM::LU12I), RM::R53).addImm(Q);
  while (R > 1023) {
    BuildMI(MBB, I, DL, TII.get(RM::ADDI), RM::R53)
        .addReg(RM::R53)
        .addImm(1023);
    R -= 1023;
  }
  while (R < -1024) {
    BuildMI(MBB, I, DL, TII.get(RM::ADDI), RM::R53)
        .addReg(RM::R53)
        .addImm(-1024);
    R += 1024;
  }
  if (R)
    BuildMI(MBB, I, DL, TII.get(RM::ADDI), RM::R53)
        .addReg(RM::R53)
        .addImm(R);
  BuildMI(MBB, I, DL, TII.get(RM::ADD), RM::R18)
      .addReg(RM::R18)
      .addReg(RM::R53);
}

void RMFrameLowering::processFunctionBeforeFrameFinalized(
    MachineFunction &MF, RegScavenger * /*RS*/) const {
  MachineFrameInfo &MFI = MF.getFrameInfo();
  if (!MFI.hasCalls())
    return;
  auto *FI = MF.getInfo<RMMachineFunctionInfo>();
  if (FI && FI->getRARegSaveIndex() < 0) {
    int Idx = MFI.CreateStackObject(8, Align(8), /*isSpillSlot=*/false);
    FI->setRARegSaveIndex(Idx);
  }
}

bool RMFrameLowering::assignCalleeSavedSpillSlots(
    MachineFunction &MF, const TargetRegisterInfo * /*TRI*/,
    std::vector<CalleeSavedInfo> &CSI) const {
  if (CSI.empty())
    return false;
  MachineFrameInfo &MFI = MF.getFrameInfo();
  // MachineFrameInfo 里后创建的对象拿到更低的偏移，所以倒着创建：CSI 按
  // 寄存器升序进来，最后创建的（最小寄存器）落在最低地址，于是
  // 寄存器升序 <=> 偏移升序，序言/尾声的保存恢复序列可以直接配对。
  const size_t N = CSI.size();
  for (size_t I = 0; I < N; ++I) {
    size_t Rev = N - 1 - I;
    int Idx = MFI.CreateStackObject(8, Align(8), /*isSpillSlot=*/true);
    CSI[Rev].setFrameIdx(Idx);
    (void)I;
  }
  return true;
}

void RMFrameLowering::emitPrologue(MachineFunction &MF,
                                   MachineBasicBlock &MBB) const {
  const MachineFrameInfo &MFI = MF.getFrameInfo();
  const RMInstrInfo &TII = *STI.getInstrInfo();
  const MCRegisterInfo &MRI = *STI.getRegisterInfo();
  MachineBasicBlock::iterator MBBI = MBB.begin();
  DebugLoc DL = MBBI != MBB.end() ? MBBI->getDebugLoc() : DebugLoc();

  // 编译器零寄存器 r63 不再在这里清零：它现在是"进程入口状态"的一部分。
  //
  // 早先的写法是"函数里只要用到 r63 就在序言 lu12i r63, 0"，代价是每次函数
  // 调用多执行一条指令（Dhrystone 动态 2170 条，CoreMark 4494 条）。但 r63 被
  // getReservedRegs 保留，除了这条清零指令，编译器不会写它；而 ELF 入口的
  // 机器状态（rmsim 的 uint64_t r[64] = {} 与 spike 的 XPR.reset()）保证所有
  // GPR 初值为 0。于是把"r63 == 0"提升为进程级不变量：入口即成立，
  // 之后没有任何代码破坏它，任何函数都可以直接把 r63 当零用。
  //
  // 约束：凡是进入本 target 生成代码的路径，都必须保证 r63 为 0（模拟器复位
  // 状态满足；手写汇编入口只要不写 r63 也满足）。见 docs/RM-Dhrystone追赶.md。
  uint64_t StackSize = MFI.getStackSize();
  if (!StackSize)
    return;
  // 入口块直接读 sp（以及有调用时读 ra 保存返回地址），必须声明为 live-in，
  // 否则 -O2 的机器码校验会报 "Using an undefined physical register"。
  MBB.addLiveIn(RM::R18);
  if (MFI.hasCalls())
    MBB.addLiveIn(RM::R16);
  adjustSP(MBB, MBBI, DL, *this, -(int64_t)StackSize, TII);
  // 有调用时保存 ra 到专用栈槽
  const auto *FI = MF.getInfo<RMMachineFunctionInfo>();
  const unsigned R18Dwarf = MRI.getDwarfRegNum(RM::R18, false);
  const unsigned R16Dwarf = MRI.getDwarfRegNum(RM::R16, false);
  auto AddCFI = [&](MCCFIInstruction CFIInst) {
    BuildMI(MBB, MBBI, DL, TII.get(TargetOpcode::CFI_INSTRUCTION))
        .addCFIIndex(MF.addFrameInst(CFIInst));
  };
  // CFA = sp + StackSize（当前 sp 是调用者 sp - StackSize），帧基址寄存器 r18。
  AddCFI(MCCFIInstruction::cfiDefCfaOffset(nullptr, (int64_t)StackSize));
  AddCFI(MCCFIInstruction::createDefCfaRegister(nullptr, R18Dwarf));
  if (FI && FI->getRARegSaveIndex() >= 0) {
    int64_t Off = MFI.getObjectOffset(FI->getRARegSaveIndex()) + StackSize;
    BuildMI(MBB, MBBI, DL, TII.get(RM::SD))
        .addImm(Off)
        .addReg(RM::R18)
        .addReg(RM::R16);
    AddCFI(MCCFIInstruction::createOffset(nullptr, R16Dwarf, Off - (int64_t)StackSize));
  }
}

void RMFrameLowering::emitEpilogue(MachineFunction &MF,
                                   MachineBasicBlock &MBB) const {
  const MachineFrameInfo &MFI = MF.getFrameInfo();
  const RMInstrInfo &TII = *STI.getInstrInfo();
  MachineBasicBlock::iterator MBBI = MBB.getLastNonDebugInstr();
  if (MBBI == MBB.end())
    return;
  DebugLoc DL = MBBI->getDebugLoc();
  uint64_t StackSize = MFI.getStackSize();
  if (!StackSize)
    return;
  // 先恢复 ra，再回退 sp
  const MCRegisterInfo &MRI = *STI.getRegisterInfo();
  const auto *FI = MF.getInfo<RMMachineFunctionInfo>();
  if (FI && FI->getRARegSaveIndex() >= 0) {
    int64_t Off = MFI.getObjectOffset(FI->getRARegSaveIndex()) +
                  (int64_t)MFI.getStackSize();
    BuildMI(MBB, MBBI, DL, TII.get(RM::LD), RM::R16)
        .addImm(Off)
        .addReg(RM::R18);
    BuildMI(MBB, MBBI, DL, TII.get(TargetOpcode::CFI_INSTRUCTION))
        .addCFIIndex(MF.addFrameInst(MCCFIInstruction::createRestore(
            nullptr, MRI.getDwarfRegNum(RM::R16, false))));
  }
  adjustSP(MBB, MBBI, DL, *this, (int64_t)StackSize, TII);
}

MachineBasicBlock::iterator RMFrameLowering::eliminateCallFramePseudoInstr(
    MachineFunction &MF, MachineBasicBlock &MBB,
    MachineBasicBlock::iterator MI) const {
  // The call frame is part of the stack frame (see the header comment), so the
  // pseudo has no sp adjustment of its own; drop it.  R18 (sp) is adjusted
  // once by emitPrologue/emitEpilogue.
  assert(hasReservedCallFrame(MF) &&
         "RM call frames are always reserved in the prologue");
  return MBB.erase(MI);
}
