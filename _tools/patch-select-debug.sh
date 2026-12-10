#!/bin/bash
set -e
for F in /home/milo/rvv-alt/llvm-official/llvm-project-23.1.7.src/llvm/lib/Target/RM/CodeGen/RMISelDAGToDAG.cpp /mnt/d/dsh_workspace/llvm-target/RM-mc/CodeGen/RMISelDAGToDAG.cpp; do
  echo patching $F
  python3 - "$F" <<PY
import sys
p = sys.argv[1]
s = open(p, encoding="utf-8").read()
needle = "void RMDAGToDAGISel::Select(SDNode *N) {"
i = s.find(needle)
assert i >= 0, "Select not found"
br = s.find("{", i)
code = chr(10) + "  errs() " + chr(60)*2 + " chr_stub" + chr(59)
code = chr(10) + '  errs() ' + chr(60)*2 + ' "RM_SELECT opcode=" ' + chr(60)*2 + ' N->getOpcode() ' + chr(60)*2 + ' " vt=" ' + chr(60)*2 + ' N->getSimpleValueType(0) ' + chr(60)*2 + ' "\n";'
s = s[:br+1] + code + s[br+1:]
open(p, "w", encoding="utf-8").write(s)
print("patched", p)
PY
done
