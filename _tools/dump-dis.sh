#!/bin/bash
cd /home/milo/rvv-alt/llvm-project/llvm/lib/Target/RISCV
grep -rn 'DecoderMethod' *.td | head -10
echo '=== RisCV RegisterClass decoder ==='
grep -n 'class RISCVReg\|def GPR : RegisterClass' -A6 RISCVRegisterInfo.td | head -20
echo '=== how RISCVDisassembler decodes ==='
grep -n 'DecodeGPRRegisterClass\|DecodeSImm\|decodeInstruction' Disassembler/RISCVDisassembler.cpp | head -10
echo '=== CMake ==='
cat Disassembler/CMakeLists.txt
