//===- RMAsmPrinter.cpp - RM Assembly Printer --------------*- C++ -*-===//
#include "RMAsmPrinter.h"
#include "MCTargetDesc/RMMCTargetDesc.h"
#include "MCTargetDesc/RMInstPrinter.h"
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
  case MachineOperand::MO_MachineBasicBlock:
    // 分支放松（BranchRelaxation）插入的长跳转用它物化目标块地址。
    // 漏掉这一条会让 release 构建里的 llvm_unreachable 变成 UB：switch 落到
    // MO_JumpTableIndex 分支，用垃圾索引调 GetJTISymbol()，于是生成
    // ".LJTI<fn>_<乱数>" 这种从未定义过的临时符号，汇编期报 undefined
    // temporary symbol（musl aio.c 就是这样挂的）。
    AddrExpr = MCSymbolRefExpr::create(MO.getMBB()->getSymbol(), OutContext);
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

// TLS local-exec：把 lu12i+2xaddi（R_RM_TLS_TPREL，值 = 符号的 TP 相对偏移）
// 再加到 tp(r17) 上。展开成 4 条指令：
//   lu12i rd, %tprel         ; 重定位在第一条上，链接器 patch 这 12 字节
//   addi  rd, rd, lo1
//   addi  rd, rd, lo2
//   add   rd, rd, tp
// 第一条 MCInst 置 flags=1，让 RMMCCodeEmitter::getUImm18 选
// fixup_rm_tls_tprel（R_RM_TLS_TPREL）而不是普通绝对地址的 R_RM_ADDR。
void RMAsmPrinter::emitTlsLeMaterialization(const MachineInstr *MI) {
  const MachineOperand &MO = MI->getOperand(1);
  const MCSymbol *Sym = nullptr;
  switch (MO.getType()) {
  case MachineOperand::MO_GlobalAddress:
    Sym = getSymbol(MO.getGlobal());
    break;
  case MachineOperand::MO_ExternalSymbol:
    Sym = GetExternalSymbolSymbol(MO.getSymbolName());
    break;
  default:
    llvm_unreachable("unsupported TLS_LE_CG operand");
  }

  MCRegister Rd = MI->getOperand(0).getReg();
  const MCExpr *TpRelExpr = MCSymbolRefExpr::create(Sym, OutContext);

  MCInst Lu;
  Lu.setOpcode(RM::LU12I);
  Lu.addOperand(MCOperand::createReg(Rd));
  Lu.addOperand(MCOperand::createExpr(TpRelExpr));
  Lu.setFlags(1); // 标记：这是 TLS 物化，用 R_RM_TLS_TPREL
  EmitToStreamer(*OutStreamer, Lu);

  // 两个 addi 的立即数由链接器（或汇编器 fixup）patch。
  for (int I = 0; I < 2; ++I) {
    MCInst A;
    A.setOpcode(RM::ADDI);
    A.addOperand(MCOperand::createReg(Rd));
    A.addOperand(MCOperand::createReg(Rd));
    A.addOperand(MCOperand::createImm(0));
    EmitToStreamer(*OutStreamer, A);
  }

  MCInst Add;
  Add.setOpcode(RM::ADD);
  Add.addOperand(MCOperand::createReg(Rd));
  Add.addOperand(MCOperand::createReg(Rd));
  Add.addOperand(MCOperand::createReg(RM::R17)); // tp
  EmitToStreamer(*OutStreamer, Add);
}

// PIC 的 GOT 槽地址：auipc + addi，带 R_RM_GOT_PCREL（值 = GOT 槽地址 - P）。
// 第一条 AUIPC 置 flags=1，让 RMMCCodeEmitter::getUImm18 选
// fixup_rm_got_pcrel_addr（区别普通 PC 相对地址的 R_RM_PCREL_ADDR）。
void RMAsmPrinter::emitGotMaterialization(const MachineInstr *MI) {
  const MachineOperand &MO = MI->getOperand(1);
  const MCSymbol *Sym = nullptr;
  switch (MO.getType()) {
  case MachineOperand::MO_GlobalAddress:
    Sym = getSymbol(MO.getGlobal());
    break;
  case MachineOperand::MO_ExternalSymbol:
    Sym = GetExternalSymbolSymbol(MO.getSymbolName());
    break;
  default:
    llvm_unreachable("unsupported GOT_CG operand");
  }

  MCRegister Rd = MI->getOperand(0).getReg();
  const MCExpr *Expr = MCSymbolRefExpr::create(Sym, OutContext);

  MCInst A;
  A.setOpcode(RM::AUIPC);
  A.addOperand(MCOperand::createReg(Rd));
  A.addOperand(MCOperand::createExpr(Expr));
  A.setFlags(1); // GOT 标记
  EmitToStreamer(*OutStreamer, A);

  MCInst B;
  B.setOpcode(RM::ADDI);
  B.addOperand(MCOperand::createReg(Rd));
  B.addOperand(MCOperand::createReg(Rd));
  B.addOperand(MCOperand::createImm(0));
  EmitToStreamer(*OutStreamer, B);
}

