#!/bin/bash
cd /mnt/d/dsh_workspace
B=/home/milo/rvv-alt/llvm-official/build-official/bin
# 检查 PEI 之后是否还有 FrameIndex：用 -print-after=prologepilog 看不到，改看 asm
# 关键：epilogue 里 ld r11,32(r18) 的 32 是从 MFI 算出来的，应该在 PEI 里已消解
# 但我们的 pass 看到的是 MO_FrameIndex -> 说明 pass 在 PEI 之前？不对，addPreEmitPass 在后
# 实际上 epilogue 是 emitEpilogue 里 BuildMI 出来的 .addImm(Off)，所以是 Imm
# 那我们看到的 "%2147473649" 是什么？
echo "=== 2147473649 = 0x7FFFF801"
python3 -c "print(hex(2147473649))"
echo "=== 检查 LD 的操作数形态（在 pass 里 dump）"