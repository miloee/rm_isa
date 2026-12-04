#!/usr/bin/env python3
# simulate the fixed W-suffix instruction semantics at ISA level:
#   sllw / srlw / sraw / addw / subw / divuw / remuw / fcvt.wu.s / fcvt.wu.d
# For each case the .s writes the instruction result into a distinct register;
# the script runs BOTH simulators (rmsim and spike-rm), compares each register
# against the value required by RM-ISA-Manual section 2.4 rule 3
# ("w-suffix results are sign-extended from 32 bits"), and checks the two
# simulators produce bit-identical register dumps.
#
# usage: python3 _tools/sim-wop-check.py [ROOT(default /mnt/d/dsh_workspace)]
import os
import re
import struct
import subprocess
import sys

ROOT = sys.argv[1] if len(sys.argv) > 1 else "/mnt/d/dsh_workspace"
BIN = "/home/milo/rvv-alt/llvm-official/build-official/bin"
MC = BIN + "/llvm-mc"
LLD = BIN + "/ld.lld"
SPIKE = "/home/milo/rvv-alt/riscv-isa-sim/riscv-isa-sim/build/rm-spike"
RMSIM = ROOT + "/RM-Tools/sim/rmsim"
OUT = "/tmp/rmsim-wop"

M64 = (1 << 64) - 1


def sx32(x):
    """sign-extend the low 32 bits to 64 bits, returned as unsigned 64-bit"""
    x &= 0xFFFFFFFF
    return (x | 0xFFFFFFFF00000000) & M64 if x & 0x80000000 else x


def s32(x):
    x &= 0xFFFFFFFF
    return x - (1 << 32) if x & 0x80000000 else x


def s64(x):
    x &= M64
    return x - (1 << 64) if x & (1 << 63) else x


# ---- integer W-form cases: (name, insn, a, b) --------------------------------
INT_CASES = [
    # srlw: 32-bit logical shift right of the low word, result sign-extended
    ("srlw_ff_sh0",   "srlw",  0xFFFFFFFF, 0),          # 0xffffffff -> -1
    ("srlw_80_sh1",   "srlw",  0x80000000, 1),          # 0x40000000
    ("srlw_ff_sh4",   "srlw",  0xFFFFFFFF, 4),          # 0x0fffffff
    ("srlw_80_sh31",  "srlw",  0x80000001, 31),         # 1
    ("srlw_80_sh32",  "srlw",  0x80000000, 32),         # shamt&31 == 0 -> 0x80000000 -> sext (KEY)
    ("srlw_fe_sh33",  "srlw",  0xFFFFFFFE, 33),         # shamt 1 -> 0x7fffffff
    # sllw: 32-bit shift left, result sign-extended
    ("sllw_40_sh1",   "sllw",  0x40000000, 1),          # 0x80000000 -> sext (KEY)
    ("sllw_80_sh1",   "sllw",  0x80000001, 1),          # 2
    # sraw: arithmetic shift of the low word
    ("sraw_80_sh1",   "sraw",  0x80000000, 1),          # 0xc0000000 -> sext (KEY)
    ("sraw_80_sh4",   "sraw",  0x80000001, 4),          # 0xf8000000 -> sext
    # addw / subw control cases
    ("addw_ff_2",     "addw",  0xFFFFFFFF, 2),          # 1
    ("subw_0_1",      "subw",  0, 1),                   # -1
    # divuw: quotient of the low words, result sign-extended
    ("divuw_ff_2",    "divuw", 0xFFFFFFFF, 2),          # 0x7fffffff
    ("divuw_80_1",    "divuw", 0x80000000, 1),          # 0x80000000 -> sext (KEY)
    ("divuw_7_2",     "divuw", 7, 2),                   # 3
    ("divuw_80_ffff", "divuw", 0x80000000, 0xFFFFFFFF), # 0
    ("divuw_ff_0",    "divuw", 0xFFFFFFFF, 0),          # 0xffffffff -> sext (KEY, div-by-zero)
    ("divuw_80_2",    "divuw", 0x80000001, 2),          # 0x40000000
    # remuw: remainder of the low words, result sign-extended
    ("remuw_80_3",    "remuw", 0x80000000, 3),          # 2
    ("remuw_ff_64k",  "remuw", 0xFFFFFFFF, 0x10000),    # 0xffff
    ("remuw_80000005_80000000", "remuw", 0x80000005, 0x80000000),  # 5
    ("remuw_80000005_0", "remuw", 0x80000005, 0),       # dividend -> sext (KEY, div-by-zero)
    ("remuw_fffffffd_ffffffff", "remuw", 0xFFFFFFFD, 0xFFFFFFFF),  # 0xfffffffd -> sext (KEY)
    ("remuw_1000_7",  "remuw", 0x1000, 7),              # 5
]


