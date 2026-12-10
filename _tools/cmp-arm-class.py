import re, os, subprocess
from collections import Counter
BIN="/home/milo/rvv-alt/llvm-official/build-official/bin"
ABIN="/home/milo/rvv-alt/llvm-official/build-aarch64/bin"
ROOT="/mnt/d/dsh_workspace"
MODS=["RM-Compiler/build-coremark/core_main.ll","RM-Compiler/build-coremark/core_list_join.ll",
"RM-Compiler/build-coremark/core_matrix.ll","RM-Compiler/build-coremark/core_state.ll",
"RM-Compiler/build-coremark/core_util.ll","RM-Compiler/build-coremark/portme.ll",
"RM-Compiler/build/dhry_pack_1.ll","RM-Compiler/build/dhry_pack_2.ll",
"RM-Compiler/build-linpack/linpack.ll"]
def insns(tool, ir, triple, extra=""):
    o="/tmp/c.o"
    cmd=[tool,"-mtriple="+triple,"-O2","-filetype=obj",ir,"-o",o]
    if extra: cmd[3:3]=["-mattr="+extra]
    subprocess.run(cmd,check=True)
    od = ABIN+"/llvm-objdump" if "aarch64" in triple else BIN+"/llvm-objdump"
    p=subprocess.run([od,"-d","--no-show-raw-insn",o],capture_output=True,text=True)
    r=[]
    for ln in p.stdout.splitlines():
        m=re.match(r"^\s*[0-9a-f]+:\s*(\S.*)$",ln)
        if m: r.append(m.group(1).split("#")[0].strip().split()[0].rstrip(","))
    return r
def cls_rm(mn):
    if mn in ("ld","lw","lh","lhu","lb","lbu","lwu","ldx","lwx","lhx","lbx","lbux","lhux","lwux"): return "load"
    if mn in ("sd","sw","sh","sb","sdx","swx","shx","sbx","ldp","stp"): return "store"
    if mn in ("mv",): return "move"
    if re.match(r"^(beq|bne|blt|bge|bltu|bgeu|bt)",mn): return "condbr"
    if mn in ("jal","jalr","b","j"): return "jump"
    if re.match(r"^(fadd|fsub|fmul|fdiv|fsqrt|fmadd|fmin|fmax|fsgnj|fcvt|feq|flt|fle)",mn): return "fparith"
    if re.match(r"^(addi|andi|ori|xori|slti|sltiu|lu12i|auipc|addiw)",mn): return "imm"
    return "alu"
def cls_a64(mn):
    if mn in ("ldr","ldur","ldp","ldrb","ldrh","ldrsw","ldrsb","ldrsh"): return "load"
    if mn in ("str","stur","stp","strb","strh"): return "store"
    if mn in ("mov","orr","csel","csinc","cset"): return "move"
    if re.match(r"^(b\.|cbz|cbnz|tbz|tbnz)",mn): return "condbr"
    if mn in ("b","bl","br","blr","ret"): return "jump"
    if re.match(r"^(fadd|fsub|fmul|fdiv|fsqrt|fmadd|fmsub|fmin|fmax|fabs|fneg|scvtf|fcvt|fcmp)",mn): return "fparith"
    return "alu"
tot_rm=Counter(); tot_a=Counter()
for rel in MODS:
    ir=os.path.join(ROOT,rel)
    a=insns(BIN+"/llc",ir,"rm")
    b=insns(ABIN+"/llc",ir,"aarch64")
    for m in a: tot_rm[cls_rm(m)]+=1
    for m in b: tot_a[cls_a64(m)]+=1
print("RM %d  AArch64 %d  delta %+d"%(sum(tot_rm.values()),sum(tot_a.values()),sum(tot_rm.values())-sum(tot_a.values())))
for k in sorted(set(tot_rm)|set(tot_a)):
    print("  %-9s rm=%5d a64=%5d d=%+5d"%(k,tot_rm[k],tot_a[k],tot_rm[k]-tot_a[k]))
