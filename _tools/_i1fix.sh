#!/bin/bash
cd /mnt/d/dsh_workspace
B=/home/milo/rvv-alt/llvm-official/build-official/bin
D=_tmp/sqrtmin
run(){ for o in O0 O1 O2; do $B/llc -mtriple=rm -$o -filetype=obj "$D/$1.ll" -o /dev/null >/dev/null 2>&1; echo -n "$1 $o=$? "; done; echo; }
for f in m1 q1 q2 c5 c7 c11 c12 n2 pat3 pC fullpat; do [ -f $D/$f.ll ] && run $f; done
echo "--- sqrt/lms:"
for o in O1 O2; do $B/llc -mtriple=rm -$o -filetype=obj _tmp/malardalen-llc/sqrt-sqrt_fabsfix.ll -o /dev/null >/dev/null 2>&1; echo -n "sqrt $o=$? "; done; echo
for o in O1 O2; do $B/llc -mtriple=rm -$o -filetype=obj _tmp/malardalen-llc/lms-lms.ll -o /dev/null >/dev/null 2>&1; echo -n "lms $o=$? "; done; echo