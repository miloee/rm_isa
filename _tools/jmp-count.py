#!/usr/bin/env python3
"""统计每个函数里的无条件跳转（jal r0）/ 条件跳转 / 调用，RM vs RV。"""
import re
import subprocess

BIN = "/home/milo/rvv-alt/llvm-official/build-official/bin/llc"
IRS = ["RM-Compiler/build/dhry_pack_1.ll", "RM-Compiler/build/dhry_pack_2.ll"]
RM_COND = {"beq", "bne", "blt", "bge", "bltu", "bgeu"}


def asm(ir, triple, extra):
    return subprocess.run([BIN, "-mtriple=" + triple, "-O2", *extra, ir, "-o", "-"],
                          capture_output=True, text=True, check=True).stdout


def stat(text):
    out = {}
    name = None
    c = j = call = 0
    for line in text.splitlines():
        m = re.match(r"^([A-Za-z_][A-Za-z0-9_$]*):", line)
        if m:
            name = m.group(1)
            c = j = call = 0
        elif line.startswith("\t") and name:
            parts = line.split()
            mn = parts[0]
            if mn in RM_COND:
                c += 1
            elif mn in ("jal", "j", "jalr"):
                if len(parts) > 1 and (parts[1] in ("r0", "zero", "x0")):
                    j += 1
                else:
                    call += 1
        elif line.startswith(".Lfunc_end") and name:
            out[name] = (c, j, call)
            name = None
    return out


rm, rv = {}, {}
for ir in IRS:
    rm.update(stat(asm(ir, "rm", [])))
    rv.update(stat(asm(ir, "riscv64", ["-mattr=+m,+a,+f,+d,+c", "-code-model=medium"])))
print("%-26s %12s %12s" % ("function", "rm c/j/call", "rv c/j/call"))
for k in sorted(rm, key=lambda k: -(rm[k][1] - rv.get(k, (0, 0, 0))[1]))[:10]:
    a = rm[k]; b = rv.get(k, (0, 0, 0))
    print("%-26s %4d/%3d/%-4d %4d/%3d/%-4d   djmp=%+d" % (k, a[0], a[1], a[2], b[0], b[1], b[2], a[1]-b[1]))
print("%-26s %4d/%3d/%-4d %4d/%3d/%-4d" % ("TOTAL",
      sum(v[0] for v in rm.values()), sum(v[1] for v in rm.values()), sum(v[2] for v in rm.values()),
      sum(v[0] for v in rv.values()), sum(v[1] for v in rv.values()), sum(v[2] for v in rv.values())))
