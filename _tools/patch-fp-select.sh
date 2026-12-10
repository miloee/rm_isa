#!/bin/bash
set -e
for F in /home/milo/rvv-alt/llvm-official/llvm-project-23.1.7.src/llvm/lib/Target/RM/CodeGen/RMISelLowering.cpp /mnt/d/dsh_workspace/llvm-target/RM-mc/CodeGen/RMISelLowering.cpp; do
  echo "patching $F"
  python3 - "$F" <<PY
import sys
p = sys.argv[1]
s = open(p, encoding="utf-8").read()
old = """    EVT OpVT = VT.isFloatingPoint() ? MVT::i64 : VT;"""
new = """    // FP bitcast must stay width-matched: f32<->i32, f64<->i64 (RMISelDAGToDAG only
    // handles same-width BITCAST; f32->i64 fell through to an unmapped reg class).
    EVT OpVT = VT;
    if (VT == MVT::f32) OpVT = MVT::i32;
    else if (VT == MVT::f64) OpVT = MVT::i64;"""
assert old in s, "pattern not found in " + p
s = s.replace(old, new, 1)
old2 = """      TV = DAG.getNode(ISD::BITCAST, DL, MVT::i64, TV);
      FV = DAG.getNode(ISD::BITCAST, DL, MVT::i64, FV);"""
new2 = """      TV = DAG.getNode(ISD::BITCAST, DL, OpVT, TV);
      FV = DAG.getNode(ISD::BITCAST, DL, OpVT, FV);"""
assert old2 in s, "bitcast pattern not found in " + p
s = s.replace(old2, new2, 1)
open(p, "w", encoding="utf-8").write(s)
print("patched", p)
PY
done