// TLS GD：和 GOT 槽物化同样的 auipc+addi，但标记 flags=2 让 code emitter 选
// fixup_rm_tls_gd_addr（R_RM_TLS_GD_PCREL）；链接器把它指向 GOT 的
// {R_RM_TLS_DTPMOD64, R_RM_TLS_DTPREL64} 槽对。
void RMAsmPrinter::emitTlsGdMaterialization(const MachineInstr *MI) {
  const MachineOperand &MO = MI->getOperand(1);
  const MCSymbol *Sym = nullptr;
  switch (MO.getType()) {
  case MachineOperand::MO_GlobalAddress:
    Sym = getSymbol(MO.getGlobal());
    break;
  case MachineOperand::MO_ExternalSymbol:
    Sym = GetExternalSymbolSymbol(MO.getSymbolName());
    break;
  default:
    llvm_unreachable("unsupported TLS_GD_CG operand");
  }
  MCRegister Rd = MI->getOperand(0).getReg();
  const MCExpr *Expr = MCSymbolRefExpr::create(Sym, OutContext);

  MCInst A;
  A.setOpcode(RM::AUIPC);
  A.addOperand(MCOperand::createReg(Rd));
  A.addOperand(MCOperand::createExpr(Expr));
  A.setFlags(2); // TLS GD 标记
  EmitToStreamer(*OutStreamer, A);

  MCInst B;
  B.setOpcode(RM::ADDI);
  B.addOperand(MCOperand::createReg(Rd));
  B.addOperand(MCOperand::createReg(Rd));
  B.addOperand(MCOperand::createImm(0));
  EmitToStreamer(*OutStreamer, B);
}

// TLS IE（PIC）：和 GD 一样的 auipc+addi，但标记 flags=3（R_RM_TLS_IE_PCREL）；
// 链接器把它指向 GOT 的 TP 偏移槽（槽内是 R_RM_TLS_TPREL 动态重定位，
// 由 ldso 的 REL_TPOFF 填值），代码随后 ld 出偏移并加 tp。
void RMAsmPrinter::emitTlsIeMaterialization(const MachineInstr *MI) {
  const MachineOperand &MO = MI->getOperand(1);
  const MCSymbol *Sym = nullptr;
  switch (MO.getType()) {
  case MachineOperand::MO_GlobalAddress:
    Sym = getSymbol(MO.getGlobal());
    break;
  case MachineOperand::MO_ExternalSymbol:
    Sym = GetExternalSymbolSymbol(MO.getSymbolName());
    break;
  default:
    llvm_unreachable("unsupported TLS_IE_CG operand");
  }
  MCRegister Rd = MI->getOperand(0).getReg();
  const MCExpr *Expr = MCSymbolRefExpr::create(Sym, OutContext);

  MCInst A;
  A.setOpcode(RM::AUIPC);
  A.addOperand(MCOperand::createReg(Rd));
  A.addOperand(MCOperand::createExpr(Expr));
  A.setFlags(3); // TLS IE 标记
  EmitToStreamer(*OutStreamer, A);

  MCInst B;
  B.setOpcode(RM::ADDI);
  B.addOperand(MCOperand::createReg(Rd));
  B.addOperand(MCOperand::createReg(Rd));
  B.addOperand(MCOperand::createImm(0));
  EmitToStreamer(*OutStreamer, B);
}

void RMAsmPrinter::emitInstruction(const MachineInstr *MI) {
  if (MI->getOpcode() == RM::TLS_GD_CG) {
    emitTlsGdMaterialization(MI);
    return;
  }
  if (MI->getOpcode() == RM::TLS_IE_CG) {
    emitTlsIeMaterialization(MI);
    return;
  }
  if (MI->getOpcode() == RM::LA_CG) {
    emitAddressMaterialization(MI);
    return;
  }
  if (MI->getOpcode() == RM::GOT_CG) {
    emitGotMaterialization(MI);
    return;
  }
  if (MI->getOpcode() == RM::TLS_LE_CG) {
    emitTlsLeMaterialization(MI);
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
  RMMCInstLower MCInstLowering(OutContext, *this);
  MCInst TmpInst;
  MCInstLowering.Lower(MI, TmpInst);
  EmitToStreamer(*OutStreamer, TmpInst);
}

bool RMAsmPrinter::PrintAsmOperand(const MachineInstr *MI, unsigned OpNo,
                                   const char *ExtraCode, raw_ostream &OS) {
  // 先让基类处理带修饰符的情形（%c / %n / %a / %s）。
  if (!AsmPrinter::PrintAsmOperand(MI, OpNo, ExtraCode, OS))
    return false;

  const MachineOperand &MO = MI->getOperand(OpNo);
  if (ExtraCode && ExtraCode[0]) {
    if (ExtraCode[1] != 0)
      return true; // 未知修饰符。
    switch (ExtraCode[0]) {
    default:
      return true;
    case 'i':
      // 非寄存器时输出字面量 'i'。
      if (!MO.isReg())
        OS << 'i';
      return false;
    case 'r':
      // 寄存器编号（0..63）。
      if (!MO.isReg())
        return true;
      OS << (MO.getReg() >= RM::R0 && MO.getReg() <= RM::R63
                 ? MO.getReg() - RM::R0
                 : 0);
      return false;
    }
  }

  switch (MO.getType()) {
  case MachineOperand::MO_Immediate:
    OS << MO.getImm();
    return false;
  case MachineOperand::MO_Register:
    if (MO.getReg() == 0)
      return true;
    OS << RMInstPrinter::getRegisterName(MO.getReg());
    return false;
  case MachineOperand::MO_GlobalAddress:
    getSymbol(MO.getGlobal())->print(OS, MAI);
    return false;
  default:
    return true;
  }
}

extern "C" LLVM_EXTERNAL_VISIBILITY void LLVMInitializeRMAsmPrinter() {
  RegisterAsmPrinter<RMAsmPrinter> X(getTheRMTarget());
}
