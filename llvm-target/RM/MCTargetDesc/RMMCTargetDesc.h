//===-- RMMCTargetDesc.h - RM Target Descriptions ---------*- C++ -*-===//
//
// Part of the LLVM Project, under the Apache License v2.0 with LLVM Exceptions.
// See https://llvm.org/LICENSE.txt for license information.
// SPDX-License-Identifier: Apache-2.0 WITH LLVM-exception
//
//===----------------------------------------------------------------------===//
//
// This file provides RM specific target descriptions.
//
//===----------------------------------------------------------------------===//

#ifndef LLVM_LIB_TARGET_RM_MCTARGETDESC_RMMCTARGETDESC_H
#define LLVM_LIB_TARGET_RM_MCTARGETDESC_RMMCTARGETDESC_H

#include "llvm/MC/MCRegisterInfo.h"
#include "llvm/MC/MCTargetOptions.h"
#include "llvm/Support/DataTypes.h"

namespace llvm {
class MCAsmBackend;
class MCCodeEmitter;
class MCContext;
class MCInstrInfo;
class MCObjectTargetWriter;
class MCSubtargetInfo;
class Target;

MCCodeEmitter *createRMMCCodeEmitter(const MCInstrInfo &MCII,
                                        MCContext &Ctx);

MCAsmBackend *createRMAsmBackend(const Target &T, const MCSubtargetInfo &STI,
                                    const MCRegisterInfo &MRI,
                                    const MCTargetOptions &Options);

std::unique_ptr<MCObjectTargetWriter> createRMELFObjectWriter(uint8_t OSABI);
} // namespace llvm

// Defines symbolic names for RM registers.  This defines a mapping from
// register name to register number.
#define GET_REGINFO_ENUM
#include "RMGenRegisterInfo.inc"

// Defines symbolic names for the RM instructions.
#define GET_INSTRINFO_ENUM
#define GET_INSTRINFO_MC_HELPER_DECLS
#include "RMGenInstrInfo.inc"

#define GET_SUBTARGETINFO_ENUM
#include "RMGenSubtargetInfo.inc"

#endif // LLVM_LIB_TARGET_RM_MCTARGETDESC_RMMCTARGETDESC_H
