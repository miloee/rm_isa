#!/usr/bin/env python3
"""Top executed PCs in an RM rmsim --trace log, with symbol and asm."""
import re
import subprocess
import sys
from collections import Counter

BIN = "/home/milo/rvv-alt/llvm-official/build-official/bin"


def symbols(elf):
    out = subprocess.run([BIN + "/llvm-readobj", "--symbols", elf],
                         capture_output=True, text=True).stdout
    syms = []
    name = value = size = None
    for line in out.splitlines():
        m = re.search(r"Name: (\S+)", line)
        if m:
            name = m.group(1)
        m = re.search(r"Value: (\S+)", line)
        if m:
            value = int(m.group(1), 16)
        m = re.search(r"Size: (\d+)", line)
        if m:
            size = int(m.group(1))
            if name and value is not None and size:
                syms.append((value, value + size, name))
            name = value = size = None
    syms.sort()
    return syms


def bucket(syms, pc):
    lo, hi = 0, len(syms)
    while lo < hi:
        mid = (lo + hi) // 2
        if syms[mid][1] <= pc:
            lo = mid + 1
        else:
            hi = mid
    if lo < len(syms) and syms[lo][0] <= pc < syms[lo][1]:
        return syms[lo][2]
    return "?"


pat = re.compile(r"step \d+ pc=0x([0-9a-f]+) w=0x[0-9a-f]+ (\S+)\s+(.*?)\s+r16=")
elf, log = sys.argv[1], sys.argv[2]
syms = symbols(elf)
c = Counter()
asm = {}
with open(log, errors="ignore") as f:
    for line in f:
        m = pat.search(line)
        if m:
            pc = int(m.group(1), 16)
            c[pc] += 1
            asm.setdefault(pc, (m.group(2) + " " + m.group(3)).strip())
total = sum(c.values())
print("TOTAL", total)
for pc, n in c.most_common(int(sys.argv[3]) if len(sys.argv) > 3 else 40):
    print("0x%06x %-22s %9d %5.1f%%  %s" % (pc, bucket(syms, pc), n,
                                             100.0 * n / total, asm.get(pc, "")))
