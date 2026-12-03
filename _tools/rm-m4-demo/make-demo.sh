#!/bin/bash
# Build a minimal RM static ELF executable with the M4 toolchain.  This is the
# artifact used for spike-rm acceptance (loads EM_RM ELF directly).
#
#   bash _tools/rm-m4-demo/make-demo.sh [bindir]
#
# Output: _tools/rm-m4-demo/out/{demo.s,demo.o,demo.elf,readobj.txt,objdump.txt}
# The program loads 40 from .data, adds 2 -> 42 in r21 (exit code) and stores a
# couple of bytes at _out; end with ecall (halt).
set -e
BIN=${1:-/home/milo/rvv-alt/llvm-project/build-rm/bin}
HERE=$(cd "$(dirname "$0")" && pwd)
OUT=$HERE/out
mkdir -p "$OUT"

cat > "$OUT/demo.s" <<'EOF'
    .section .data
    .globl msg
msg:
    .asciz "RM M4"
    .globl _value
_value:
    .word 40
    .globl _out
_out:
    .zero 8
    .globl _stack_top
_stack_top:
    .zero 16

    .text
    .globl _start
_start:
    la sp, _stack_top
    la r5, _value
    lw r6, 0(r5)            # 40
    addi r6, r6, 2          # 42
    la r7, _out
    sb r6, 0(r7)
    la r8, msg
    lbu r9, 0(r8)           # 'R'
    sb r9, 1(r7)
    addi r21, r6, 0         # exit code = 42
    ecall
EOF

"$BIN/llvm-mc" -triple=rm -filetype=obj -o "$OUT/demo.o" "$OUT/demo.s"
"$BIN/ld.lld" -m elf64rm -o "$OUT/demo.elf" "$OUT/demo.o"
"$BIN/llvm-readobj" --file-header --program-headers --sections --symbols \
    --relocations "$OUT/demo.elf" > "$OUT/readobj.txt"
"$BIN/llvm-objdump" -d "$OUT/demo.elf" > "$OUT/objdump.txt"
echo "== ELF header =="
sed -n '1,20p' "$OUT/readobj.txt"
echo "== program headers =="
grep -E 'Type: PT_|VirtualAddress|MemSize|PF_' "$OUT/readobj.txt" | head -20
echo "== disassembly =="
sed -n '1,30p' "$OUT/objdump.txt"
echo "== artifacts =="
ls -l "$OUT/demo.elf" "$OUT/readobj.txt" "$OUT/objdump.txt"
