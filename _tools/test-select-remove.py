#!/usr/bin/env python3
import re, subprocess
BIN = "/home/milo/rvv-alt/llvm-official/build-official/bin/llc"
src = "/mnt/d/dsh_workspace/_tmp/malardalen-llc/lms-lms.ll"
orig = open(src, encoding="utf-8").read().split(chr(10))
sels = [(i,l) for i,l in enumerate(orig) if "= select i1" in l]
def test(ls, triple):
    open("/tmp/lms-t.ll","w",encoding="utf-8").write(chr(10).join(ls))
    if triple == "rm":
        cmd = [BIN,"-mtriple=rm","-O2","-filetype=obj","/tmp/lms-t.ll","-o","/tmp/lms-t.o"]
    else:
        cmd = [BIN,"-mtriple=riscv64","-mattr=+m,+a,+f,+d,+c","-O2","-filetype=obj","/tmp/lms-t.ll","-o","/tmp/lms-t.o"]
    r = subprocess.run(cmd, stdout=subprocess.DEVNULL, stderr=subprocess.DEVNULL, timeout=30)
    return r.returncode == 0
for si, (idx, line) in enumerate(sels):
    m = re.match(r"\s*(%\w+) = select i1 %\w+, \w+ [^,]+, \w+ (%\w+)", line)
    assert m, line
    res, vf = m.groups()
    ls = [l.replace(res, vf) if i != idx else "" for i,l in enumerate(orig)]
    # remove empty line
    ls = [l for l in ls if l != ""]
    try:
        rv_ok = test(ls, "rv")
        rm_ok = test(ls, "rm") if rv_ok else None
        print("remove select", si, "line", idx+1, "rv_ok:", rv_ok, "rm_ok:", rm_ok)
    except subprocess.TimeoutExpired:
        print("select", si, "TIMEOUT")
