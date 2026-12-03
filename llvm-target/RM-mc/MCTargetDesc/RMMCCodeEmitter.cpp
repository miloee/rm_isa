//===- RMMCCodeEmitter.cpp - Convert RM code to machine code -*- C++ -*-===//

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

  unsigned getImmScale4(const MCInst &MI, unsigned OpNo,
                        SmallVectorImpl<MCFixup> &Fixups,
                        const MCSubtargetInfo &STI) const;
  unsigned getImmScale8(const MCInst &MI, unsigned OpNo,
                        SmallVectorImpl<MCFixup> &Fixups,
                        const MCSubtargetInfo &STI) const;

  uint64_t getBinaryCodeForInstr(const MCInst &MI,
                                 SmallVectorImpl<MCFixup> &Fixups,
                                 const MCSubtargetInfo &STI) const;
};

} // end anonymous namespace

unsigned RMMCCodeEmitter::getMachineOpValue(const MCInst & /*MI*/,
                                            const MCOperand &MO,
                                            SmallVectorImpl<MCFixup> & /*Fixups*/,
                                            const MCSubtargetInfo & /*STI*/) const {
  if (MO.isReg())
    return Ctx.getRegisterInfo()->getEncodingValue(MO.getReg());
  if (MO.isImm())
    return static_cast<unsigned>(MO.getImm());
  if (MO.isExpr()) {
    // M1: 只支持常量表达式；符号重定位留到 M4。
    const MCConstantExpr *CE = dyn_cast<MCConstantExpr>(MO.getExpr());
    if (CE)
      return static_cast<unsigned>(CE->getValue());
    return 0;
  }
  llvm_unreachable("Unsupported operand kind");
}

unsigned RMMCCodeEmitter::getImmScale4(const MCInst &MI, unsigned OpNo,
                                       SmallVectorImpl<MCFixup> &Fixups,
                                       const MCSubtargetInfo &STI) const {
  const MCOperand &MO = MI.getOperand(OpNo);
  if (MO.isExpr()) {
    // 分支目标：按操作数个数区分 off13 / off19 / off25 三种位移字段
    unsigned NumOps = MI.getNumOperands();
    unsigned Kind = RM::fixup_rm_pcrel_13;
    if (NumOps == 1)
      Kind = RM::fixup_rm_pcrel_25;
    else if (NumOps == 2)
      Kind = RM::fixup_rm_pcrel_19;
    MCFixup FX = MCFixup::create(0, MO.getExpr(), MCFixupKind(Kind));
    FX.setPCRel();
    Fixups.push_back(FX);
    return 0;
  }
  return getMachineOpValue(MI, MO, Fixups, STI) >> 2;
}

unsigned RMMCCodeEmitter::getImmScale8(const MCInst &MI, unsigned OpNo,
                                       SmallVectorImpl<MCFixup> &Fixups,
                                       const MCSubtargetInfo &STI) const {
  return getMachineOpValue(MI, MI.getOperand(OpNo), Fixups, STI) >> 3;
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
