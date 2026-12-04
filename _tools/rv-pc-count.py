#!/usr/bin/env python3
"""统计 RV 日志里落在指定符号范围内的执行次数（用来核对 Dhrystone 实际跑了多少轮）。"""
import re
import subprocess
import sys

elf, sym, log = sys.argv[1], sys.argv[2], sys.argv[3]
out = subprocess.run(["/home/milo/rvv-alt/llvm-official/build-official/bin/llvm-readobj",
                      "--symbols", elf], capture_output=True, text=True).stdout
lo = hi = None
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
        if name == sym and value:
            lo, hi = value, value + size
        name = value = size = None
print("symbol range", hex(lo or 0), hex(hi or 0))
n = 0
pat = re.compile(r"core\s+\d+:\s+\d+\s+0x([0-9a-f]+)")
with open(log, errors="ignore") as f:
    for line in f:
        m = pat.search(line)
        if m:
            pc = int(m.group(1), 16)
            if lo is not None and lo <= pc < hi:
                n += 1
print("%s executed instructions: %d" % (sym, n))
