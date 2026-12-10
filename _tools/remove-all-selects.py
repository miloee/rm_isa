#!/usr/bin/env python3
import re, subprocess
BIN = "/home/milo/rvv-alt/llvm-official/build-official/bin/llc"
src = "/mnt/d/dsh_workspace/_tmp/malardalen-llc/lms-lms.ll"
orig = open(src, encoding="utf-8").read().split(chr(10))
def repl_all(ls):
    out = []
    for l in ls:
        m = re.match(r"(\s*)(%\w+) = select i1 %\w+, \w+ [^,]+, \w+ (%\w+)", l)
        if m:
            ind, res, vf = m.groups()
            out.append(ind + res + " = fadd float " + vf + ", 0.000000e+00")
        else:
            out.append(l)
    return out
ls = repl_all(orig)
open("/mnt/d/dsh_workspace/_tmp/malardalen-llc/lms-nosel2.ll","w",encoding="utf-8").write(chr(10).join(ls))
for triple,args in [("rv",["-mtriple=riscv64","-mattr=+m,+a,+f,+d,+c"]),("rm",["-mtriple=rm"])] :
    r = subprocess.run([BIN]+args+["-O2","-filetype=obj","/mnt/d/dsh_workspace/_tmp/malardalen-llc/lms-nosel2.ll","-o","/tmp/lms-nosel2.o"],
                       stdout=subprocess.DEVNULL, stderr=subprocess.DEVNULL, timeout=30)
    print(triple, "rc=", r.returncode)
