#!/bin/bash
cd /mnt/d/dsh_workspace
SRC=benchmarks/scimark2/src/c
PORT=benchmarks/scimark2/port_rm
STUBS=benchmarks/stubs
gcc -O2 -w -ffreestanding -isystem $STUBS -I$SRC -I$PORT -c $SRC/FFT.c -o /tmp/fft_gcc2.o 2>&1|head -2
objdump -d /tmp/fft_gcc2.o 2>/dev/null | grep -cE "vfmadd|fmadd"
echo "---"
objdump -d /tmp/fft_gcc2.o 2>/dev/null | grep -E "mulsd|addsd" | head -3