def int_expected(insn, a, b):
    ua, ub = a & 0xFFFFFFFF, b & 0xFFFFFFFF
    if insn == "srlw":
        return sx32(ua >> (b & 31))
    if insn == "sllw":
        return sx32((ua << (b & 31)) & 0xFFFFFFFF)
    if insn == "sraw":
        return sx32(s32(ua) >> (b & 31))
    if insn == "addw":
        return sx32((ua + ub) & 0xFFFFFFFF)
    if insn == "subw":
        return sx32((ua - ub) & 0xFFFFFFFF)
    if insn == "divuw":
        return sx32(0xFFFFFFFF if ub == 0 else ua // ub)
    if insn == "remuw":
        return sx32(ua if ub == 0 else ua % ub)
    raise AssertionError(insn)


# ---- fcvt.wu cases: (name, fmt, python float) --------------------------------
FCVT_CASES = [
    ("fcvt_wu_s_0",      "s", 0.0),
    ("fcvt_wu_s_1p5",    "s", 1.5),
    ("fcvt_wu_s_2p31",   "s", 2147483648.0),      # 0x80000000 -> sext (KEY)
    ("fcvt_wu_s_3e9",    "s", 3000000000.0),      # 0xb2d05e00 -> sext (KEY)
    ("fcvt_wu_s_2p32m256", "s", 4294967040.0),    # 0xffffff00 -> sext (KEY)
    ("fcvt_wu_s_2p32",   "s", 4294967296.0),      # saturate 0xffffffff -> sext
    ("fcvt_wu_s_neg",    "s", -1.5),              # saturate 0
    ("fcvt_wu_s_nan",    "s", float("nan")),      # 0xffffffff -> sext
    ("fcvt_wu_d_2p31",   "d", 2147483648.0),      # KEY
    ("fcvt_wu_d_2p32m1", "d", 4294967295.0),      # 0xffffffff -> sext (KEY)
    ("fcvt_wu_d_2p32",   "d", 4294967296.0),      # saturate
    ("fcvt_wu_d_1e10",   "d", 1e10),              # saturate
    ("fcvt_wu_d_123p9",  "d", 123.9),             # 123
]


def fcvt_expected(x):
    if x != x:  # NaN
        return sx32(0xFFFFFFFF)
    if x <= 0.0:
        return sx32(0)
    if x >= 4294967296.0:
        return sx32(0xFFFFFFFF)
    return sx32(int(x))  # truncation toward zero; int() == trunc here


def build_program():
    lines = []
    lines.append(".text")
    lines.append(".globl _start")
    lines.append("_start:")
    lines.append("  la    r2, _q")
    lines.append("  la    r3, _f32")
    lines.append("  la    r9, _f64")
    results = {}
    reg = 12  # r12.. result registers; f10/r10, r11 scratch, r2/r3/r9 bases
    qoff = 0
    for name, insn, a, b in INT_CASES:
        lines.append("  ld    r10, %d(r2)" % qoff)
        lines.append("  ld    r11, %d(r2)" % (qoff + 8))
        lines.append("  %-6s r%d, r10, r11" % (insn, reg))
        results["r%d" % reg] = (name, int_expected(insn, a, b))
        reg += 1
        if reg == 21:  # r21 is the ecall exit code, keep it free
            reg = 22
        qoff += 16
    f32vals = []
    f64vals = []
    woff = 0
    for name, fmt, x in FCVT_CASES:
        if fmt == "s":
            bits = struct.unpack("<I", struct.pack("<f", x))[0]
            lines.append("  lw    f10, %d(r3)" % woff)
            f32vals.append(bits)
            woff += 4
        else:
            bits = struct.unpack("<Q", struct.pack("<d", x))[0]
            lines.append("  fld   f10, %d(r9)" % (len(f64vals) * 8))
            f64vals.append(bits)
        lines.append("  fcvt.wu.%s r%d, f10" % (fmt, reg))
        results["r%d" % reg] = (name, fcvt_expected(x))
        reg += 1
        if reg == 21:
            reg = 22
    lines.append("  li    r21, 0")
    lines.append("  ecall")
    lines.append(".data")
    lines.append("  .balign 8")
    lines.append("_q:")
    for name, insn, a, b in INT_CASES:
        lines.append("  .dword 0x%x, 0x%x" % (a & M64, b & M64))
    lines.append("  .balign 8")
    lines.append("_f32:")
    for bits in f32vals:
        lines.append("  .word 0x%x" % bits)
    lines.append("  .balign 8")
    lines.append("_f64:")
    for bits in f64vals:
        lines.append("  .dword 0x%x" % bits)
    return "\n".join(lines) + "\n", results


def run(cmd):
    p = subprocess.run(cmd, capture_output=True, text=True, timeout=180)
    return p.returncode, p.stdout, p.stderr


def regs(out):
    d = {}
    for m in re.finditer(r"\br(\d+)=0x([0-9a-fA-F]+)", out):
        d["r" + m.group(1)] = int(m.group(2), 16)
    return d


def main():
    os.makedirs(OUT, exist_ok=True)
    for name, fmt, x in FCVT_CASES:
        if fmt == "s" and x == x and abs(x) != float("inf"):
            if struct.unpack("<f", struct.pack("<f", x))[0] != x:
                print("internal error: f32 case %s is not exactly representable" % name)
                return 1
    src, results = build_program()
    with open(OUT + "/wop.s", "w") as f:
        f.write(src)
    rc, out, err = run([MC, "-triple=rm", "-filetype=obj", OUT + "/wop.s", "-o", OUT + "/wop.o"])
    if rc != 0:
        print("llvm-mc FAILED:\n" + err)
        return 1
    rc, out, err = run([LLD, "-m", "elf64rm", "-e", "_start", "-o", OUT + "/wop.elf", OUT + "/wop.o"])
    if rc != 0:
        print("ld.lld FAILED:\n" + err)
        return 1
    fails = 0
    dumps = {}
    for label, exe in (("spike-rm", [SPIKE, OUT + "/wop.elf", "--dump-regs"]),
                       ("rmsim", [RMSIM, "--elf", OUT + "/wop.elf", "--dump-regs"])):
        rc, out, err = run(exe)
        d = regs(out + "\n" + err)  # both simulators print the dump on stderr
        dumps[label] = d
        if not d:
            print("%s: no register dump (rc=%d)\n%s" % (label, rc, err[:500]))
            fails += 1
            continue
        for r, (name, want) in sorted(results.items(), key=lambda kv: int(kv[0][1:])):
            got = d.get(r, 0)
            if got != want:
                print("FAIL %-5s %-24s %s got=0x%016x want=0x%016x" % (label, name, r, got, want))
                fails += 1
        print("%s: %d/%d register results match manual semantics"
              % (label, len(results) - sum(1 for r in results
                 if d.get(r, 0) != results[r][1]), len(results)))
    if "spike-rm" in dumps and "rmsim" in dumps:
        if dumps["spike-rm"] != dumps["rmsim"]:
            a, b = dumps["spike-rm"], dumps["rmsim"]
            for r in sorted(set(a) | set(b), key=lambda k: int(k[1:])):
                if a.get(r) != b.get(r):
                    print("SIM DIFF %s spike=0x%x rmsim=0x%x"
                          % (r, a.get(r, 0), b.get(r, 0)))
                    fails += 1
        else:
            print("spike-rm and rmsim dumps are bit-identical (%d non-zero registers)"
                  % len(dumps["spike-rm"]))
    print("==== sim W-op check: cases=%d FAIL=%d ====" % (len(results), fails))
    return 0 if fails == 0 else 1


if __name__ == "__main__":
    sys.exit(main())
