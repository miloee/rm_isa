#!/usr/bin/env python3
"""按函数比较 RM 与 RV64GC 的静态指令数（同一份 IR、同一 -O2）。"""
import re
import sys
import subprocess

BIN = "/home/milo/rvv-alt/llvm-official/build-official/bin/llc"


def asm(ir, triple, extra):
    cmd = [BIN, "-mtriple=" + triple, "-O2", *extra, ir, "-o", "-"]
    return subprocess.run(cmd, capture_output=True, text=True, check=True).stdout


def counts(text):
    out = {}
    name = None
    buf = 0
    for line in text.splitlines():
        m = re.match(r"^([A-Za-z_][A-Za-z0-9_$]*):", line)
        if m:
            name = m.group(1)
            buf = 0
        elif line.startswith("\t") and name:
            mn = line.split()[0]
            if not mn.startswith("."):
                buf += 1
        elif line.startswith(".Lfunc_end") and name:
            out[name] = buf
            name = None
    return out


def main(paths):
    rm_all, rv_all = {}, {}
    for p in paths:
        rm_all.update(counts(asm(p, "rm", [])))
        rv_all.update(counts(asm(p, "riscv64", ["-mattr=+m,+a,+f,+d,+c",
                                                "-code-model=medium"])))
    rows = [(k, rm_all[k], rv_all.get(k, 0)) for k in rm_all if k in rv_all]
    rows.sort(key=lambda t: -(t[1] - t[2]))
    print("%-30s %6s %6s %8s" % ("function", "rm", "rv64gc", "delta"))
    for k, a, b in rows[:18]:
        print("%-30s %6d %6d %+8d" % (k, a, b, a - b))
    print("%-30s %6d %6d %+8d" % ("TOTAL",
                                  sum(a for _, a, _ in rows),
                                  sum(b for _, _, b in rows),
                                  sum(a - b for _, a, b in rows)))


if __name__ == "__main__":
    main(sys.argv[1:])
