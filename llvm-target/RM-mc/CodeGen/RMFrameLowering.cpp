//===- RMFrameLowering.cpp - RM Frame Lowering -------------*- C++ -*-===//
#include "RMFrameLowering.h"
#include "RMSubtarget.h"
#include "llvm/CodeGen/MachineFrameInfo.h"
#include "llvm/CodeGen/MachineFunction.h"
#include "llvm/CodeGen/MachineInstrBuilder.h"

using namespace llvm;

// TODO(M2): 栈帧 > 0 时需要 sp 调整、ra 保存、大偏移用 lu12i+add。
// 目前只支持无栈帧的叶子函数。
void RMFrameLowering::emitPrologue(MachineFunction &MF,
                                   MachineBasicBlock &MBB) const {}

void RMFrameLowering::emitEpilogue(MachineFunction &MF,
                                   MachineBasicBlock &MBB) const {}
