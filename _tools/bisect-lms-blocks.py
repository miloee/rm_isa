#!/usr/bin/env python3
import re, subprocess
BIN = "/home/milo/rvv-alt/llvm-official/build-official/bin/llc"
BASE = "/mnt/d/dsh_workspace/_tmp/malardalen-llc/lms-nosel2.ll"
lines = open(BASE, encoding="utf-8").read().split(chr(10))
# locate kmain block label lines
start = next(i for i,l in enumerate(lines) if l.startswith("define ") and "@kmain(" in l)
depth = 0; end = None
for i in range(start, len(lines)):
    depth += lines[i].count("{") - lines[i].count("}")
    if depth == 0 and "}" in lines[i]: end = i; break
labels = [i for i in range(start,end+1) if re.match(r"^[A-Za-z0-9_.]+:\s*(;|$)", lines[i])]
print("blocks:", len(labels))
header = lines[:start]
tail = lines[end+1:]
def test(keep_until, label):
    # keep blocks from start to keep_until; truncate rest
    cut = labels[keep_until] if keep_until < len(labels) else end+1
    body = lines[start:cut]
    # convert all terminators in kept body to ret i32 0
    out = []
    for l in body:
        if re.match(r"\s*(br|switch|indirectbr|resume|unreachable)\b", l):
            out.append("  ret i32 0")
        else:
            out.append(l)
    p = "/mnt/d/dsh_workspace/_tmp/malardalen-llc/lms-block.ll"
    open(p,"w",encoding="utf-8").write(chr(10).join(header+out+["}"]+tail))
    try:
        r = subprocess.run([BIN,"-mtriple=rm","-O2","-filetype=obj",p,"-o","/tmp/lms-blk.o"],
                           stdout=subprocess.DEVNULL, stderr=subprocess.DEVNULL, timeout=30)
        print(label, "blocks", keep_until+1, "rc=", r.returncode)
    except subprocess.TimeoutExpired:
        print(label, "TIMEOUT")
for k in range(0, len(labels), 3):
    test(k, "bisect")
