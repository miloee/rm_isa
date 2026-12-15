//===- RMMCCodeEmitter.cpp - Convert RM code to machine code -*- C++ -*-===//
//
// Encoding spec v1.3.1:
//   Inst{0}   = 0, Inst{3-1} = class
//   branch/BT off12[15:4] = disp/4 ; JAL off21[24:4] = disp/4
//   LOAD/STORE imm12[15:4] is scaled by the access size of the funct
//
//===----------------------------------------------------------------------===//

#include "RMFixupKinds.h"
#include "RMMCTargetDesc.h"
#include "llvm/ADT/SmallVector.h"
#include "llvm/MC/MCCodeEmitter.h"
#include "llvm/MC/MCContext.h"
#include "llvm/MC/MCExpr.h"
#include "llvm/MC/MCFixup.h"
#include "llvm/MC/MCInst.h"
#include "llvm/MC/MCInstrInfo.h"
#include "llvm/MC/MCRegisterInfo.h"
#include "llvm/MC/MCSubtargetInfo.h"
#include "llvm/Support/Casting.h"
#include "llvm/Support/Endian.h"
#include "llvm/Support/ErrorHandling.h"
#include "llvm/Support/MathExtras.h"

using namespace llvm;

namespace {

class RMMCCodeEmitter : public MCCodeEmitter {
  RMMCCodeEmitter(const RMMCCodeEmitter &) = delete;
  void operator=(const RMMCCodeEmitter &) = delete;
  MCContext &Ctx;
  const MCInstrInfo &MCII;

public:
  RMMCCodeEmitter(const MCInstrInfo &MCII, MCContext &Ctx)
      : Ctx(Ctx), MCII(MCII) {}
  ~RMMCCodeEmitter() override = default;

  void encodeInstruction(const MCInst &MI, SmallVectorImpl<char> &CB,
                         SmallVectorImpl<MCFixup> &Fixups,
                         const MCSubtargetInfo &STI) const override;

  unsigned getMachineOpValue(const MCInst &MI, const MCOperand &MO,
                             SmallVectorImpl<MCFixup> &Fixups,
                             const MCSubtargetInfo &STI) const;

  // Control-transfer targets: emit a PC-relative fixup for symbolic targets,
  // otherwise divide the byte displacement by 4.
  unsigned getBranchTarget(const MCInst &MI, unsigned OpNo,
                           SmallVectorImpl<MCFixup> &Fixups,
                           const MCSubtargetInfo &STI) const;
  unsigned getJALTarget(const MCInst &MI, unsigned OpNo,
                        SmallVectorImpl<MCFixup> &Fixups,
                        const MCSubtargetInfo &STI) const;

  // lu12i/auipc imm18: integer immediates encode directly, symbol expressions
  // become absolute / PC-relative address materialisation relocations.
  unsigned getUImm18(const MCInst &MI, unsigned OpNo,
                     SmallVectorImpl<MCFixup> &Fixups,
                     const MCSubtargetInfo &STI) const;

  // Memory immediates, scaled by the access size (1/2/4/8 bytes).
  unsigned getMemImm1(const MCInst &MI, unsigned OpNo,
                      SmallVectorImpl<MCFixup> &Fixups,
                      const MCSubtargetInfo &STI) const;
  unsigned getMemImm2(const MCInst &MI, unsigned OpNo,
                      SmallVectorImpl<MCFixup> &Fixups,
                      const MCSubtargetInfo &STI) const;
  unsigned getMemImm4(const MCInst &MI, unsigned OpNo,
                      SmallVectorImpl<MCFixup> &Fixups,
                      const MCSubtargetInfo &STI) const;
  unsigned getMemImm8(const MCInst &MI, unsigned OpNo,
                      SmallVectorImpl<MCFixup> &Fixups,
                      const MCSubtargetInfo &STI) const;

  unsigned getMemImmScale(const MCInst &MI, unsigned OpNo,
                          unsigned Scale) const;

  uint64_t getBinaryCodeForInstr(const MCInst &MI,
                                 SmallVectorImpl<MCFixup> &Fixups,
                                 const MCSubtargetInfo &STI) const;
};

} // end anonymous namespace

unsigned RMMCCodeEmitter::getMachineOpValue(
    const MCInst & /*MI*/, const MCOperand &MO,
    SmallVectorImpl<MCFixup> & /*Fixups*/,
    const MCSubtargetInfo & /*STI*/) const {
  if (MO.isReg())
    return Ctx.getRegisterInfo()->getEncodingValue(MO.getReg());
  if (MO.isImm())
    return static_cast<unsigned>(MO.getImm());
  if (MO.isExpr()) {
    // M1: only constant expressions are supported here; symbolic operands are
    // handled through the dedicated fixup paths (branches/JAL).
    const MCConstantExpr *CE = dyn_cast<MCConstantExpr>(MO.getExpr());
    if (CE)
      return static_cast<unsigned>(CE->getValue());
    return 0;
  }
  llvm_unreachable("Unsupported operand kind");
}

unsigned RMMCCodeEmitter::getBranchTarget(
    const MCInst &MI, unsigned OpNo, SmallVectorImpl<MCFixup> &Fixups,
    const MCSubtargetInfo & /*STI*/) const {
  const MCOperand &MO = MI.getOperand(OpNo);
  if (MO.isExpr()) {
    MCFixup FX = MCFixup::create(
        0, MO.getExpr(), MCFixupKind(RM::fixup_rm_pcrel_12));
    FX.setPCRel();
    Fixups.push_back(FX);
    return 0;
  }
  return static_cast<unsigned>(MO.getImm() >> 2);
}

