#!/usr/bin/env python3
"""Classify zero-materialisation instructions in an RM rmsim --trace log."""
import re
import sys
from collections import Counter

pat = re.compile(r"step \d+ pc=0x([0-9a-f]+) w=0x[0-9a-f]+ (\S+)\s+(.*?)\s+r16=")
zero_re = re.compile(r"addi r(\d+), r63, 0$")
nxt = Counter()
total = 0
zeros = 0
pending = False
sites = Counter()
with open(sys.argv[1], errors="ignore") as f:
    for line in f:
        m = pat.search(line)
        if not m:
            continue
        total += 1
        dis = (m.group(2) + " " + m.group(3)).strip()
        if pending:
            nxt[m.group(2)] += 1
            pending = False
        zm = zero_re.match(dis)
        if zm:
            zeros += 1
            pending = True
            sites[(m.group(1))] += 1
print("TOTAL", total, "zero-materialisations", zeros, "(%.1f%%)" % (100.0*zeros/total))
print("--- what follows the zero materialisation")
for k, v in nxt.most_common(12):
    print("%-12s %9d %5.1f%%" % (k, v, 100.0*v/zeros))
print("--- top 10 PCs where it happens")
for k, v in sites.most_common(10):
    print("pc=0x%-10s %8d" % (k, v))
