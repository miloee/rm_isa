//===- RMISelDAGToDAG.cpp - RM DAG->DAG pattern selection --*- C++ -*-===//
#include "RMISelLowering.h"
#include "RM.h"
#include "RMTargetMachine.h"
#include "RMSubtarget.h"
#include "llvm/CodeGen/SelectionDAGISel.h"
#include "llvm/CodeGen/MachineRegisterInfo.h"
#include "llvm/IR/Intrinsics.h"
#include "llvm/Support/Debug.h"

using namespace llvm;

namespace {
class RMDAGToDAGISel : public SelectionDAGISel {
public:
  RMDAGToDAGISel(RMTargetMachine &TM, CodeGenOptLevel OptLevel)
      : SelectionDAGISel(TM, OptLevel) {}

  void Select(SDNode *N) override;
};

class RMDAGToDAGISelLegacy : public SelectionDAGISelLegacy {
public:
  static char ID;
  RMDAGToDAGISelLegacy(RMTargetMachine &TM, CodeGenOptLevel OptLevel)
      : SelectionDAGISelLegacy(ID,
                                std::make_unique<RMDAGToDAGISel>(TM, OptLevel)) {}

  StringRef getPassName() const override { return "RM Instruction Selection"; }
};

char RMDAGToDAGISelLegacy::ID = 0;
} // namespace

INITIALIZE_PASS(RMDAGToDAGISelLegacy, "rm-isel", "RM Instruction Selection",
                false, false)