unsigned RMMCCodeEmitter::getJALTarget(
    const MCInst &MI, unsigned OpNo, SmallVectorImpl<MCFixup> &Fixups,
    const MCSubtargetInfo & /*STI*/) const {
  const MCOperand &MO = MI.getOperand(OpNo);
  if (MO.isExpr()) {
    MCFixup FX = MCFixup::create(
        0, MO.getExpr(), MCFixupKind(RM::fixup_rm_pcrel_21));
    FX.setPCRel();
    Fixups.push_back(FX);
    return 0;
  }
  return static_cast<unsigned>(MO.getImm() >> 2);
}

unsigned RMMCCodeEmitter::getUImm18(
    const MCInst &MI, unsigned OpNo, SmallVectorImpl<MCFixup> &Fixups,
    const MCSubtargetInfo & /*STI*/) const {
  const MCOperand &MO = MI.getOperand(OpNo);
  if (MO.isExpr()) {
    bool PcRel = MI.getOpcode() == RM::AUIPC;
    // TLS 物化（TLS_LE_CG）用同一个 LU12I 指令，但重定位类型是
    // R_RM_TLS_TPREL（值 = TP 相对偏移，不是地址）。AsmPrinter 会给这个
    // MCInst 置 flags=1 来区分；普通 LU12I 绝对地址是 flags=0。
    unsigned Flags = MI.getFlags();
    // flags=1: 地址物化（LU12I=TLS_TPREL / AUIPC=GOT_PCREL）
    // flags=2: AUIPC 物化 TLS general-dynamic 的 GOT {mod,off} 槽对
    // flags=3: AUIPC 物化 TLS initial-exec 的 GOT TP 偏移槽
    MCFixupKind Kind = (Flags == 3)      ? RM::fixup_rm_tls_ie_addr
                       : (Flags == 2)    ? RM::fixup_rm_tls_gd_addr
                       : (Flags == 1) && !PcRel ? RM::fixup_rm_tls_tprel
                       : (Flags == 1)    ? RM::fixup_rm_got_pcrel_addr
                       : PcRel           ? RM::fixup_rm_pcrel_addr
                                         : RM::fixup_rm_abs_addr;
    MCFixup FX = MCFixup::create(0, MO.getExpr(), MCFixupKind(Kind));
    if (PcRel)
      FX.setPCRel();
    Fixups.push_back(FX);
    return 0;
  }
  if (MO.isImm())
    return static_cast<unsigned>(MO.getImm());
  llvm_unreachable("Unsupported uimm18 operand");
}

unsigned RMMCCodeEmitter::getMemImmScale(const MCInst &MI, unsigned OpNo,
                                         unsigned Scale) const {
  const MCOperand &MO = MI.getOperand(OpNo);
  if (MO.isExpr()) {
    // M1: symbolic memory offsets are not supported yet.
    return 0;
  }
  int64_t Imm = MO.getImm();
  return static_cast<unsigned>(Imm >> llvm::Log2_64(Scale));
}

unsigned RMMCCodeEmitter::getMemImm1(
    const MCInst &MI, unsigned OpNo, SmallVectorImpl<MCFixup> & /*Fixups*/,
    const MCSubtargetInfo & /*STI*/) const {
  return getMemImmScale(MI, OpNo, 1);
}
unsigned RMMCCodeEmitter::getMemImm2(
    const MCInst &MI, unsigned OpNo, SmallVectorImpl<MCFixup> & /*Fixups*/,
    const MCSubtargetInfo & /*STI*/) const {
  return getMemImmScale(MI, OpNo, 2);
}
unsigned RMMCCodeEmitter::getMemImm4(
    const MCInst &MI, unsigned OpNo, SmallVectorImpl<MCFixup> & /*Fixups*/,
    const MCSubtargetInfo & /*STI*/) const {
  return getMemImmScale(MI, OpNo, 4);
}
unsigned RMMCCodeEmitter::getMemImm8(
    const MCInst &MI, unsigned OpNo, SmallVectorImpl<MCFixup> & /*Fixups*/,
    const MCSubtargetInfo & /*STI*/) const {
  return getMemImmScale(MI, OpNo, 8);
}

void RMMCCodeEmitter::encodeInstruction(const MCInst &MI,
                                        SmallVectorImpl<char> &CB,
                                        SmallVectorImpl<MCFixup> &Fixups,
                                        const MCSubtargetInfo &STI) const {
  uint64_t Bits = getBinaryCodeForInstr(MI, Fixups, STI);
  uint32_t V = static_cast<uint32_t>(Bits);
  CB.push_back(static_cast<char>(V & 0xff));
  CB.push_back(static_cast<char>((V >> 8) & 0xff));
  CB.push_back(static_cast<char>((V >> 16) & 0xff));
  CB.push_back(static_cast<char>((V >> 24) & 0xff));
}

#include "RMGenMCCodeEmitter.inc"

MCCodeEmitter *llvm::createRMMCCodeEmitter(const MCInstrInfo &MCII,
                                           MCContext &Ctx) {
  return new RMMCCodeEmitter(MCII, Ctx);
}
