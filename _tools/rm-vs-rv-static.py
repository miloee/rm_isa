#!/usr/bin/env python3
"""RM vs RISC-V 静态对比：同一份 LLVM 23.1.7、同一份 IR、同一 -O2，比较 .text 指令数/控制流数/字节数。"""
import os, re, subprocess, sys, glob

BIN = "/home/milo/rvv-alt/llvm-official/build-official/bin"
LLC = BIN + "/llc"
OBJDUMP = BIN + "/llvm-objdump"
ROOT = "/mnt/d/dsh_workspace"
OUT = ROOT + "/_tmp/rm-vs-rv"
os.makedirs(OUT, exist_ok=True)

MODULES = []
for f in ["core_main", "core_list_join", "core_matrix", "core_state", "core_util", "portme"]:
    MODULES.append(("coremark/" + f, ROOT + "/RM-Compiler/build-coremark/" + f + ".ll"))
for f in ["dhry_pack_1", "dhry_pack_2"]:
    MODULES.append(("dhrystone/" + f, ROOT + "/RM-Compiler/build/" + f + ".ll"))
MODULES.append(("linpack/linpack", ROOT + "/RM-Compiler/build-linpack/linpack.ll"))

RM_BR = {"beq", "bne", "blt", "bge", "bltu", "bgeu", "bt"}
RM_JUMP = {"jal", "jalr", "b", "j"}

RV_COND_RE = re.compile(r"^(c\.)?(beqz|bnez|blez|bgez|bltz|bgtz|beq|bne|blt|bge|bltu|bgeu|bgt|ble|bgtu|bleu)\b")
RV_JUMP_RE = re.compile(r"^(c\.)?(j|jr|jal|jalr|ret|call|tail)$|^(c\.)?(j|jal)\b")


def compile_ir(ll, triple, extra, tag):
    out = os.path.join(OUT, tag + ".o")
    cmd = [LLC, "-mtriple=" + triple, "-O2", "-filetype=obj", ll, "-o", out]
    if extra:
        cmd[2:2] = ["-mattr=" + extra]
    p = subprocess.run(cmd, capture_output=True, text=True)
    if p.returncode != 0:
        return None, (p.stderr or "").splitlines()[-1:] or ["llc failed"]
    return out, None


def disasm(obj):
    p = subprocess.run([OBJDUMP, "-d", "--no-show-raw-insn", obj], capture_output=True, text=True)
    lines = p.stdout.splitlines()
    instrs = []
    for ln in lines:
        m = re.match(r"^\s*[0-9a-f]+:\s*(\S.*)$", ln)
        if not m:
            continue
        text = m.group(1).strip()
        # 去掉注释
        text = text.split("#")[0].strip()
        if not text:
            continue
        instrs.append(text)
    return instrs


def classify_rm(instr):
    mn = instr.split()[0].rstrip(",")
    if mn in RM_BR:
        return "cond"
    if mn.startswith("bt"):
        return "cond"
    if mn in RM_JUMP:
        return "jump"
    return "other"


def classify_rv(instr):
    mn = instr.split()[0].rstrip(",")
    if RV_COND_RE.match(mn):
        return "cond"
    if RV_JUMP_RE.match(mn) or mn in ("ret", "call", "tail"):
        return "jump"
    return "other"


def measure(obj, classify):
    ins = disasm(obj)
    cond = jump = 0
    for t in ins:
        k = classify(t)
        if k == "cond":
            cond += 1
        elif k == "jump":
            jump += 1
    return len(ins), cond, jump


rows = []
tot = {"rm": [0, 0, 0], "rv64c": [0, 0, 0], "rv64": [0, 0, 0]}
for name, ll in MODULES:
    if not os.path.exists(ll):
        print("MISSING", ll)
        continue
    r = {}
    for tag, triple, extra, cls in [
        ("rm_o2", "rm", "", classify_rm),
        ("rv64c_o2", "riscv64", "+m,+a,+f,+d,+c", classify_rv),
        ("rv64_o2", "riscv64", "+m,+a,+f,+d", classify_rv),
    ]:
        obj, err = compile_ir(ll, triple, extra, tag + "_" + name.split("/")[-1])
        if obj is None:
            print("ERR", name, tag, err)
            continue
        n, c, j = measure(obj, cls)
        size = os.path.getsize(obj)
        r[tag] = (n, c, j, size)
        tot[tag.split("_")[0]][0] += n
        tot[tag.split("_")[0]][1] += c
        tot[tag.split("_")[0]][2] += j
    if all(k in r for k in ("rm_o2", "rv64c_o2", "rv64_o2")):
        rows.append((name, r))

print("%-26s %-22s %-22s %-22s" % ("module", "RM(O2) i/cb/j", "RV64GC(O2) i/cb/j", "RV64(O2) i/cb/j"))
for name, r in rows:
    def f(k):
        n, c, j, s = r[k]
        return "%4d/%3d/%3d" % (n, c, j)
    print("%-26s %-22s %-22s %-22s" % (name, f("rm_o2"), f("rv64c_o2"), f("rv64_o2")))
print("%-26s %-22s %-22s %-22s" % ("TOTAL", "%4d/%3d/%3d" % tuple(tot["rm"]), "%4d/%3d/%3d" % tuple(tot["rv64c"]), "%4d/%3d/%3d" % tuple(tot["rv64"])))
print()
print("RM vs RV64GC: instr %+d (%.1f%%), condbr %+d, jumps %+d" % (
    tot["rm"][0] - tot["rv64c"][0],
    100.0 * (tot["rm"][0] - tot["rv64c"][0]) / tot["rv64c"][0] if tot["rv64c"][0] else 0,
    tot["rm"][1] - tot["rv64c"][1], tot["rm"][2] - tot["rv64c"][2]))
