#!/bin/bash
# 快速迭代：只把工作区的 RM target 源同步进已构建的 LLVM 树并重编 llc。
# 用于改一个 .cpp 后立刻量指令数（完整重装/重配走 _tools/build-toolchain.sh）。
set -euo pipefail
D=/home/milo/rvv-alt/llvm-official/llvm-project-23.1.7.src/llvm/lib/Target/RM
W=/mnt/d/dsh_workspace/llvm-target/RM-mc
B=/home/milo/rvv-alt/llvm-official/build-official
cp "$W"/CodeGen/*.cpp "$W"/CodeGen/*.h "$D"/CodeGen/ 2>/dev/null || true
cp "$W"/CodeGen/CMakeLists.txt "$D"/CodeGen/CMakeLists.txt
mkdir -p "$D"/MCTargetDesc "$D"/AsmParser "$D"/TargetInfo "$D"/Disassembler
cp "$W"/MCTargetDesc/* "$D"/MCTargetDesc/
cp "$W"/AsmParser/* "$D"/AsmParser/
cp "$W"/TargetInfo/* "$D"/TargetInfo/
cp "$W"/Disassembler/* "$D"/Disassembler/ 2>/dev/null || true
cp "$W"/*.td "$D"/
cp "$W"/CMakeLists.txt "$D"/CMakeLists.txt
cp "$W"/RMCommon.cpp "$D"/RMCommon.cpp 2>/dev/null || true
cp "$W"/CodeGen/RMAsmPrinter.cpp "$D"/RMAsmPrinter.cpp
cp "$W"/CodeGen/RMAsmPrinter.h "$D"/RMAsmPrinter.h
rm -f "$D"/CodeGen/RMAsmPrinter.cpp "$D"/CodeGen/RMAsmPrinter.h
cmake --build "$B" -j"$(nproc)" --target llc > /tmp/fast-llc.log 2>&1 || { echo "BUILD FAILED"; grep -E "error|Error" /tmp/fast-llc.log | head -20; exit 1; }
echo "FAST BUILD OK -> $B/bin/llc"
