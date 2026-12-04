#!/usr/bin/env python3
"""按函数统计动态执行条数（RM 用 rmsim --trace，RV 用 spike --log-commits）。"""
import re
import subprocess
import sys


def symbols(elf, reader, kind):
    out = subprocess.run([reader, elf], capture_output=True, text=True).stdout
    syms = []
    if kind == "rm":
        # llvm-readobj --symbols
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
    return syms


def bucket(syms, pc):
    for lo, hi, n in syms:
        if lo <= pc < hi:
            return n
    return "?"


def main(mode, elf, reader):
    syms = symbols(elf, reader, "rm")
    counts = {}
    if mode == "rm":
        p = subprocess.Popen(["/mnt/d/dsh_workspace/RM-Tools/sim/rmsim", "--elf", elf,
                              "--trace", "--max-steps", "5000000"],
                             stdout=subprocess.PIPE, stderr=subprocess.DEVNULL, text=True)
        for line in p.stdout:
            m = re.match(r"step \d+ pc=0x([0-9a-f]+)", line)
            if m:
                k = bucket(syms, int(m.group(1), 16))
                counts[k] = counts.get(k, 0) + 1
    else:
        with open("/tmp/rvlog", "r", errors="ignore") as f:
            for line in f:
                m = re.search(r"core\s+\d+:\s+\d+\s+0x([0-9a-f]+)", line)
                if m:
                    pc = int(m.group(1), 16)
                    if pc < 0x80000000:
                        continue
                    k = bucket(syms, pc)
                    counts[k] = counts.get(k, 0) + 1
    for k, v in sorted(counts.items(), key=lambda kv: -kv[1])[:16]:
        print("%-28s %8d" % (k, v))
    print("%-28s %8d" % ("TOTAL", sum(counts.values())))


if __name__ == "__main__":
    main(sys.argv[1], sys.argv[2], sys.argv[3])
