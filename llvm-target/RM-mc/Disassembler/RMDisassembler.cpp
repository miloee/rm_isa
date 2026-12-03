//===- RMDisassembler.cpp - Disassembler for RM -------------*- C++ -*-===//

#include "MCTargetDesc/RMMCTargetDesc.h"
#include "TargetInfo/RMTargetInfo.h"
#include "llvm/MC/MCContext.h"
#include "llvm/MC/MCDecoder.h"
#include "llvm/MC/MCDecoderOps.h"
#include "llvm/MC/MCDisassembler/MCDisassembler.h"
#include "llvm/MC/MCInst.h"
#include "llvm/MC/MCInstrInfo.h"
#include "llvm/MC/MCRegisterInfo.h"
#include "llvm/MC/MCSubtargetInfo.h"
#include "llvm/MC/TargetRegistry.h"
#include "llvm/Support/Compiler.h"
#include "llvm/Support/Endian.h"
#include "llvm/Support/LEB128.h"
#include "llvm/Support/MathExtras.h"

using namespace llvm;
using namespace llvm::MCD;
typedef MCDisassembler::DecodeStatus DecodeStatus;

#define DEBUG_TYPE "rm-disassembler"

namespace {

template <unsigned N>
static MCDisassembler::DecodeStatus DecodeSImm(MCInst &Inst, uint64_t Imm, uint64_t /*Address*/,
                               const MCDisassembler * /*Decoder*/) {
  Inst.addOperand(MCOperand::createImm(SignExtend64<N>(Imm)));
  return MCDisassembler::Success;
}

template <unsigned N, unsigned Shift>
static MCDisassembler::DecodeStatus DecodeSImmScaled(MCInst &Inst, uint64_t Imm,
                                     uint64_t /*Address*/,
                                     const MCDisassembler * /*Decoder*/) {
  Inst.addOperand(MCOperand::createImm(SignExtend64<N>(Imm) * (1 << Shift)));
  return MCDisassembler::Success;
}

template <unsigned N>
static MCDisassembler::DecodeStatus DecodeUImm(MCInst &Inst, uint64_t Imm, uint64_t /*Address*/,
                               const MCDisassembler * /*Decoder*/) {
  Inst.addOperand(MCOperand::createImm(Imm & ((1ULL << N) - 1)));
  return MCDisassembler::Success;
}

static MCDisassembler::DecodeStatus DecodeGPRRegisterClass(MCInst &Inst, uint64_t RegNo,
                                          uint64_t /*Address*/,
                                          const MCDisassembler * /*Decoder*/) {
  if (RegNo > 63)
    return MCDisassembler::Fail;
  Inst.addOperand(MCOperand::createReg(RM::R0 + RegNo));
  return MCDisassembler::Success;
}

static MCDisassembler::DecodeStatus DecodeFPRRegisterClass(MCInst &Inst, uint64_t RegNo,
                                          uint64_t /*Address*/,
                                          const MCDisassembler * /*Decoder*/) {
  if (RegNo > 63)
    return MCDisassembler::Fail;
  Inst.addOperand(MCOperand::createReg(RM::F0 + RegNo));
  return MCDisassembler::Success;
}

static MCDisassembler::DecodeStatus DecodeCRegRegisterClass(MCInst &Inst, uint64_t RegNo,
                                           uint64_t /*Address*/,
                                           const MCDisassembler * /*Decoder*/) {
  if (RegNo > 15)
    return MCDisassembler::Fail;
  Inst.addOperand(MCOperand::createReg(RM::C0 + RegNo));
  return MCDisassembler::Success;
}

} // end anonymous namespace

#include "RMGenDisassemblerTables.inc"

namespace {

class RMDisassembler : public MCDisassembler {
public:
  RMDisassembler(const MCSubtargetInfo &STI, MCContext &Ctx)
      : MCDisassembler(STI, Ctx) {}

  DecodeStatus getInstruction(MCInst &Instr, uint64_t &Size,
                              ArrayRef<uint8_t> Bytes, uint64_t Address,
                              raw_ostream &CStream) const override;
};

} // end anonymous namespace

MCDisassembler::DecodeStatus RMDisassembler::getInstruction(MCInst &Instr, uint64_t &Size,
                                            ArrayRef<uint8_t> Bytes,
                                            uint64_t Address,
                                            raw_ostream &CStream) const {
  if (Bytes.size() < 4) {
    Size = 0;
    return MCDisassembler::Fail;
  }
  Size = 4;
  uint32_t Insn = support::endian::read32le(Bytes.data());
  return decodeInstruction(DecoderTableRM32, Instr, Insn, Address, this, STI);
}

static MCDisassembler *createRMDisassembler(const Target &T,
                                            const MCSubtargetInfo &STI,
                                            MCContext &Ctx) {
  return new RMDisassembler(STI, Ctx);
}

extern "C" LLVM_EXTERNAL_VISIBILITY void LLVMInitializeRMDisassembler() {
  TargetRegistry::RegisterMCDisassembler(getTheRMTarget(), createRMDisassembler);
}
