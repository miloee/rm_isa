#!/bin/bash
F=/mnt/d/dsh_workspace/_tmp/malardalen-llc/kmain-only.ll
grep -nE "select|fcmp|fpext|fptrunc|fmuladd|fdiv|fsqrt" $F | head -80
