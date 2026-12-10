#!/usr/bin/env python3
import re, subprocess
BIN = "/home/milo/rvv-alt/llvm-official/build-official/bin/llc"
src = "/mnt/d/dsh_workspace/_tmp/malardalen-llc/lms-lms.ll"
orig = open(src, encoding="utf-8").read().split(chr(10))
sels = [(i,l) for i,l in enumerate(orig) if "= select i1" in l]
print("selects:", len(sels))
def test(ls):
    open("/tmp/lms-t.ll","w",encoding="utf-8").write(chr(10).join(ls))
    r = subprocess.run([BIN,"-mtriple=rm","-O2","-filetype=obj","/tmp/lms-t.ll","-o","/tmp/lms-t.o"],
                       stdout=subprocess.DEVNULL, stderr=subprocess.DEVNULL, timeout=30)
    return r.returncode == 0
# replace each select with its false value operand (last operand)
for si, (idx, line) in enumerate(sels):
    m = re.match(r"\s*(%\w+) = select i1 %\w+, (\w+) ([^,]+), (\w+) ([^\n]+)", line)
    assert m, line
    res, ty1, v1, ty2, v2 = m.groups()
    ls = list(orig)
    ls[idx] = "  " + res + " = " + ty2 + " " + v2.strip()
    try:
        ok = test(ls)
        print("replace select", si, "line", idx+1, "-> compile_ok:", ok)
    except subprocess.TimeoutExpired:
        print("select", si, "TIMEOUT")
