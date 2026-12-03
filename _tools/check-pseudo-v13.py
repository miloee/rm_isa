#!/usr/bin/env python3
"""RM v1.3 pseudo-instruction / alias expansion test.

Each case is written as (source, canonical expansion).  Both are assembled with
llvm-mc -triple=rm and the emitted 32-bit words must be identical, i.e. the
Assembler expands the pseudo exactly as the encoding spec section 4 prescribes.

Usage (from WSL):
  python3 /mnt/d/dsh_workspace/_tools/check-pseudo-v13.py [llvm-mc]
"""
import os
import subprocess
import sys
import tempfile

MC = sys.argv[1] if len(sys.argv) > 1 else "/home/milo/rvv-alt/llvm-official/build-official/bin/llvm-mc"
TRIPLE = "rm"

CASES = [
    # branch pseudo: swap the two sources
    ("bgt r8, r9, +16", "blt r9, r8, 16"),
    ("ble r8, r9, +16", "bge r9, r8, 16"),
    ("bgtu r8, r9, +16", "bltu r9, r8, 16"),
    ("bleu r8, r9, +16", "bgeu r9, r8, 16"),
    # fp compare pseudo
    ("fgt.s r8, f9, f10", "flt.s r8, r10, r9"),
    ("fge.d r8, f9, f10", "fle.d r8, r10, r9"),
    ("fne.d r8, f9, f10", "feq.d r8, r9, r10\nxori r8, r8, 1"),
    # jump pseudo
    ("j +16", "jal r0, 16"),
    ("b +8", "jal r0, 8"),
    ("call +16", "jal r16, 16"),
    ("bl +8", "jal r16, 8"),
    ("jr r9", "jalr r0, r9, 0"),
    ("ret", "jalr r0, r16, 0"),
    ("nop", "addi r0, r0, 0"),
    # fp load/store aliases -> integer load/store
    ("fld f1, 8(r2)", "ld r1, 8(r2)"),
    ("fsd f1, 8(r2)", "sd r1, 8(r2)"),
    ("flw f3, -16(r4)", "lw r3, -16(r4)"),
    ("fsw f3, -16(r4)", "sw r3, -16(r4)"),
    ("flh f5, 4(r6)", "lh r5, 4(r6)"),
    ("fsh f5, 4(r6)", "sh r5, 4(r6)"),
    ("flb8 f7, 1(r8)", "lb r7, 1(r8)"),
    ("fsb8 f7, 1(r8)", "sb r7, 1(r8)"),
    # fmv alias -> mv (unified register file: bit pattern move)
    ("fmv.x.d r1, f2", "mv r1, r2"),
    ("fmv.d.x f1, r2", "mv r1, r2"),
    ("fmv.x.w r3, f4", "mv r3, r4"),
    ("fmv.w.x f3, r4", "mv r3, r4"),
    # li materialisation (lu12i + addi)
    # NOTE: r0 不是硬连线零寄存器（统一 64 寄存器模型），所以小常量也不能用
    # "addi rd, r0, imm" 捷径，必须 lu12i rd, 0 建立零基址。
    ("li r8, 5", "lu12i r8, 0\naddi r8, r8, 5"),
    ("li r8, -1024", "lu12i r8, 0\naddi r8, r8, -1024"),
    ("li r8, 0x10000", "lu12i r8, 16\naddi r8, r8, 0"),
    ("li r8, 0x1005", "lu12i r8, 1\naddi r8, r8, 5"),
    # ABI register names map onto the same encoding
    ("add a0, a1, ra", "add r21, r22, r16"),
]


def assemble(text, path):
    with open(path, "w", encoding="utf-8") as f:
        f.write(text + "\n")
    proc = subprocess.run(
        [MC, "-triple=" + TRIPLE, "-show-encoding", path],
        capture_output=True,
        text=True,
    )
    if proc.returncode != 0:
        return None, (proc.stderr.strip() or proc.stdout.strip())
    words = []
    marker = "# encoding: ["
    out = proc.stdout
    pos = 0
    while True:
        idx = out.find(marker, pos)
        if idx < 0:
            break
        start = idx + len(marker)
        end = out.find("]", start)
        w = 0
        for i, tok in enumerate(out[start:end].split(",")):
            w |= int(tok.strip(), 16) << (8 * i)
        words.append(w & 0xFFFFFFFF)
        pos = end
    if not words:
        return None, "no encoding in llvm-mc output: " + out.strip()[:200]
    return words, ""


def main():
    tmpdir = tempfile.mkdtemp(prefix="rm-v13-pseudo-")
    path = os.path.join(tmpdir, "p.s")
    failures = []
    for src, ref in CASES:
        got, err = assemble(src, path)
        if got is None:
            failures.append((src, ref, "assemble ERROR: " + err))
            continue
        want, err = assemble(ref, path)
        if want is None:
            failures.append((src, ref, "reference assemble ERROR: " + err))
            continue
        if got != want:
            failures.append((src, ref,
                             "got %s want %s" % ([hex(w) for w in got], [hex(w) for w in want])))
    print("pseudo/alias: %d/%d pass" % (len(CASES) - len(failures), len(CASES)))
    if failures:
        for src, ref, why in failures:
            print("  FAIL %-24s -> %-28s %s" % (src, ref.replace(chr(10), "; "), why))
        return 1
    return 0


if __name__ == "__main__":
    sys.exit(main())
