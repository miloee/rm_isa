#!/bin/bash
B=/home/milo/rvv-alt/llvm-official/build-official/bin/llc
file $B | head -2
nm -C $B 2>/dev/null | wc -l
# 用 addr2line 尝试解析崩溃地址
objdump -d $B --start-address=0x0 2>/dev/null | head -1