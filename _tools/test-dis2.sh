#!/bin/bash
MC=/home/milo/rvv-alt/llvm-project/build-rm/bin/llvm-mc
echo '0x00 0x80 0x92 0x20' > /tmp/rm_hex.txt
$MC -triple=rm -disassemble /tmp/rm_hex.txt 2>&1 | head -10
echo '--- word form ---'
echo '0x20928000' > /tmp/rm_hex2.txt
$MC -triple=rm -disassemble /tmp/rm_hex2.txt 2>&1 | head -5
