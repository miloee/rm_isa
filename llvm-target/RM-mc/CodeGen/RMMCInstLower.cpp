//===- RMMCInstLower.cpp - Lower MachineInstr to MCInst ---*- C++ -*-===//
#include "RMMCInstLower.h"
#include "MCTargetDesc/RMMCTargetDesc.h"
#include "llvm/CodeGen/AsmPrinter.h"
#include "llvm/IR/GlobalValue.h"
#include "llvm/MC/MCExpr.h"
#include "llvm/MC/MCInst.h"
#include "llvm/CodeGen/MachineBasicBlock.h"
#include "llvm/MC/MCContext.h"
#include "llvm/MC/MCSymbol.h"

using namespace llvm;

void RMMCInstLower::Lower(const MachineInstr *MI, MCInst &OutMI) const {
  unsigned Opc = MI->getOpcode();

  // Volatile load/store forms are codegen-only instructions with the same
  // encoding as their ordinary counterparts. Map them back so the MC layer
  // and the assembler print exactly the same instruction text/bytes.
  switch (Opc) {
  case RM::LB_V:  Opc = RM::LB;  break;
  case RM::LBU_V: Opc = RM::LBU; break;
  case RM::LH_V:  Opc = RM::LH;  break;
  case RM::LHU_V: Opc = RM::LHU; break;
  case RM::LW_V:  Opc = RM::LW;  break;
  case RM::LWU_V: Opc = RM::LWU; break;
  case RM::LD_V:  Opc = RM::LD;  break;
  case RM::SB_V:  Opc = RM::SB;  break;
  case RM::SH_V:  Opc = RM::SH;  break;
  case RM::SW_V:  Opc = RM::SW;  break;
  case RM::SD_V:  Opc = RM::SD;  break;
  default: break;
  }

  // Codegen-only pseudos are expanded here (the MC layer has no encoding for
  // them): JAL/JALR carry rd as an explicit operand, so the fixed-rd forms are
  // materialised at this point.
  if (Opc == RM::B || Opc == RM::BL) {
    OutMI.setOpcode(RM::JAL);
    OutMI.addOperand(MCOperand::createReg(Opc == RM::BL ? RM::R16 : RM::R0));
  } else if (Opc == RM::CALLR) {
    // 间接调用：jalr r16, rs, 0
    OutMI.setOpcode(RM::JALR);
    OutMI.addOperand(MCOperand::createReg(RM::R16));
    OutMI.addOperand(MCOperand::createReg(MI->getOperand(0).getReg()));
    OutMI.addOperand(MCOperand::createImm(0));
    return;
  } else if (Opc == RM::BRIND) {
    // 间接跳转：jalr r0, rs, 0
    OutMI.setOpcode(RM::JALR);
    OutMI.addOperand(MCOperand::createReg(RM::R0));
    OutMI.addOperand(MCOperand::createReg(MI->getOperand(0).getReg()));
    OutMI.addOperand(MCOperand::createImm(0));
    return;
  } else if (Opc == RM::RET) {
    OutMI.setOpcode(RM::JALR);
    OutMI.addOperand(MCOperand::createReg(RM::R0));
    OutMI.addOperand(MCOperand::createReg(RM::R16));
    OutMI.addOperand(MCOperand::createImm(0));
    return;
  } else {
    OutMI.setOpcode(Opc);
  }

  for (unsigned i = 0, e = MI->getNumOperands(); i != e; ++i) {
    const MachineOperand &MO = MI->getOperand(i);
    MCOperand MCOp;
    switch (MO.getType()) {
    case MachineOperand::MO_Register:
      // 隐式寄存器与 noreg 都不进 MCInst（否则 AsmPrinter 打印 noreg 会崩）
      if (MO.isImplicit() || !MO.getReg())
        continue;
      MCOp = MCOperand::createReg(MO.getReg());
      break;
    case MachineOperand::MO_Immediate:
      MCOp = MCOperand::createImm(MO.getImm());
      break;
    case MachineOperand::MO_GlobalAddress: {
      const MCSymbol *Sym = Printer.getSymbol(MO.getGlobal());
      const MCExpr *Expr = MCSymbolRefExpr::create(Sym, Ctx);
      if (int64_t Off = MO.getOffset())
        Expr = MCBinaryExpr::createAdd(
            Expr, MCConstantExpr::create(Off, Ctx), Ctx);
      MCOp = MCOperand::createExpr(Expr);
      break;
    }
    case MachineOperand::MO_ExternalSymbol:
      MCOp = MCOperand::createExpr(MCSymbolRefExpr::create(
          Printer.GetExternalSymbolSymbol(MO.getSymbolName()), Ctx));
      break;
    case MachineOperand::MO_MachineBasicBlock:
      MCOp = MCOperand::createExpr(
          MCSymbolRefExpr::create(MO.getMBB()->getSymbol(), Ctx));
      break;
    case MachineOperand::MO_FrameIndex:
      llvm_unreachable("FrameIndex should be eliminated before MC lowering");
    default:
      llvm_unreachable("Unsupported machine operand in MC lowering");
    }
    OutMI.addOperand(MCOp);
  }
}