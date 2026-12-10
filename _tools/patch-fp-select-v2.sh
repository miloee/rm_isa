#!/bin/bash
set -e
for F in /home/milo/rvv-alt/llvm-official/llvm-project-23.1.7.src/llvm/lib/Target/RM/CodeGen/RMISelLowering.cpp /mnt/d/dsh_workspace/llvm-target/RM-mc/CodeGen/RMISelLowering.cpp; do
  echo "patching $F"
  python3 - "$F" <<PY
import sys
p = sys.argv[1]
s = open(p, encoding="utf-8").read()
old = """    // FP bitcast must stay width-matched: f32<->i32, f64<->i64 (RMISelDAGToDAG only
    // handles same-width BITCAST; f32->i64 fell through to an unmapped reg class).
    EVT OpVT = VT;
    if (VT == MVT::f32) OpVT = MVT::i32;
    else if (VT == MVT::f64) OpVT = MVT::i64;"""
new = """    // CSEL always operates on i64. For f32, bitcast to i32 then zero-extend to
    // i64 (not a direct f32->i64 bitcast, which RMISelDAGToDAG cannot select).
    EVT OpVT = MVT::i64;"""
assert old in s, "OpVT pattern not found"
s = s.replace(old, new, 1)
old2 = """    if (VT.isFloatingPoint()) {
      TV = DAG.getNode(ISD::BITCAST, DL, OpVT, TV);
      FV = DAG.getNode(ISD::BITCAST, DL, OpVT, FV);
    }"""
new2 = """    if (VT.isFloatingPoint()) {
      if (VT == MVT::f32) {
        TV = DAG.getNode(ISD::BITCAST, DL, MVT::i32, TV);
        FV = DAG.getNode(ISD::BITCAST, DL, MVT::i32, FV);
        TV = DAG.getNode(ISD::ZERO_EXTEND, DL, MVT::i64, TV);
        FV = DAG.getNode(ISD::ZERO_EXTEND, DL, MVT::i64, FV);
      } else {
        TV = DAG.getNode(ISD::BITCAST, DL, MVT::i64, TV);
        FV = DAG.getNode(ISD::BITCAST, DL, MVT::i64, FV);
      }
    }"""
assert old2 in s, "bitcast pattern not found"
s = s.replace(old2, new2, 1)
old3 = """    if (VT.isFloatingPoint())
      Sel = DAG.getNode(ISD::BITCAST, DL, VT, Sel);"""
new3 = """    if (VT.isFloatingPoint()) {
      if (VT == MVT::f32) Sel = DAG.getNode(ISD::TRUNCATE, DL, MVT::i32, Sel);
      Sel = DAG.getNode(ISD::BITCAST, DL, VT, Sel);
    }"""
assert old3 in s, "result bitcast pattern not found"
s = s.replace(old3, new3, 1)
open(p, "w", encoding="utf-8").write(s)
print("patched", p)
PY
done
