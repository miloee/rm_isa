#!/bin/bash
cd /mnt/d/dsh_workspace
B=/home/milo/rvv-alt/llvm-official/build-official/bin
SRC=_tmp/malardalen-llc/sqrt-sqrt_fabsfix.ll
D=/tmp/sqrtbis; mkdir -p $D
run(){ echo -n "$1 : "; $B/llc -mtriple=rm -O1 -filetype=obj "$2" -o /dev/null >/dev/null 2>&1; echo rc=$?; }
# 变体 A: 去掉两处 fmuladd
sed 's/%12 = tail call float @llvm.fmuladd.f32(float %11, float %8, float %0)/%12 = fadd float %11, %8/; s/%20 = tail call float @llvm.fmuladd.f32(float %19, float %18, float %0)/%20 = fadd float %19, %18/' $SRC > $D/a.ll
run "A no-fma" $D/a.ll
# 变体 B: 去掉 select（改成 fadd）
sed 's/%23 = select i1 %21, float %22, float %20/%23 = fadd float %22, %20/' $SRC > $D/b.ll
run "B no-select" $D/b.ll
# 变体 C: 去掉 fpext/fptrunc 段（把 %16 换成 %13）
sed 's/%16 = fdiv double %13, %15/%16 = fdiv double %13, %13/' $SRC > $D/c.ll
run "C no-div-fix" $D/c.ll
# 变体 D: 去掉 fcmp+select
sed 's/%21 = fcmp olt float %20, 0.000000e+00/%21 = fcmp olt float %20, %20/' $SRC > $D/d.ll
run "D cmp-self" $D/d.ll