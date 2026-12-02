//===-- RMTargetMachine.cpp - Define TargetMachine for RM ---------===//
//
// Part of the LLVM Project, under the Apache License v2.0 with LLVM Exceptions.
// See https://llvm.org/LICENSE.txt for license information.
// SPDX-License-Identifier: Apache-2.0 WITH LLVM-exception
//
//===----------------------------------------------------------------------===//
//
// Implements the info about RM target spec.
//
//===----------------------------------------------------------------------===//

#include "RMTargetMachine.h"

#include "RM.h"
#include "RMMachineFunctionInfo.h"
#include "RMTargetObjectFile.h"
#include "RMTargetTransformInfo.h"
#include "TargetInfo/RMTargetInfo.h"
#include "llvm/Analysis/TargetTransformInfo.h"
#include "llvm/CodeGen/Passes.h"
#include "llvm/CodeGen/TargetPassConfig.h"
#include "llvm/MC/TargetRegistry.h"
#include "llvm/Support/Compiler.h"
#include "llvm/Target/TargetOptions.h"
#include <optional>

using namespace llvm;

extern "C" LLVM_ABI LLVM_EXTERNAL_VISIBILITY void LLVMInitializeRMTarget() {
  // Register the target.
  RegisterTargetMachine<RMTargetMachine> registered_target(
      getTheRMTarget());
  PassRegistry &PR = *PassRegistry::getPassRegistry();
  initializeRMAsmPrinterPass(PR);
  initializeRMDAGToDAGISelLegacyPass(PR);
  initializeRMMemAluCombinerPass(PR);
}

static Reloc::Model getEffectiveRelocModel(std::optional<Reloc::Model> RM) {
  return RM.value_or(Reloc::PIC_);
}

RMTargetMachine::RMTargetMachine(
    const Target &T, const Triple &TT, StringRef Cpu, StringRef FeatureString,
    const TargetOptions &Options, std::optional<Reloc::Model> RM,
    std::optional<CodeModel::Model> CodeModel, CodeGenOptLevel OptLevel,
    bool JIT)
    : CodeGenTargetMachineImpl(
          T, TT.computeDataLayout(), TT, Cpu, FeatureString, Options,
          getEffectiveRelocModel(RM),
          getEffectiveCodeModel(CodeModel, CodeModel::Medium), OptLevel),
      Subtarget(TT, Cpu, FeatureString, *this, Options, getCodeModel(),
                OptLevel),
      TLOF(new RMTargetObjectFile()) {
  initAsmInfo();
}

TargetTransformInfo
RMTargetMachine::getTargetTransformInfo(const Function &F) const {
  return TargetTransformInfo(std::make_unique<RMTTIImpl>(this, F));
}

MachineFunctionInfo *RMTargetMachine::createMachineFunctionInfo(
    BumpPtrAllocator &Allocator, const Function &F,
    const TargetSubtargetInfo *STI) const {
  return RMMachineFunctionInfo::create<RMMachineFunctionInfo>(Allocator,
                                                                    F, STI);
}

namespace {
// RM Code Generator Pass Configuration Options.
class RMPassConfig : public TargetPassConfig {
public:
  RMPassConfig(RMTargetMachine &TM, PassManagerBase *PassManager)
      : TargetPassConfig(TM, *PassManager) {}

  RMTargetMachine &getRMTargetMachine() const {
    return getTM<RMTargetMachine>();
  }

  void addIRPasses() override;
  bool addInstSelector() override;
  void addPreSched2() override;
  void addPreEmitPass() override;
};
} // namespace

TargetPassConfig *
RMTargetMachine::createPassConfig(PassManagerBase &PassManager) {
  return new RMPassConfig(*this, &PassManager);
}

void RMPassConfig::addIRPasses() {
  addPass(createAtomicExpandLegacyPass());

  TargetPassConfig::addIRPasses();
}

// Install an instruction selector pass.
bool RMPassConfig::addInstSelector() {
  addPass(createRMISelDag(getRMTargetMachine()));
  return false;
}

// Implemented by targets that want to run passes immediately before
// machine code is emitted.
void RMPassConfig::addPreEmitPass() {
  addPass(createRMDelaySlotFillerPass(getRMTargetMachine()));
}

// Run passes after prolog-epilog insertion and before the second instruction
// scheduling pass.
void RMPassConfig::addPreSched2() {
  addPass(createRMMemAluCombinerPass());
}
