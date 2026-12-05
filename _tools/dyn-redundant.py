#!/usr/bin/env python3
"""Count specific redundant-instruction patterns in an RM trace log."""
import re
import sys
from collections import Counter

pat = re.compile(r"step \d+ pc=0x([0-9a-f]+) w=0x[0-9a-f]+ (\S+)\s+(.*?)\s+r16=")
pats = {
    "addiw_rr_0": re.compile(r"addiw r(\d+), r\1, 0$"),
    "addi_r63_0": re.compile(r"addi r\d+, r63, 0$"),
    "mv": re.compile(r"mv r\d+, r\d+$"),
    "slli32": re.compile(r"slli r\d+, r\d+, 32$"),
    "srli32": re.compile(r"srli r\d+, r\d+, 32$"),
    "addiw_rr_imm": re.compile(r"addiw r(\d+), r\1, -?\d+$"),
    "zextb": re.compile(r"zext\.b r\d+, r\d+$"),
    "sexth": re.compile(r"sext\.h r\d+, r\d+$"),
    "sextb": re.compile(r"sext\.b r\d+, r\d+$"),
    "zz_shl": None,
}
counts = Counter()
total = 0
seq = Counter()
prev = None
with open(sys.argv[1], errors="ignore") as f:
    for line in f:
        m = pat.search(line)
        if not m:
            continue
        total += 1
        dis = (m.group(2) + " " + m.group(3)).strip()
        for k, r in pats.items():
            if r is not None and r.match(dis):
                counts[k] += 1
        if prev:
            seq[prev[0] + " -> " + m.group(2)] += 1
        prev = (m.group(2), dis)
print("TOTAL", total)
for k in pats:
    if counts[k]:
        print("%-14s %9d %5.1f%%" % (k, counts[k], 100.0 * counts[k] / total))
print("--- top adjacent pairs (first insn -> second)")
for k, v in seq.most_common(18):
    print("%-28s %9d" % (k, v))
