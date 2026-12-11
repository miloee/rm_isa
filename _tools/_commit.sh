#!/bin/bash
cd /mnt/d/dsh_workspace
git add -A
git status --short | head -20
git commit -q -m "RM: fix two pre-existing ISel crashes (FP select width-changing bitcast, i1 load/store never selected); weak time stubs

* SELECT lowering bitcast f32->i64 was an illegal width-changing bitcast: it
  produced a DAG node whose operand types did not match the CSEL_CG machine
  node, which crashed InstrEmitter::constrainRegClass.  GPR carries f32/f64 in
  the same register, so CSEL needs no bitcast at all -- use the original type.
  (Malardalen sqrt, lms)

* LOAD/STORE with MemVT == i1 fell through to 'break', leaving the node
  unselected.  The MIR then contained COPY $noreg and PeepholeOptimizer
  segfaulted while walking the copy chain.  i1 lives in a byte: load it with
  lbu (values are 0/1) and store it with sb.  (Malardalen statemate)

* m5-bench-runtime.c: time/times/clock stubs are now weak so benchmarks that
  define their own 'time' global (statemate) link.

Malardalen: PASS 24 -> 29 (all).  accept-all.sh --full: 22/22." 2>&1 | tail -5
git log --oneline -2