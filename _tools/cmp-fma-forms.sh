#!/bin/bash
D=/mnt/d/dsh_workspace/_tmp/malardalen-llc
echo ===O2 fmuladd forms===
grep "fmuladd" $D/lms-lms.ll | sed "s/%[0-9]*/%N/g" | sort -u | head -10
echo ===O0 fmuladd forms===
grep "fmuladd" $D/lms--O0.ll | sed "s/%[0-9]*/%N/g" | sort -u | head -10
