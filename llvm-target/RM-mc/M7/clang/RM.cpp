//===--- RM.cpp - Implement RM target feature support --------------------===//
//
// Part of the LLVM Project, under the Apache License v2.0 with LLVM Exceptions.
// See https://llvm.org/LICENSE.txt for license information.
// SPDX-License-Identifier: Apache-2.0 WITH LLVM-exception
//
//===----------------------------------------------------------------------===//
//
// This file implements RM TargetInfo objects.
//
//===----------------------------------------------------------------------===//

#include "RM.h"
#include "clang/Basic/MacroBuilder.h"
#include "llvm/ADT/StringRef.h"

using namespace clang;
using namespace clang::targets;

const char *const RMTargetInfo::GCCRegNames[] = {
    "r0",  "r1",  "r2",  "r3",  "r4",  "r5",  "r6",  "r7",  "r8",  "r9",
    "r10", "r11", "r12", "r13", "r14", "r15", "r16", "r17", "r18", "r19",
    "r20", "r21", "r22", "r23", "r24", "r25", "r26", "r27", "r28", "r29",
    "r30", "r31", "r32", "r33", "r34", "r35", "r36", "r37", "r38", "r39",
    "r40", "r41", "r42", "r43", "r44", "r45", "r46", "r47", "r48", "r49",
    "r50", "r51", "r52", "r53", "r54", "r55", "r56", "r57", "r58", "r59",
    "r60", "r61", "r62", "r63"};

ArrayRef<const char *> RMTargetInfo::getGCCRegNames() const {
  return llvm::ArrayRef(GCCRegNames);
}

// 别名与 RMRegisterInfo.td / RM ABI 保持一致：
//   ra = r16、tp = r17、sp = r18、c0..c15 = r0..r15、r63 是编译器零寄存器。
const TargetInfo::GCCRegAlias RMTargetInfo::GCCRegAliases[] = {
    {{"ra"}, "r16"},
    {{"tp"}, "r17"},
    {{"sp"}, "r18"},
    {{"c0"}, "r0"},   {{"c1"}, "r1"},   {{"c2"}, "r2"},   {{"c3"}, "r3"},
    {{"c4"}, "r4"},   {{"c5"}, "r5"},   {{"c6"}, "r6"},   {{"c7"}, "r7"},
    {{"c8"}, "r8"},   {{"c9"}, "r9"},   {{"c10"}, "r10"}, {{"c11"}, "r11"},
    {{"c12"}, "r12"}, {{"c13"}, "r13"}, {{"c14"}, "r14"}, {{"c15"}, "r15"},
};

ArrayRef<TargetInfo::GCCRegAlias> RMTargetInfo::getGCCRegAliases() const {
  return llvm::ArrayRef(GCCRegAliases);
}

void RMTargetInfo::getTargetDefines(const LangOptions &Opts,
                                    MacroBuilder &Builder) const {
  Builder.defineMacro("__rm");
  Builder.defineMacro("__rm__");
  Builder.defineMacro("__rm_xlen", "64");

  // 统一寄存器文件：没有独立的 FP 寄存器文件，但 f32/f64 运算是一等公民
  // （ISA 有 fmadd.d/fdiv.d 等），所以 flen 报 64 让编译器启用硬件浮点路径。
  Builder.defineMacro("__rm_flen", "64");
  Builder.defineMacro("__rm_fdiv");
  Builder.defineMacro("__rm_fsqrt");

  // ISA 有 amo*.w/.d 与 cas.w/cas.d（静态 CAS），没有 LR/SC。后端已把
  // 32/64 位 atomicrmw 选到 amo*.w/.d、32/64 位 cmpxchg 选到 cas.w/cas.d；
  // 8/16 位 RMW/cmpxchg 由 AtomicExpand 扩成 32 位 CAS 循环（cas.w），因此
  // 1/2/4/8 字节的 __sync_* 都能内联成 cmpxchg，不依赖 libatomic。
  Builder.defineMacro("__rm_atomic");
  Builder.defineMacro("__GCC_HAVE_SYNC_COMPARE_AND_SWAP_1");
  Builder.defineMacro("__GCC_HAVE_SYNC_COMPARE_AND_SWAP_2");
  Builder.defineMacro("__GCC_HAVE_SYNC_COMPARE_AND_SWAP_4");
  Builder.defineMacro("__GCC_HAVE_SYNC_COMPARE_AND_SWAP_8");

  // 小代码模型（与 llc 的默认 code model 一致）。
  Builder.defineMacro("__rm_cmodel_medlow");

  // 软件零寄存器：r63 在入口清零并保持只读，li rd, imm 是一条 addi。
  Builder.defineMacro("__rm_soft_zero", "r63");
}
