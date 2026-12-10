#!/usr/bin/env python3
import re, subprocess
BIN = "/home/milo/rvv-alt/llvm-official/build-official/bin/llc"
BASE = "/mnt/d/dsh_workspace/_tmp/malardalen-llc/lms-nosel2.ll"
orig = open(BASE, encoding="utf-8").read().split(chr(10))
def test(ls, label):
    p = "/mnt/d/dsh_workspace/_tmp/malardalen-llc/lms-bisect.ll"
    open(p, "w", encoding="utf-8").write(chr(10).join(ls))
    try:
        r = subprocess.run([BIN, "-mtriple=rm", "-O2", "-filetype=obj", p, "-o", "/tmp/lms-b.o"],
                           stdout=subprocess.DEVNULL, stderr=subprocess.DEVNULL, timeout=30)
        print(label, "rc=", r.returncode)
    except subprocess.TimeoutExpired:
        print(label, "TIMEOUT")
test(orig, "baseline")
for opc in ["fpext", "fptrunc", "fneg", "fdiv", "fcmp", "fmul", "fadd"]:
    out = []
    for l in orig:
        m = re.match(r"(\s*)(%\w+) = " + opc + r" (.*)", l)
        if m:
            ind, res, rest = m.groups()
            first = rest.split(",")[0].strip()
            vm = re.search(r"(%\w+|[-0-9.e+]+|f0x[0-9a-f]+)", first)
            v = vm.group(1) if vm else "0.0"
            out.append(ind + res + " = fadd float " + v + ", 0.000000e+00")
        else:
            out.append(l)
    test(out, "replace_" + opc)
