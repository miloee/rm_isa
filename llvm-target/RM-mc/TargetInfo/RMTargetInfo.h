//===- RMTargetInfo.h - RM Target Info --------------------*- C++ -*-===//
//
// 由 RM-mc 骨架手写（M1/MC 层），不是 Lanai 派生。
//
//===----------------------------------------------------------------------===//

#ifndef LLVM_LIB_TARGET_RM_TARGETINFO_RMTARGETINFO_H
#define LLVM_LIB_TARGET_RM_TARGETINFO_RMTARGETINFO_H

namespace llvm {

class Target;

Target &getTheRMTarget();

} // namespace llvm

#endif // LLVM_LIB_TARGET_RM_TARGETINFO_RMTARGETINFO_H
