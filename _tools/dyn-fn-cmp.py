#!/usr/bin/env python3
"""Per-function dynamic instruction counts: RM (rmsim --trace) vs RV64GC (spike --log-commits).

Both sides run the binaries built by _tools/build-cmp-bench.sh: same IR, same -O2,
same no-op runtime.  RV counting stops right before the first write to 'tohost'
(start.s spin loop); RM counting stops at the ecall halt.
"""
import os
import re
import subprocess
import sys
import tempfile

ROOT = "/mnt/d/dsh_workspace"
D = os.path.join(ROOT, "_tmp/cmpbench")
BIN = "/home/milo/rvv-alt/llvm-official/build-official/bin"
SPIKE = "/home/milo/rvv-alt/riscv-isa-sim/riscv-isa-sim/build/spike"
RMSIM = os.path.join(ROOT, "RM-Tools/sim/rmsim")

RM_STEP = re.compile(r"step \d+ pc=0x([0-9a-f]+)")
RV_LINE = re.compile(r"core\s+\d+:\s+\d+\s+0x([0-9a-f]+)\s+\(0x([0-9a-f]+)\)")
RV_MEM = re.compile(r"mem\s+0x([0-9a-f]+)")


def symbols(elf):
    out = subprocess.run([os.path.join(BIN, "llvm-readobj"), "--symbols", elf],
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


def count_rm(elf, limit=2000000):
    tmp = tempfile.NamedTemporaryFile(delete=False, suffix=".tr")
    tmp.close()
    syms = symbols(elf)
    counts = {}
    with open(tmp.name, "w") as fh:
        p = subprocess.run([RMSIM, "--elf", elf, "--trace", "--trace-from", "0",
                            "--trace-to", str(limit), "--max-steps", str(limit)],
                           stdout=subprocess.DEVNULL, stderr=fh, text=True)
    with open(tmp.name, errors="ignore") as f:
        for line in f:
            m = RM_STEP.search(line)
            if m:
                k = bucket(syms, int(m.group(1), 16))
                counts[k] = counts.get(k, 0) + 1
    os.unlink(tmp.name)
    return counts


def tohost_addr(elf):
    out = subprocess.run([os.path.join(BIN, "llvm-readobj"), "--symbols", elf],
                         capture_output=True, text=True).stdout
    name = value = None
    for line in out.splitlines():
        m = re.search(r"Name: (\S+)", line)
        if m:
            name = m.group(1)
        m = re.search(r"Value: (\S+)", line)
        if m:
            value = int(m.group(1), 16)
            if name == "tohost":
                return value
    return None


def count_rv(elf):
    syms = symbols(elf)
    tohost = tohost_addr(elf)
    tmp = tempfile.NamedTemporaryFile(delete=False, suffix=".rvlog")
    tmp.close()
    subprocess.run([SPIKE, "--isa=rv64gc", "--log-commits", "--log=" + tmp.name,
                    elf], stdout=subprocess.DEVNULL, stderr=subprocess.DEVNULL,
                   timeout=600)
    counts = {}
    with open(tmp.name, errors="ignore") as f:
        for line in f:
            m = RV_LINE.search(line)
            if not m:
                continue
            pc = int(m.group(1), 16)
            if pc < 0x80000000:
                continue
            if tohost is not None and " mem " in line:
                mm = RV_MEM.search(line)
                if mm and int(mm.group(1), 16) == tohost:
                    break
            k = bucket(syms, pc)
            counts[k] = counts.get(k, 0) + 1
    os.unlink(tmp.name)
    return counts


def main(bench):
    rm_elf = os.path.join(D, bench + ".rm.elf")
    rv_elf = os.path.join(D, bench + ".rv.elf")
    rm = count_rm(rm_elf)
    rv = count_rv(rv_elf)
    names = set(rm) | set(rv)
    rows = [(k, rm.get(k, 0), rv.get(k, 0)) for k in names]
    rows.sort(key=lambda t: -(t[1] - t[2]))
    trm = sum(r[1] for r in rows)
    trv = sum(r[2] for r in rows)
    print("== %s ==" % bench)
    print("%-26s %10s %10s %10s %7s" % ("function", "rm", "rv64gc", "delta", "ratio"))
    for k in [r[0] for r in rows]:
        pass
    for k, a, b in rows[:int(sys.argv[2]) if len(sys.argv) > 2 else 15]:
        print("%-26s %10d %10d %+10d %6.2fx"
              % (k, a, b, a - b, (a / b) if b else 0))
    print("%-26s %10d %10d %+10d %6.2fx"
          % ("TOTAL", trm, trv, trm - trv, trm / trv if trv else 0))
    return rows


if __name__ == "__main__":
    main(sys.argv[1] if len(sys.argv) > 1 else "coremark")
