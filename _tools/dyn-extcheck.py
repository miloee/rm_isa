#!/usr/bin/env python3
"""Run an RM trace and report every zext.b execution whose input already had
nonzero high bits (i.e. the extension was NOT a no-op)."""
import re
import subprocess
import sys
from collections import Counter

BIN = "/home/milo/rvv-alt/llvm-official/build-official/bin"
pat = re.compile(r"step \d+ pc=0x([0-9a-f]+) w=0x[0-9a-f]+ (\S+)\s+(.*?)\s+r16=")
state = re.compile(r"(r\d+)=0x([0-9a-f]+)")
line_re = re.compile(r"step \d+ pc=0x([0-9a-f]+) w=0x[0-9a-f]+ (\S+)\s+(.*)\n?")

def symbols(elf):
    out = subprocess.run([BIN + "/llvm-readobj", "--symbols", elf], capture_output=True, text=True).stdout
    syms = []
    name = value = size = None
    for line in out.splitlines():
        m = re.search(r"Name: (\S+)", line)
        if m: name = m.group(1)
        m = re.search(r"Value: (\S+)", line)
        if m: value = int(m.group(1), 16)
        m = re.search(r"Size: (\d+)", line)
        if m:
            size = int(m.group(1))
            if name and value is not None and size: syms.append((value, value+size, name))
            name = value = size = None
    syms.sort(); return syms

def bucket(syms, pc):
    for lo, hi, n in syms:
        if lo <= pc < hi: return n
    return "?"

elf, log = sys.argv[1], sys.argv[2]
syms = symbols(elf)
prev = {}
prev_op = None
bad = Counter()
total = Counter()
examples = {}
with open(log, errors="ignore") as f:
    for line in f:
        m = line_re.search(line)
        if not m: continue
        pc = int(m.group(1), 16)
        op = m.group(2)
        rest = m.group(3)
        # parse asm: everything before " r16="
        asm = rest.split(" r16=")[0].strip()
        cur = dict((k, int(v, 16)) for k, v in state.findall(rest))
        is_ext = op in ("zext.b", "zext.h", "sext.b", "sext.h")
        if is_ext:
            fn = bucket(syms, pc)
            total[fn] += 1
            regs = [int(x) for x in re.findall(r"\br(\d+)\b", asm)]
            if len(regs) >= 2:
                src = regs[1]
                key = "r%d" % src
                pre = prev.get(key)
                if pre is not None:
                    if op == "zext.b" and (pre & ~0xFF) != 0:
                        bad[fn] += 1
                        examples.setdefault(fn, []).append((pc, asm, hex(pre)))
                    elif op == "zext.h" and (pre & ~0xFFFF) != 0:
                        bad[fn] += 1
                        examples.setdefault(fn, []).append((pc, asm, hex(pre)))
                    elif op == "sext.b" and not ((-(pre & 0x80) | (pre & 0x7F)) == pre): 
                        pass
        prev.update(cur)
        prev_op = op
print("extension executions by function:")
for fn, n in total.most_common():
    b = bad.get(fn, 0)
    if b:
        print("%-24s total=%7d  non-identity=%7d (%.1f%%)" % (fn, n, b, 100.0*b/n))
    else:
        print("%-24s total=%7d  non-identity=0" % (fn, n))
for fn, ex in examples.items():
    print("examples in", fn)
    for e in ex[:5]:
        print("   pc=0x%x %s pre=%s" % e)
