#!/bin/bash
cd /mnt/d/dsh_workspace
B=/home/milo/rvv-alt/llvm-official/build-official/bin
SRC=_tmp/malardalen-llc/lms-lms.ll
D=_tmp/lmsbis; rm -rf $D; mkdir -p $D
# 保留模块头(1-27行: datalayout/triple/globals) + kmain
(head -27 $SRC; sed -n '28,/^}/p' $SRC; echo; grep -E "^declare" $SRC; grep -E "^attributes" $SRC) > $D/kmain.ll
$B/llc -mtriple=rm -O2 -filetype=obj $D/kmain.ll -o /dev/null >/dev/null 2>&1; echo "kmain+globals rc=$?"
# 保留模块头 + lms
(head -27 $SRC; sed -n '/^define.*@lms(/,/^}/p' $SRC; echo; grep -E "^declare" $SRC; grep -E "^attributes" $SRC) > $D/lms.ll
$B/llc -mtriple=rm -O2 -filetype=obj $D/lms.ll -o /dev/null >/dev/null 2>&1; echo "lms+globals rc=$?"