#!/bin/bash
grep -n 'write_zeros\|operator<<(char\|void write(char' /home/milo/rvv-alt/llvm-project/llvm/include/llvm/Support/raw_ostream.h | head -5
