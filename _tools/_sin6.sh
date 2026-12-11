#!/bin/bash
cd /mnt/d/dsh_workspace
B=/home/milo/rvv-alt/llvm-official/build-official/bin
echo "=== sin 全文（找所有 flt.d / csel / mv r15）:"
$B/llc -mtriple=rm -O2 _tmp/sintest/m.ll -o - 2>/dev/null | sed -n '/^sin:/,/Lfunc_end/p' | grep -nE "flt\.|fle\.|feq\.|csel|r15|blt|bge|\bbr"