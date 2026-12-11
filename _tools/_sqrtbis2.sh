#!/bin/bash
cd /mnt/d/dsh_workspace
B=/home/milo/rvv-alt/llvm-official/build-official/bin
SRC=_tmp/malardalen-llc/sqrt-sqrt_fabsfix.ll
D=/tmp/sqrtbis; mkdir -p $D
run(){ echo -n "$1 : "; $B/llc -mtriple=rm -O1 -filetype=obj "$2" -o /dev/null >/dev/null 2>&1; echo rc=$?; }
# E: 去掉 fpext/fptrunc 链（%17 直接等于 %12）
sed 's/%17 = fptrunc double %16 to float/%17 = fadd float %16, %12/' $SRC > $D/e.ll
run "E no-fptrunc" $D/e.ll
# F: 把 select 的两个候选改成同一值（保留 select 结构）
sed 's/%23 = select i1 %21, float %22, float %20/%23 = select i1 %21, float %20, float %20/' $SRC > $D/f.ll
run "F sel-same" $D/f.ll
# G: 把 fneg 去掉
sed 's/%22 = fneg float %20/%22 = fadd float %20, %20/' $SRC > $D/g.ll
run "G no-fneg" $D/g.ll
# H: 原样但 -O1 加 -enable-unsafe-fp-math 关闭（看是否 FP 语义相关）
echo -n "H O2 -fp-contract=off : "; $B/llc -mtriple=rm -O2 -fp-contract=off -filetype=obj $SRC -o /dev/null >/dev/null 2>&1; echo rc=$?