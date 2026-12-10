#!/usr/bin/env python3
"""Delta-debug kmain: remove non-essential instructions one at a time until llc stops crashing."""
import subprocess, os, sys
BIN = "/home/milo/rvv-alt/llvm-official/build-official/bin/llc"
D = "/mnt/d/dsh_workspace/_tmp/malardalen-llc"
src = open(D + "/kmain-only.ll", encoding="utf-8").read().split("\n")
# identify function body range
start = next(i for i,l in enumerate(src) if l.startswith("define ") and "@kmain(" in l)
depth = 0; end = None
for i in range(start, len(src)):
    depth += src[i].count("{") - src[i].count("}")
    if depth == 0 and "}" in src[i]:
        end = i; break
body = src[start:end+1]
header = src[:start]
tail = src[end+1:]
# candidate removable lines: instructions defining a value, not phi/terminator
import re
cand = []
for i,l in enumerate(body):
    s = l.strip()
    if re.match(r"^%\w+ = ", s) and " = phi " not in s and not s.endswith("}"):
        cand.append(i)
def compile_ok(ls):
    p = "/tmp/dd-test.ll"
    open(p, "w", encoding="utf-8").write("\n".join(header + ls + tail))
    r = subprocess.run([BIN, "-mtriple=rm", "-O0", "-filetype=obj", p, "-o", "/tmp/dd-test.o"],
                       stdout=subprocess.DEVNULL, stderr=subprocess.DEVNULL, timeout=30)
    return r.returncode == 0
print("body", len(body), "candidates", len(cand), "baseline:", compile_ok(body))
# try removing each single candidate
found = []
for idx in cand:
    trial = body[:idx] + body[idx+1:]
    try:
        if compile_ok(trial):
            found.append((idx, body[idx].strip()))
    except subprocess.TimeoutExpired:
        pass
for idx, txt in found:
    print("REMOVE_FIXES:", idx, txt)
print("done, found", len(found))
