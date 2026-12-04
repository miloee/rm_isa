#!/usr/bin/env python3
import re
import subprocess
import sys
from collections import Counter

elf, log = sys.argv[1], sys.argv[2]
out = subprocess.run(["/home/milo/rvv-alt/llvm-official/build-official/bin/llvm-readobj",
                      "--symbols", elf], capture_output=True, text=True).stdout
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
c = Counter()
pat = re.compile(r"core\s+\d+:\s+\d+\s+0x([0-9a-f]+)")
with open(log, errors="ignore") as f:
    for line in f:
        m = pat.search(line)
        if not m:
            continue
        pc = int(m.group(1), 16)
        if pc < 0x80000000:
            continue
        n = "?"
        for lo, hi, nm in syms:
            if lo <= pc < hi:
                n = nm
                break
        c[n] += 1
for k, v in c.most_common(10):
    print("%-24s %8d" % (k, v))
print("TOTAL", sum(c.values()))
