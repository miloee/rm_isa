//===- RMAsmPrinter.cpp - RM Assembly Printer --------------*- C++ -*-===//
#include "RMAsmPrinter.h"
#include "MCTargetDesc/RMMCTargetDesc.h"
#include "RM.h"
#include "RMMCInstLower.h"
#include <string>
#include "TargetInfo/RMTargetInfo.h"
#include "llvm/CodeGen/MachineBasicBlock.h"
#include "llvm/CodeGen/MachineFunction.h"
#include "llvm/CodeGen/MachineJumpTableInfo.h"
#include "llvm/MC/MCSection.h"
#include "llvm/Target/TargetLoweringObjectFile.h"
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

// Expand the LA_CG pseudo into the canonical three-instruction address
// materialisation sequence.  Only the AUIPC carries a symbol operand and
// therefore a relocation; the linker patches all three immediate fields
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
  case MachineOperand::MO_JumpTableIndex:
    // 跳转表地址：符号由 emitJumpTableInfo 定义。
    AddrExpr = MCSymbolRefExpr::create(GetJTISymbol(MO.getIndex()), OutContext);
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

  // AUIPC 的立即数是 imm18 << 11，低位的 addi 是 11 位有符号：hi 取
  // (delta + 1024) >> 11 之后 lo 必然落在 [-1024, 1023]，一条 addi 就够。
  MCInst Addi;
  Addi.setOpcode(RM::ADDI);
  Addi.addOperand(MCOperand::createReg(Rd));
  Addi.addOperand(MCOperand::createReg(Rd));
  Addi.addOperand(MCOperand::createImm(0));
  EmitToStreamer(*OutStreamer, Addi);
}

void RMAsmPrinter::emitJumpTableInfo() {
  const MachineJumpTableInfo *MJTI = MF->getJumpTableInfo();
  if (!MJTI)
    return;
  const std::vector<MachineJumpTableEntry> &JTs = MJTI->getJumpTables();
  if (JTs.empty())
    return;
  // 表放进当前函数所在的 section：表项是 .LBB - .LJTI 的同段标签差，
  // 汇编器可直接折叠为常量，不产生重定位（跨段则必须是 PC-relative 数据
  // 重定位，ELF/RM 目前不支持）。
  MCSection *FnSection = MF->getSection();
  MCSection *CurSection = OutStreamer->getCurrentSectionOnly();
  OutStreamer->pushSection();
  OutStreamer->switchSection(FnSection);
  OutStreamer->emitValueToAlignment(Align(4));
  for (unsigned JTI = 0, E = JTs.size(); JTI != E; ++JTI) {
    if (JTs[JTI].MBBs.empty())
      continue;
    MCSymbol *TableSym = GetJTISymbol(JTI);
    OutStreamer->emitLabel(TableSym);
    for (MachineBasicBlock *MBB : JTs[JTI].MBBs) {
      const MCExpr *Off = MCBinaryExpr::createSub(
          MCSymbolRefExpr::create(MBB->getSymbol(), OutContext),
          MCSymbolRefExpr::create(TableSym, OutContext), OutContext);
      OutStreamer->emitValue(Off, 4);
    }
  }
  OutStreamer->popSection();
  if (CurSection)
    OutStreamer->switchSection(CurSection);
}

void RMAsmPrinter::emitInstruction(const MachineInstr *MI) {
  if (MI->getOpcode() == RM::LA_CG) {
    emitAddressMaterialization(MI);
    return;
  }
  if (MI->getOpcode() == RM::FMADD_CG_D || MI->getOpcode() == RM::FMADD_CG_S ||
      MI->getOpcode() == RM::FMADD_CG_H || MI->getOpcode() == RM::FMADD_CG_BF) {
    // 融合乘加：加数与结果由 Constraints 约束成同一个寄存器，
    // fmadd.* rd, rs1, rs2 就是 rd = rd + rs1*rs2。
    unsigned Opc = MI->getOpcode() == RM::FMADD_CG_S   ? RM::FMADD_S
                   : MI->getOpcode() == RM::FMADD_CG_H ? RM::FMADD_H
                   : MI->getOpcode() == RM::FMADD_CG_BF ? RM::FMADD_BF
                                                        : RM::FMADD_D;
    MCInst M;
    M.setOpcode(Opc);
    M.addOperand(MCOperand::createReg(MI->getOperand(0).getReg()));
    M.addOperand(MCOperand::createReg(MI->getOperand(2).getReg()));
    M.addOperand(MCOperand::createReg(MI->getOperand(3).getReg()));
    EmitToStreamer(*OutStreamer, M);
    return;
  }
  if (MI->getOpcode() == RM::CSEL_CG) {
    // 条件选择：条件必须放在保留的 c15(r15)。
    //   mv r15, cond    （RMCSelCondFold 已把比较结果直接写进 r15 时省略）
    //   csel rd, rs1, rs2, r15
    if (MI->getOperand(3).getReg() != RM::R15) {
      MCInst Mv;
      Mv.setOpcode(RM::MV);
      Mv.addOperand(MCOperand::createReg(RM::R15));
      Mv.addOperand(MCOperand::createReg(MI->getOperand(3).getReg()));
      EmitToStreamer(*OutStreamer, Mv);
    }

    MCInst Cs;
    Cs.setOpcode(RM::CSEL);
    Cs.addOperand(MCOperand::createReg(MI->getOperand(0).getReg()));
    Cs.addOperand(MCOperand::createReg(MI->getOperand(1).getReg()));
    Cs.addOperand(MCOperand::createReg(MI->getOperand(2).getReg()));
    Cs.addOperand(MCOperand::createReg(RM::R15));
    EmitToStreamer(*OutStreamer, Cs);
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
