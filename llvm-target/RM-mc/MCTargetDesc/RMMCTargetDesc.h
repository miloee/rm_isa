//===- RMMCTargetDesc.h - RM Target Descriptions ----------*- C++ -*-===//

#ifndef LLVM_LIB_TARGET_RM_MCTARGETDESC_RMMCTARGETDESC_H
#define LLVM_LIB_TARGET_RM_MCTARGETDESC_RMMCTARGETDESC_H

#include "llvm/MC/MCInstrDesc.h"
#include "llvm/Support/Compiler.h"
#include <memory>

namespace llvm {

class MCAsmBackend;
class MCAsmInfo;
class MCCodeEmitter;
class MCContext;
class MCInstrInfo;
class MCInstPrinter;
class MCRegisterInfo;
class MCSubtargetInfo;
class MCTargetOptions;
class MCStreamer;
class MCObjectTargetWriter;
class Target;
class Triple;
class StringRef;
class raw_ostream;
class formatted_raw_ostream;

MCAsmInfo *createRMMCAsmInfo(const MCRegisterInfo &MRI, const Triple &TT,
                             const MCTargetOptions &Options);
MCCodeEmitter *createRMMCCodeEmitter(const MCInstrInfo &MCII,
                                     MCContext &Ctx);
MCAsmBackend *createRMAsmBackend(const Target &T, const MCSubtargetInfo &STI,
                                 const MCRegisterInfo &MRI,
                                 const MCTargetOptions &Options);
MCInstPrinter *createRMMCInstPrinter(const Triple &T, unsigned SyntaxVariant,
                                     const MCAsmInfo &MAI,
                                     const MCInstrInfo &MII,
                                     const MCRegisterInfo &MRI);
std::unique_ptr<MCObjectTargetWriter>
createRMELFObjectWriter(uint8_t OSABI, bool Is64Bit);

} // namespace llvm

#define GET_INSTRINFO_ENUM
#include "RMGenInstrInfo.inc"

#define GET_REGINFO_ENUM
#include "RMGenRegisterInfo.inc"

#endif // LLVM_LIB_TARGET_RM_MCTARGETDESC_RMMCTARGETDESC_H