void RMDAGToDAGISel::Select(SDNode *N) {
  SDLoc DL(N);
  if (N->isMachineOpcode() || N->getOpcode() == ISD::Register) {
    N->setNodeId(-1);
    return;
  }
  switch (N->getOpcode()) {
  case ISD::Constant: {
    auto *C = cast<ConstantSDNode>(N);
    int64_t V = C->getSExtValue();
    // v1.3 constant materialisation: lu12i (hi 20-bit << 12) + addi (lo 12-bit).
    // Only values that fit the lu12i range are handled here; wider constants
    // need a longer sequence (M2/M3 work).
    int64_t Q = V >= 0 ? V / 4096 : -((-V + 4095) / 4096); // floor(V / 4096)
    int64_t R = V - Q * 4096;
    if (R >= 2048) {
      ++Q;
      R -= 4096;
    }
    if (Q < -0x20000 || Q > 0x1FFFF)
      llvm_unreachable("RM constant does not fit lu12i+addi yet");
    SDValue Hi = SDValue(
        CurDAG->getMachineNode(RM::LU12I, DL, MVT::i64,
                               CurDAG->getTargetConstant(Q, DL, MVT::i64)),
        0);
    if (R == 0) {
      ReplaceNode(N, Hi.getNode());
      return;
    }
    SDValue Ops[] = {Hi, CurDAG->getTargetConstant(R, DL, MVT::i64)};
    ReplaceNode(N, CurDAG->getMachineNode(RM::ADDI, DL, MVT::i64, Ops));
    return;
  }
  case ISD::ADD: case ISD::SUB: case ISD::AND: case ISD::OR: case ISD::XOR:
  case ISD::MUL: case ISD::SHL: case ISD::SRA: case ISD::SRL: {
    unsigned Opc = 0;
    switch (N->getOpcode()) {
    case ISD::ADD: Opc = RM::ADD; break;
    case ISD::SUB: Opc = RM::SUB; break;
    case ISD::AND: Opc = RM::AND; break;
    case ISD::OR:  Opc = RM::OR; break;
    case ISD::XOR: Opc = RM::XOR; break;
    case ISD::MUL: Opc = RM::MUL; break;
    case ISD::SHL: Opc = RM::SLL; break;
    case ISD::SRA: Opc = RM::SRA; break;
    case ISD::SRL: Opc = RM::SRL; break;
    }
    SDValue Ops[] = {N->getOperand(0), N->getOperand(1)};
    ReplaceNode(N, CurDAG->getMachineNode(Opc, DL, MVT::i64, Ops));
    return;
  }
  // 框架的 InstrEmitter 负责把 CopyFromReg/CopyToReg 变成机器 COPY，
  // 选择器只需把它们标记为已选择。
  case ISD::CopyFromReg:
  case ISD::CopyToReg:
  case ISD::EntryToken:
  case ISD::BasicBlock:
  case ISD::TargetConstant:
  case ISD::TargetGlobalAddress:
  case ISD::TargetExternalSymbol:
  case ISD::TargetBlockAddress:
  case ISD::TargetJumpTable:
  case ISD::TargetConstantPool:
  case ISD::TokenFactor:
  case ISD::EH_LABEL:
  case ISD::LIFETIME_START:
  case ISD::LIFETIME_END:
    N->setNodeId(-1);
    return;
  case ISD::AssertSext:
  case ISD::AssertZext:
  case ISD::AssertAlign:
    ReplaceUses(SDValue(N, 0), N->getOperand(0));
    CurDAG->RemoveDeadNode(N);
    return;
  case ISD::UNDEF:
    ReplaceNode(N, CurDAG->getMachineNode(TargetOpcode::IMPLICIT_DEF, DL,
                                          N->getValueType(0)));
    return;
  case ISD::LOAD: {
    auto *LN = cast<LoadSDNode>(N);
    if (LN->getMemoryVT() != MVT::i64 || LN->getAddressingMode() != ISD::UNINDEXED)
      break;
    // 偏移：目前只支持常数偏移（undef 视为 0）；非常数偏移以后再加
    SDValue Off = CurDAG->getTargetConstant(0, DL, MVT::i64);
    if (auto *C = dyn_cast<ConstantSDNode>(N->getOperand(2)))
      Off = CurDAG->getTargetConstant(C->getSExtValue(), DL, MVT::i64);
    SDValue Ops[] = {Off, N->getOperand(1), N->getOperand(0)};
    EVT ResTys[] = {MVT::i64, MVT::Other};
    ReplaceNode(N, CurDAG->getMachineNode(RM::LD, DL, ResTys, Ops));
    return;
  }
  case ISD::STORE: {
    auto *SN = cast<StoreSDNode>(N);
    if (SN->isTruncatingStore() || SN->getMemoryVT() != MVT::i64)
      break;
    SDValue Off = CurDAG->getTargetConstant(0, DL, MVT::i64);
    if (auto *C = dyn_cast<ConstantSDNode>(N->getOperand(3)))
      Off = CurDAG->getTargetConstant(C->getSExtValue(), DL, MVT::i64);
    SDValue Ops[] = {Off, N->getOperand(2), N->getOperand(1),
                     N->getOperand(0)};
    EVT ResTys[] = {MVT::Other};
    ReplaceNode(N, CurDAG->getMachineNode(RM::SD, DL, ResTys, Ops));
    return;
  }
  case ISD::BR: {
    // 机器节点的 chain 必须放在操作数列表最后
    ReplaceNode(N, CurDAG->getMachineNode(RM::B, DL, MVT::Other,
                                          N->getOperand(1), N->getOperand(0)));
    return;
  }
  case RMISD::BR_CC: {
    ISD::CondCode CC = (ISD::CondCode)cast<ConstantSDNode>(N->getOperand(3))->getZExtValue();
    unsigned Opc = 0;
    bool Swap = false;
    switch (CC) {
    case ISD::SETEQ: Opc = RM::BEQ; break;
    case ISD::SETNE: Opc = RM::BNE; break;
    case ISD::SETLT: Opc = RM::BLT; break;
    case ISD::SETGE: Opc = RM::BGE; break;
    case ISD::SETULT: Opc = RM::BLTU; break;
    case ISD::SETUGE: Opc = RM::BGEU; break;
    // 左大于/小于等于：交换操作数后用 BLT/BGE，避免依赖 ISA 的 BGT/BLE 别名语义
    case ISD::SETGT: Opc = RM::BLT; Swap = true; break;
    case ISD::SETLE: Opc = RM::BGE; Swap = true; break;
    case ISD::SETUGT: Opc = RM::BLTU; Swap = true; break;
    case ISD::SETULE: Opc = RM::BGEU; Swap = true; break;
    default: llvm_unreachable("unsupported branch cc");
    }
    SDValue L = N->getOperand(1), R = N->getOperand(2);
    if (Swap)
      std::swap(L, R);
    SDValue Ops[] = {L, R, N->getOperand(4), N->getOperand(0)};  // chain 最后
    ReplaceNode(N, CurDAG->getMachineNode(Opc, DL, MVT::Other, Ops));
    return;
  }
  case RMISD::CALL: {
    SDValue Target = N->getOperand(0);
    SDValue Chain = N->getOperand(1);
    SDValue Ops[] = {Target, Chain};
    EVT ResTys[] = {MVT::Other, MVT::Glue};
    ReplaceNode(N, CurDAG->getMachineNode(RM::BL, DL, ResTys, Ops));
    return;
  }
  case RMISD::RET: {
    ReplaceNode(N, CurDAG->getMachineNode(RM::RET, DL, MVT::Other, N->getOperand(0)));
    return;
  }
  default:
    errs() << "RM ISel: cannot select node ";
    N->print(errs(), CurDAG);
    errs() << "\n";
    llvm_unreachable("Cannot select node");
  }
}

FunctionPass *llvm::createRMISelDag(RMTargetMachine &TM, CodeGenOptLevel OptLevel) {
  return new RMDAGToDAGISelLegacy(TM, OptLevel);
}