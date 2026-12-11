#!/bin/bash
cd /mnt/d/dsh_workspace
git add -A
git commit -q -m "RM: fix three real miscompiles found by the embedded suites

1. FP extending loads / truncating stores were never converted.
   fpext(load f32) was folded into an f32 EXTLOAD whose result was used as an
   f64, and fptrunc(store f32) into a truncating store of an f64 -- RM's lw/sw
   only move 32 bits, so the f32 payload was reinterpreted as f64.
   (TACLe lms returned INT_MAX instead of 0.)  Mark these Expand, matching
   RV64, so we get lw + fcvt.d.s / fcvt.s.d + sw.

2. eliminateFrameIndex stuffed the frame offset into ADDI's 11-bit immediate.
   Frames larger than ~1KB (filterbank has four float[256] locals) overflowed:
   3080 silently truncated to -1016, so the address pointed outside the frame.
   Materialise the offset with lu12i+addi+add when it does not fit, and
   scavenge a scratch register for out-of-range load/store displacements.

3. RMCSelCondFold could hand one r15 value to two different conditions.
   r15 is a single physical register; folding a second condition inside the
   live range of an already-folded one clobbers it (sin() mixed up the sign of
   its result).  Collect candidate live ranges per block, schedule them so they
   never overlap, and treat any unfolded CSEL_CG in the range as a clash (its
   AsmPrinter expansion writes r15).

Suites: Malardalen 24 -> 29/29, TACLe 16 -> 19/20 (matrix1 is clang UB, the
RV64 backend generates the same infinite loop), SciMark2 FAIL -> PASS.
accept-all.sh --full: 22/22." 2>&1|tail -3
git log --oneline -2