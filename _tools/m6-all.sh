#!/bin/bash
# 跑全部 M6 用户态验收脚本，汇总 RESULT 行
set -uo pipefail
cd /mnt/d/dsh_workspace
pass=0; fail=0
for s in m6-hello.sh m6-hello-diff.sh m6-libc.sh m6-hello-elf.sh m6-argv.sh m6-read.sh m6-file.sh m6-varargs.sh m6-sort.sh m6-wc.sh m6-lines.sh m6-grep.sh m6-calc.sh m6-cat.sh m6-fmt.sh m6-err.sh m6-atomic.sh m6-sys.sh m6-sys2.sh m6-sha.sh; do
  line=$(bash _tools/$s 2>&1 | grep -oE 'RESULT: PASS.*' | head -1)
  if [ -n "$line" ]; then echo "PASS $s : $line"; pass=$((pass+1)); else echo "FAIL $s"; fail=$((fail+1)); fi
done
echo "==== M6 scripts: PASS=$pass FAIL=$fail ===="
[ "$fail" = "0" ]
