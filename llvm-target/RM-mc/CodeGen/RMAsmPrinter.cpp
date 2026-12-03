//===- RMAsmPrinter.cpp - RM Assembly Printer --------------*- C++ -*-===//
#include "RMAsmPrinter.h"
#include "MCTargetDesc/RMMCTargetDesc.h"
#include "RM.h"
#include "RMMCInstLower.h"
#include <string>
#include "TargetInfo/RMTargetInfo.h"
#include "llvm/CodeGen/MachineFunction.h"
#include "llvm/IR/GlobalValue.h"
#include "llvm/MC/MCContext.h"
#include "llvm/MC/MCExpr.h"
#include "llvm/MC/MCInst.h"
#include "llvm/MC/MCStreamer.h"
#include "llvm/MC/MCSymbol.h"
#include "llvm/MC/TargetRegistry.h"
#include "llvm/Pass.h"

using namespace llvm;

char RMAsmPrinter::ID = 0;

INITIALIZE_PASS(RMAsmPrinter, "rm-asm-printer", "RM Assembly Printer",
                false, false)

// Expand the LA_CG pseudo into the canonical four-instruction address
// materialisation sequence.  Only the AUIPC carries a symbol operand and
// therefore a relocation; the linker patches all four immediate fields
// (see RMFixupKinds.h / lld/ELF/Arch/RM.cpp).
void RMAsmPrinter::emitAddressMaterialization(const MachineInstr *MI) {
  const MachineOperand &MO = MI->getOperand(1);
  const MCExpr *AddrExpr = nullptr;
  switch (MO.getType()) {
  case MachineOperand::MO_GlobalAddress: {
    const MCSymbol *Sym = getSymbol(MO.getGlobal());
    AddrExpr = MCSymbolRefExpr::create(Sym, OutContext);
    if (MO.getOffset())
      AddrExpr = MCBinaryExpr::createAdd(
          AddrExpr, MCConstantExpr::create(MO.getOffset(), OutContext),
          OutContext);
    break;
  }
  case MachineOperand::MO_ExternalSymbol:
    AddrExpr = MCSymbolRefExpr::create(
        GetExternalSymbolSymbol(MO.getSymbolName()), OutContext);
    break;
  default:
    llvm_unreachable("unsupported LA_CG operand");
  }

  MCRegister Rd = MI->getOperand(0).getReg();

  MCInst Auipc;
  Auipc.setOpcode(RM::AUIPC);
  Auipc.addOperand(MCOperand::createReg(Rd));
  Auipc.addOperand(MCOperand::createExpr(AddrExpr));
  EmitToStreamer(*OutStreamer, Auipc);

  for (unsigned I = 0; I != 3; ++I) {
    MCInst Addi;
    Addi.setOpcode(RM::ADDI);
    Addi.addOperand(MCOperand::createReg(Rd));
    Addi.addOperand(MCOperand::createReg(Rd));
    Addi.addOperand(MCOperand::createImm(0));
    EmitToStreamer(*OutStreamer, Addi);
  }
}

void RMAsmPrinter::emitInstruction(const MachineInstr *MI) {
  if (MI->getOpcode() == RM::LA_CG) {
    emitAddressMaterialization(MI);
    return;
  }

  RMMCInstLower MCInstLowering(OutContext, *this);
  MCInst TmpInst;
  MCInstLowering.Lower(MI, TmpInst);
  EmitToStreamer(*OutStreamer, TmpInst);
}

extern "C" LLVM_EXTERNAL_VISIBILITY void LLVMInitializeRMAsmPrinter() {
  RegisterAsmPrinter<RMAsmPrinter> X(getTheRMTarget());
}
