#!/bin/bash
# RM M4 acceptance: link static ELF executables with the freshly built ld.lld.
#
#   llvm-mc / llc  -> RM ELF objects (e_machine = EM_RM) -> ld.lld -> prog.elf
#
# Verified:
#   * e_machine = EM_RM (0xCD52), e_flags = 0x301, ELF64 little-endian, ET_EXEC, entry = _start
#   * executable PT_LOAD program headers cover the entry point
#   * no .rela.* sections remain (all relocations resolved)
#   * the linker patched every auipc + addi (PC-relative, 8 bytes) address
#     materialisation; decoded addresses equal the symbol table values
#   * llc-generated object code (helper from IR) links and is called
#   * (best effort) the linked program runs on RM-Tools/sim/rmsim through a
#     flat image, printing "OK"
#
# Usage: bash _tools/check-link-v13.sh [bindir]
# Exit status: 0 iff every check passed.
set -u
BIN=${1:-/home/milo/rvv-alt/llvm-official/build-official/bin}
LLC=$BIN/llc
MC=$BIN/llvm-mc
LD=$BIN/ld.lld
READOBJ=$BIN/llvm-readobj
OBJCOPY=$BIN/llvm-objcopy
RMSIM=/mnt/d/dsh_workspace/RM-Tools/sim/rmsim
HERE=$(cd "$(dirname "$0")" && pwd)
CHECKER=$HERE/check-linked-elf.py

WORK=$(mktemp -d /tmp/rm-m4-link.XXXXXX)
trap 'rm -rf "$WORK"' EXIT
fail=0
bad() { echo "FAIL: $*"; fail=1; }
note() { echo "== $* "; }

for t in "$LLC" "$MC" "$LD" "$READOBJ" "$OBJCOPY"; do
  [ -x "$t" ] || { echo "missing tool: $t"; exit 2; }
done

cat > "$WORK/main.s" <<'EOF'
    .section .data
    .globl _out
_out:
    .zero 8
    .globl _value
_value:
    .word 7
    .globl _stack_top
_stack_top:
    .zero 16

    .text
    .globl _start
_start:
    la sp, _stack_top
    call helper               # llc-generated object code (linked + called)
    la r5, _out
    la r7, _value
    lw r8, 0(r7)              # 7
    addi r6, r8, 72           # 79 'O'
    sb r6, 0(r5)
    addi r6, r8, 68           # 75 'K'
    sb r6, 1(r5)
    li r21, 0
    ecall
EOF

cat > "$WORK/helper.ll" <<'EOF'
@value = global i32 41
@result = global i32 0

; void return: the M4 check only relies on llc object code + symbol
; resolution, not on the (still incomplete) return-value ABI.
define void @helper() {
entry:
  %v = load i32, ptr @value
  %r = add i32 %v, 1
  store i32 %r, ptr @result
  ret void
}
EOF

note "assemble _start (llvm-mc) and compile helper (llc)"
"$MC" -triple=rm -filetype=obj -o "$WORK/main.o" "$WORK/main.s" || bad "llvm-mc failed"
"$LLC" -mtriple=rm -filetype=obj -o "$WORK/helper.o" "$WORK/helper.ll" || bad "llc failed"

note "link with ld.lld -m elf64rm and without -m (EM_RM inferred)"
"$LD" -m elf64rm -o "$WORK/prog-elf64rm.elf" "$WORK/main.o" "$WORK/helper.o" \
  || bad "ld.lld -m elf64rm failed"
"$LD" -o "$WORK/prog.elf" "$WORK/main.o" "$WORK/helper.o" \
  || bad "ld.lld (inferred) failed"
[ "$fail" -eq 0 ] || exit 1

note "llvm-readobj --file-header --program-headers"
"$READOBJ" --file-header --program-headers "$WORK/prog.elf" | head -70

note "llvm-objdump -d (first instructions)"
"$OBJCOPY" -O binary --only-section=.text "$WORK/prog.elf" "$WORK/text.bin" \
  || bad "objcopy .text failed"
"$READOBJ" --file-header --program-headers --sections --symbols "$WORK/prog.elf" \
  > "$WORK/readobj.txt" || bad "readobj failed"
"$BIN/llvm-objdump" -d --no-show-raw-insn "$WORK/prog.elf" 2>/dev/null | sed -n '1,25p'

note "verify linked ELF structure and patched addresses"
INFO=$(python3 "$CHECKER" "$WORK/readobj.txt" "$WORK/text.bin")
RC=$?
echo "$INFO"
[ "$RC" -eq 0 ] || fail=1
LOWEST=$(echo "$INFO" | awk '$1=="LOWEST"{print $2}')
ENTRY=$(echo "$INFO" | awk '$1=="ENTRY"{print $2}')
OUTADDR=$(echo "$INFO" | awk '$1=="OUTADDR"{print $2}')

note "run linked program on rmsim (flat image)"
if [ -x "$RMSIM" ] && [ "$fail" -eq 0 ]; then
  "$OBJCOPY" -O binary "$WORK/prog.elf" "$WORK/prog.bin" \
    || bad "objcopy -O binary failed"
  LOW=$((LOWEST))
  dd if=/dev/zero bs=1 count="$LOW" status=none > "$WORK/img.bin"
  cat "$WORK/prog.bin" >> "$WORK/img.bin"
  RUNOUT=$("$RMSIM" --image "$WORK/img.bin" --entry "$ENTRY" \
                     --out-addr "$OUTADDR" --max-steps 100000 2>&1)
  echo "rmsim output: [$RUNOUT]"
  if [ "$RUNOUT" = "OK" ]; then
    echo "PASS: linked executable ran on rmsim and printed OK"
  else
    bad "rmsim output is not OK (got [$RUNOUT])"
  fi
else
  echo "SKIP: $RMSIM not executable (ELF execution proof is best-effort)"
fi

if [ "$fail" -ne 0 ]; then
  echo "RM M4 LINK CHECKS FAILED"
  exit 1
fi
echo "ALL RM M4 LINK CHECKS PASS"