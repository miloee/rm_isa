#!/usr/bin/env python3
"""按函数统计 Dhrystone 的条件分支/跳转条数（静态），RM vs RV64GC。"""
import re
import subprocess

BIN = "/home/milo/rvv-alt/llvm-official/build-official/bin/llc"
IRS = ["RM-Compiler/build/dhry_pack_1.ll", "RM-Compiler/build/dhry_pack_2.ll"]
RM_COND = {"beq", "bne", "blt", "bge", "bltu", "bgeu"}
RV_COND = {"beq", "bne", "blt", "bge", "bltu", "bgeu", "beqz", "bnez",
           "blez", "bgez", "bltz", "bgtz"}


def asm(ir, triple, extra):
    return subprocess.run([BIN, "-mtriple=" + triple, "-O2", *extra, ir, "-o", "-"],
                          capture_output=True, text=True, check=True).stdout


def stat(text, cond):
    out = {}
    name = None
    c = j = 0
    for line in text.splitlines():
        m = re.match(r"^([A-Za-z_][A-Za-z0-9_$]*):", line)
        if m:
            name = m.group(1)
            c = j = 0
        elif line.startswith("\t") and name:
            mn = line.split()[0]
            if mn in cond:
                c += 1
            elif mn in ("j", "jal", "bral", "b", "jalr", "ret"):
                j += 1
        elif line.startswith(".Lfunc_end") and name:
            out[name] = (c, j)
            name = None
    return out


rm = {}
rv = {}
for ir in IRS:
    rm.update(stat(asm(ir, "rm", []), RM_COND))
    rv.update(stat(asm(ir, "riscv64", ["-mattr=+m,+a,+f,+d,+c", "-code-model=medium"]), RV_COND))

print("%-28s %10s %10s   %8s %8s" % ("function", "rm cond/jmp", "rv cond/jmp", "dcond", "djmp"))
keys = [k for k in rm if k in rv]
keys.sort(key=lambda k: -((rm[k][0] - rv[k][0]) + (rm[k][1] - rv[k][1])))
for k in keys[:12]:
    print("%-28s %5d/%-4d %5d/%-4d   %+8d %+8d" % (k, rm[k][0], rm[k][1], rv[k][0], rv[k][1],
                                                   rm[k][0] - rv[k][0], rm[k][1] - rv[k][1]))
print("%-28s %5d/%-4d %5d/%-4d   %+8d %+8d" % ("TOTAL",
      sum(v[0] for v in rm.values()), sum(v[1] for v in rm.values()),
      sum(v[0] for v in rv.values()), sum(v[1] for v in rv.values()),
      sum(v[0] for v in rm.values()) - sum(v[0] for v in rv.values()),
      sum(v[1] for v in rm.values()) - sum(v[1] for v in rv.values())))
