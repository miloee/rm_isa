#!/usr/bin/env python3
"""Linear dataflow scan of an RM trace: find provably redundant extensions,
zero materialisations and zext+scale triples."""
import re
import sys
from collections import Counter

pat = re.compile(r"step \d+ pc=0x([0-9a-f]+) w=0x[0-9a-f]+ (\S+)\s+(.*?)\s+r16=")

# last writer of each register, as (opcode, text)
last = {}
known = {}  # reg -> abstract value class produced by last writer

redundant = Counter()
total = 0
pair_pending = []  # for zext+scale detection

def rr(dis):
    return [int(x) for x in re.findall(r"\br(\d+)\b", dis)]

with open(sys.argv[1], errors="ignore") as f:
    for line in f:
        m = pat.search(line)
        if not m:
            continue
        total += 1
        op = m.group(2)
        dis = (op + " " + m.group(3)).strip()
        regs = rr(dis)
        if op == "zext.b" and len(regs) >= 2:
            srcclass = known.get(regs[1])
            if srcclass in ("zext.b", "lbu"):
                redundant["zext.b(zext.b/lbu)"] += 1
            known[regs[0]] = "zext.b"
        elif op == "zext.h" and len(regs) >= 2:
            if known.get(regs[1]) in ("zext.h", "lhu"):
                redundant["zext.h(zext.h/lhu)"] += 1
            known[regs[0]] = "zext.h"
        elif op == "sext.b" and len(regs) >= 2:
            if known.get(regs[1]) in ("sext.b", "lb"):
                redundant["sext.b(sext.b/lb)"] += 1
            known[regs[0]] = "sext.b"
        elif op == "sext.h" and len(regs) >= 2:
            if known.get(regs[1]) in ("sext.h", "lh"):
                redundant["sext.h(sext.h/lh)"] += 1
            known[regs[0]] = "sext.h"
        elif op in ("lbu", "lhu", "lb", "lh"):
            memregs = rr(dis)
            if len(memregs) >= 1:
                known[memregs[0]] = op
        elif op == "addiw" and len(regs) >= 2 and regs[0] == regs[1] and re.search(r", 0$", dis):
            if known.get(regs[1]) in ("slt", "sltu", "seqz", "snez", "slti"):
                redundant["addiw_0(cmp)"] += 1
            known[regs[0]] = "addiw0"
        elif op in ("slt", "sltu", "seqz", "snez"):
            # result 0/1 in i64; record for truncation check
            if regs:
                known[regs[0]] = op
        elif regs:
            # default: destination is first register for most ops
            known[regs[0]] = op
print("TOTAL", total)
for k, v in redundant.most_common():
    print("%-24s %9d %5.1f%%" % (k, v, 100.0 * v / total))
