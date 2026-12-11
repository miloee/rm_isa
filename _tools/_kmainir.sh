#!/bin/bash
cd /mnt/d/dsh_workspace
SRC=_tmp/malardalen-llc/lms-lms.ll
awk '/^define.*@kmain(/{f=1} f{print} f&&/^}/{exit}' $SRC | grep -oE "(select i1|fcmp|fpext|fptrunc|fneg|fmuladd|llvm.[a-z0-9.]+)" | sort | uniq -c
echo "--- lines:"
awk '/^define.*@kmain(/{f=1} f{print} f&&/^}/{exit}' $SRC | wc -l