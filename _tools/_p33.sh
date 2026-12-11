#!/bin/bash
cd /mnt/d/dsh_workspace
git add -A
git commit -q -m "RM: pair adjacent 64-bit loads/stores into ldp/stp

RM's ldp/stp are fixed consecutive-pair forms (a single $rd implies rd, rd+1),
so CodeGen can never select them without an extra pass that makes the register
allocator aware of the pairing.  This adds that pass.

* RMFrameLowering::assignCalleeSavedSpillSlots now hands out the callee-saved
  slots so that ascending register <=> ascending offset.  The default order is
  ascending register with *descending* offset, which can never form a pair.
* RMPairMem (new, runs in addPreEmitPass, i.e. after PEI has inserted the
  prologue/epilogue and resolved the frame indices) merges two adjacent
  ld/sd whose physical registers are (rd, rd+1) and whose offsets differ by 8.
  LD and SD have different operand orders in the .td (SD: imm/base/value,
  LD: rd/imm/base) and ldp/stp follow their respective forms.
  Rejected when the base register is one of the pair: ldp/stp compute the
  address once, while two independent instructions would see the clobbered base.

Static (same IR, -O2, llvm-objdump real instructions):
  CoreMark+Dhrystone+LINPACK  RM 4144 -> 4046
  vs RV64GC   -7.3% -> -9.5%
  vs AArch64  +4.1% -> +1.6%
  (AArch64 3982; RM 4046; RV64GC 4471)
Dynamic: LINPACK 29951 -> 28378 steps (RV64GC 33177, -14.5%).
Suites: Malardalen 29/29, TACLe 19/20, BEEBS 16/16, SciMark2 PASS, mbedTLS PASS.
accept-all.sh --full: 22/22." 2>&1|tail -2
git log --oneline -2