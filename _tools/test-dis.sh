#!/bin/bash
MC=/home/milo/rvv-alt/llvm-project/build-rm/bin/llvm-mc
printf '\x00\x80\x92\x20\x3b\x10\x90\x20\x03\x84\x92\x20\x0c\x80\x92\x20\x09\x00\x20\xb1\x72\x00\x00\x40' > /tmp/rm.bin
$MC -triple=rm -disassemble /tmp/rm.bin 2>&1 | head -20
