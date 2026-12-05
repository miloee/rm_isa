#!/usr/bin/env python3
"""Instruction-mix histogram of an RM rmsim --trace log (asm column)."""
import re
import sys
from collections import Counter

pat = re.compile(r"step \d+ pc=0x[0-9a-f]+ w=0x[0-9a-f]+ (\S+)\s+(.*?)\s+r16=")
full = Counter()
opc = Counter()
total = 0
with open(sys.argv[1], errors="ignore") as f:
    for line in f:
        m = pat.search(line)
        if not m:
            continue
        total += 1
        op = m.group(1)
        rest = m.group(2)
        # normalize register numbers to r# so identical shapes group together
        norm = re.sub(r"\br\d+\b", "r#", op + " " + rest)
        norm = re.sub(r"\bf\d+\b", "f#", norm)
        full[norm] += 1
        opc[op] += 1
print("TOTAL", total)
print("--- opcode mix (top 25)")
for k, v in opc.most_common(25):
    print("%-10s %9d %5.1f%%" % (k, v, 100.0 * v / total))
print("--- sequences (normalized asm, top 25)")
for k, v in full.most_common(25):
    print("%-52s %9d %5.1f%%" % (k[:52], v, 100.0 * v / total))
