//===- RMMCTargetDesc.cpp - RM Target Descriptions --------*- C++ -*-===//

#include "RMMCTargetDesc.h"
#include "RMInstPrinter.h"
#include "RMMCAsmInfo.h"
#include "TargetInfo/RMTargetInfo.h"
#include "llvm/MC/MCAsmInfo.h"
#include "llvm/MC/MCInstrInfo.h"
#include "llvm/MC/MCRegisterInfo.h"
#include "llvm/MC/MCSubtargetInfo.h"
#include "llvm/MC/TargetRegistry.h"
#include "llvm/Support/Compiler.h"

#define GET_INSTRINFO_MC_DESC
#include "RMGenInstrInfo.inc"

#define GET_SUBTARGETINFO_MC_DESC
#include "RMGenSubtargetInfo.inc"

#define GET_REGINFO_MC_DESC
#include "RMGenRegisterInfo.inc"

using namespace llvm;

static MCInstrInfo *createRMMCInstrInfo() {
  MCInstrInfo *X = new MCInstrInfo();
  InitRMMCInstrInfo(X);
  return X;
}

static MCRegisterInfo *createRMMCRegisterInfo(const Triple & /*TT*/) {
  MCRegisterInfo *X = new MCRegisterInfo();
  InitRMMCRegisterInfo(X, /*RA=*/RM::R16);
  return X;
}

static MCSubtargetInfo *createRMMCSubtargetInfo(const Triple &TT,
                                                StringRef CPU, StringRef FS) {
  std::string CPUName = std::string(CPU);
  if (CPUName.empty())
    CPUName = "generic";
  return createRMMCSubtargetInfoImpl(TT, CPUName, /*TuneCPU=*/CPUName, FS);
}

MCAsmInfo *llvm::createRMMCAsmInfo(const MCRegisterInfo & /*MRI*/,
                                   const Triple &TT,
                                   const MCTargetOptions &Options) {
  return new RMMCAsmInfo(TT, Options);
}

MCInstPrinter *llvm::createRMMCInstPrinter(const Triple & /*T*/,
                                           unsigned /*SyntaxVariant*/,
                                           const MCAsmInfo &MAI,
                                           const MCInstrInfo &MII,
                                           const MCRegisterInfo &MRI) {
  return new RMInstPrinter(MAI, MII, MRI);
}

extern "C" LLVM_EXTERNAL_VISIBILITY void LLVMInitializeRMTargetMC() {
  Target &T = getTheRMTarget();
  TargetRegistry::RegisterMCAsmInfo(T, createRMMCAsmInfo);
  TargetRegistry::RegisterMCInstrInfo(T, createRMMCInstrInfo);
  TargetRegistry::RegisterMCRegInfo(T, createRMMCRegisterInfo);
  TargetRegistry::RegisterMCSubtargetInfo(T, createRMMCSubtargetInfo);
  TargetRegistry::RegisterMCAsmBackend(T, createRMAsmBackend);
  TargetRegistry::RegisterMCCodeEmitter(T, createRMMCCodeEmitter);
  TargetRegistry::RegisterMCInstPrinter(T, createRMMCInstPrinter);
}
