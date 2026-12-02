//===-- RMBaseInfo.h - Top level definitions for RM MC ----*- C++ -*-===//
//
// Part of the LLVM Project, under the Apache License v2.0 with LLVM Exceptions.
// See https://llvm.org/LICENSE.txt for license information.
// SPDX-License-Identifier: Apache-2.0 WITH LLVM-exception
//
//===----------------------------------------------------------------------===//
//
// This file contains small standalone helper functions and enum definitions for
// the RM target useful for the compiler back-end and the MC libraries.
//
//===----------------------------------------------------------------------===//

#ifndef LLVM_LIB_TARGET_RM_MCTARGETDESC_RMBASEINFO_H
#define LLVM_LIB_TARGET_RM_MCTARGETDESC_RMBASEINFO_H

#include "RMMCTargetDesc.h"
#include "llvm/MC/MCExpr.h"
#include "llvm/Support/DataTypes.h"
#include "llvm/Support/ErrorHandling.h"

namespace llvm {

// RMII - This namespace holds all of the target specific flags that
// instruction info tracks.
namespace RMII {
// Target Operand Flag enum.
enum TOF {
  //===------------------------------------------------------------------===//
  // RM Specific MachineOperand flags.
  MO_NO_FLAG,

  // MO_ABS_HI/LO - Represents the hi or low part of an absolute symbol
  // address.
  MO_ABS_HI,
  MO_ABS_LO,
};
} // namespace RMII

static inline unsigned getRMRegisterNumbering(MCRegister Reg) {
  switch (Reg.id()) {
  case RM::R0:
    return 0;
  case RM::R1:
    return 1;
  case RM::R2:
  case RM::PC:
    return 2;
  case RM::R3:
    return 3;
  case RM::R4:
  case RM::SP:
    return 4;
  case RM::R5:
  case RM::FP:
    return 5;
  case RM::R6:
    return 6;
  case RM::R7:
    return 7;
  case RM::R8:
  case RM::RV:
    return 8;
  case RM::R9:
    return 9;
  case RM::R10:
  case RM::RR1:
    return 10;
  case RM::R11:
  case RM::RR2:
    return 11;
  case RM::R12:
    return 12;
  case RM::R13:
    return 13;
  case RM::R14:
    return 14;
  case RM::R15:
  case RM::RCA:
    return 15;
  case RM::R16:
    return 16;
  case RM::R17:
    return 17;
  case RM::R18:
    return 18;
  case RM::R19:
    return 19;
  case RM::R20:
    return 20;
  case RM::R21:
    return 21;
  case RM::R22:
    return 22;
  case RM::R23:
    return 23;
  case RM::R24:
    return 24;
  case RM::R25:
    return 25;
  case RM::R26:
    return 26;
  case RM::R27:
    return 27;
  case RM::R28:
    return 28;
  case RM::R29:
    return 29;
  case RM::R30:
    return 30;
  case RM::R31:
    return 31;
  default:
    llvm_unreachable("Unknown register number!");
  }
}
} // namespace llvm
#endif // LLVM_LIB_TARGET_RM_MCTARGETDESC_RMBASEINFO_H
