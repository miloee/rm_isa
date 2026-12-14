#!/usr/bin/env python3
# -*- coding: utf-8 -*-
"""Generate RM-ISA-Manual.adoc and RM-Encoding-Table.adoc for encoding spec v1.3.1.

Single source of truth: RM-Test-Vectors-v13-full.csv (300 instructions, checked by
_tools/check-encodings-v13.py).  Field layouts follow docs/RM-编码规范-v1.md and the
LLVM backend (RMInstrFormats.td); where the spec's prose table drifts from the
vectors, this manual follows the vectors and Appendix A lists the differences.

Usage: python3 _tools/gen-isa-manual.py
"""
import csv
import pathlib
import sys

ROOT = pathlib.Path(__file__).resolve().parent.parent
CSV = ROOT / "RM-Test-Vectors-v13-full.csv"
OUT_MANUAL = ROOT / "RM-ISA-Manual.adoc"
OUT_TABLE = ROOT / "RM-Encoding-Table.adoc"

REV = "1.3.1"
DATE = "2026-12-14"


def b(e, hi, lo):
    return (e >> lo) & ((1 << (hi - lo + 1)) - 1)


# --------------------------------------------------------------------------
# Decode: field extraction per class (mirrors RMInstrFormats.td)
# --------------------------------------------------------------------------
def decode(cls, e):
    d = {}
    if cls == 0:
        f8 = b(e, 13, 6)
        d.update(rd=b(e, 31, 26), rs1=b(e, 25, 20), rs2=b(e, 19, 14),
                 group=f8 >> 5, op=f8 & 31, flags=b(e, 5, 4))
        d["funct"] = "g%d op0x%02X" % (d["group"], d["op"])
    elif cls == 1:
        f8 = b(e, 13, 6)
        d.update(rd=b(e, 31, 26), rs1=b(e, 25, 20), rs2=b(e, 19, 14),
                 group=f8 >> 6, op=f8 & 63, fmt=b(e, 5, 4))
        d["funct"] = "g%d op0x%02X fmt%d" % (d["group"], d["op"], d["fmt"])
    elif cls == 2:
        d.update(rd=b(e, 31, 26), rs1=b(e, 25, 20), sub=b(e, 19, 19))
        if d["sub"] == 0:
            d.update(funct4=b(e, 18, 15), imm11=b(e, 14, 4))
            d["funct"] = "I-ALU funct4=0x%X" % d["funct4"]
        else:
            d.update(funct2=b(e, 18, 17), x=b(e, 16, 11), cr=b(e, 10, 7),
                     imm7=b(e, 16, 10), cr7=b(e, 9, 6))
            d["funct"] = "CSEL funct2=%d" % d["funct2"]
    elif cls == 3:
        d.update(rd=b(e, 31, 26), rs1=b(e, 25, 20), funct4=b(e, 19, 16),
                 imm12=b(e, 15, 4))
        d["funct"] = "funct4=0x%X" % d["funct4"]
    elif cls == 4:
        d.update(rd=b(e, 31, 26), sub=b(e, 25, 25))
        if d["sub"] == 0:
            d.update(rs1=b(e, 24, 19), funct3=b(e, 18, 16), csr=b(e, 15, 4))
            d["funct"] = "CSR funct3=%d csr=0x%03X" % (d["funct3"], d["csr"])
        else:
            d.update(funct3=b(e, 24, 22), imm18=b(e, 21, 4))
            d["funct"] = "SYS funct3=%d imm18=0x%05X" % (d["funct3"], d["imm18"])
    elif cls == 5:
        d.update(rs1=b(e, 31, 26), rs2=b(e, 25, 20), funct4=b(e, 19, 16),
                 off12=b(e, 15, 4))
        d["funct"] = "funct4=%d" % d["funct4"]
    elif cls == 6:
        d.update(rd=b(e, 31, 26), sub=b(e, 25, 25))
        if d["sub"] == 0:
            d.update(off21=b(e, 24, 4))
            d["funct"] = "JAL"
        else:
            d.update(rs1=b(e, 24, 19), imm15=b(e, 18, 4))
            d["funct"] = "JALR"
    return d


# --------------------------------------------------------------------------
# Semantics (pseudocode).  Mirrors rmsim and the LLVM lowering.
# --------------------------------------------------------------------------
SEM = {
    # ---- class 0: group 0 (整数 ALU) ----
    "add":   "X[d] = X[s1] + X[s2];",
    "sub":   "X[d] = X[s1] - X[s2];",
    "mul":   "X[d] = (X[s1] * X[s2])[63:0];",
    "div":   "X[d] = DivS64(X[s1], X[s2]);      // 除零 → -1；溢出 → INT64_MIN",
    "rem":   "X[d] = RemS64(X[s1], X[s2]);      // 除零 → X[s1]；溢出 → 0",
    "min":   "X[d] = (SInt(X[s1]) < SInt(X[s2])) ? X[s1] : X[s2];",
    "max":   "X[d] = (SInt(X[s1]) > SInt(X[s2])) ? X[s1] : X[s2];",
    "sll":   "X[d] = X[s1] << (X[s2] & 63);",
    "srl":   "X[d] = X[s1] >> (X[s2] & 63);",
    "sra":   "X[d] = SInt(X[s1]) >> (X[s2] & 63);",
    "and":   "X[d] = X[s1] & X[s2];",
    "or":    "X[d] = X[s1] | X[s2];",
    "xor":   "X[d] = X[s1] ^ X[s2];",
    "nor":   "X[d] = ~(X[s1] | X[s2]);",
    "slt":   "X[d] = (SInt(X[s1]) < SInt(X[s2])) ? 1 : 0;",
    "sltu":  "X[d] = (X[s1] < X[s2]) ? 1 : 0;",
    "addw":  "X[d] = SExt32(X[s1] + X[s2]);",
    "subw":  "X[d] = SExt32(X[s1] - X[s2]);",
    "sllw":  "X[d] = SExt32(X[s1] << (X[s2] & 31));",
    "srlw":  "X[d] = SExt32((X[s1] & 0xFFFFFFFF) >> (X[s2] & 31));",
    "sraw":  "X[d] = SExt32(SInt32(X[s1]) >> (X[s2] & 31));",
    "mulw":  "X[d] = SExt32(X[s1] * X[s2]);",
    "divw":  "X[d] = SExt32(DivS32(X[s1], X[s2]));",
    "divuw": "X[d] = SExt32(DivU32(X[s1], X[s2]));",
    "remw":  "X[d] = SExt32(RemS32(X[s1], X[s2]));",
    "remuw": "X[d] = SExt32(RemU32(X[s1], X[s2]));",
    "mulh":  "X[d] = (SInt(X[s1]) * SInt(X[s2]))[127:64];",
    "mulhsu": "X[d] = (SInt(X[s1]) * X[s2])[127:64];",
    "mulhu": "X[d] = (X[s1] * X[s2])[127:64];",
    "minu":  "X[d] = (X[s1] < X[s2]) ? X[s1] : X[s2];",
    "maxu":  "X[d] = (X[s1] > X[s2]) ? X[s1] : X[s2];",
    # ---- class 0: group 1 (位操作) ----
    "clz":   "X[d] = (X[s1] == 0) ? 64 : CLZ64(X[s1]);",
    "ctz":   "X[d] = (X[s1] == 0) ? 64 : CTZ64(X[s1]);",
    "cpop":  "X[d] = POPCNT64(X[s1]);",
    "rev8":  "X[d] = BSWAP64(X[s1]);              // 8 字节逆序",
    "rev16": "X[d] = {X[s1][15:0], X[s1][31:16], X[s1][47:32], X[s1][63:48]};  // 4 个 16 位半字逆序",
    "rol":   "X[d] = ROL64(X[s1], X[s2] & 63);",
    "ror":   "X[d] = ROR64(X[s1], X[s2] & 63);",
    "andn":  "X[d] = X[s1] & ~X[s2];",
    "orn":   "X[d] = X[s1] | ~X[s2];",
    "xnor":  "X[d] = ~(X[s1] ^ X[s2]);",
    "sext.b": "X[d] = SExt8(X[s1]);",
    "sext.h": "X[d] = SExt16(X[s1]);",
    "zext.b": "X[d] = X[s1] & 0xFF;",
    "zext.h": "X[d] = X[s1] & 0xFFFF;",
    "orc.b": "X[d] = 按字节: (X[s1][8i+7:8i] != 0) ? 0xFF : 0x00;",
    "pack":  "X[d] = (X[s1][15:0] << 16) | X[s2][15:0];",
    "packh": "X[d] = (X[s1][7:0] << 8) | X[s2][7:0];",
    "bset":  "X[d] = X[s1] |  (1 << (X[s2] & 63));",
    "bclr":  "X[d] = X[s1] & ~(1 << (X[s2] & 63));",
    "binv":  "X[d] = X[s1] ^  (1 << (X[s2] & 63));",
    "bext":  "X[d] = (X[s1] >> (X[s2] & 63)) & 1;",
    "bseti": "X[d] = X[s1] |  (1 << imm6);         // imm6 = rs2 字段",
    "bclri": "X[d] = X[s1] & ~(1 << imm6);",
    "binvi": "X[d] = X[s1] ^  (1 << imm6);",
    "bexti": "X[d] = (X[s1] >> imm6) & 1;",
    # ---- class 0: group 2 (一元 / 无符号除余) ----
    "mv":    "X[d] = X[s1];",
    "neg":   "X[d] = -X[s1];",
    "not":   "X[d] = ~X[s1];",
    "sltz":  "X[d] = (SInt(X[s1]) < 0) ? 1 : 0;",
    "sgtz":  "X[d] = (SInt(X[s1]) > 0) ? 1 : 0;",
    "seqz":  "X[d] = (X[s1] == 0) ? 1 : 0;",
    "snez":  "X[d] = (X[s1] != 0) ? 1 : 0;",
    "divu":  "X[d] = DivU64(X[s1], X[s2]);      // 除零 → 0xFFFF…FFFF",
    "remu":  "X[d] = RemU64(X[s1], X[s2]);      // 除零 → X[s1]",
    # ---- class 0: group 3 (索引访存) ----
    "lbx":  "X[d] = SExt8(MEM8[X[s1] + X[s2]]);",
    "lbux": "X[d] = ZExt8(MEM8[X[s1] + X[s2]]);",
    "lhx":  "X[d] = SExt16(MEM16[X[s1] + X[s2]]);",
    "lhux": "X[d] = ZExt16(MEM16[X[s1] + X[s2]]);",
    "lwx":  "X[d] = SExt32(MEM32[X[s1] + X[s2]]);",
    "lwux": "X[d] = ZExt32(MEM32[X[s1] + X[s2]]);",
    "ldx":  "X[d] = MEM64[X[s1] + X[s2]];",
    "sbx":  "MEM8[X[s1] + X[s2]]  = X[d][7:0];",
    "shx":  "MEM16[X[s1] + X[s2]] = X[d][15:0];",
    "swx":  "MEM32[X[s1] + X[s2]] = X[d][31:0];",
    "sdx":  "MEM64[X[s1] + X[s2]] = X[d];",
    # ---- class 0: group 4 / 5 (AMO / CAS) ----
    "amoadd.d": "old = MEM64[X[s1]]; MEM64[X[s1]] = old + X[s2]; X[d] = old;",
    "amoadd.w": "old = MEM32[X[s1]]; MEM32[X[s1]] = old + X[s2][31:0]; X[d] = SExt32(old);",
    "amoswap.d": "old = MEM64[X[s1]]; MEM64[X[s1]] = X[s2]; X[d] = old;",
    "amoswap.w": "old = MEM32[X[s1]]; MEM32[X[s1]] = X[s2][31:0]; X[d] = SExt32(old);",
    "amoand.d": "old = MEM64[X[s1]]; MEM64[X[s1]] = old & X[s2]; X[d] = old;",
    "amoand.w": "old = MEM32[X[s1]]; MEM32[X[s1]] = old & X[s2][31:0]; X[d] = SExt32(old);",
    "amoor.d": "old = MEM64[X[s1]]; MEM64[X[s1]] = old | X[s2]; X[d] = old;",
    "amoor.w": "old = MEM32[X[s1]]; MEM32[X[s1]] = old | X[s2][31:0]; X[d] = SExt32(old);",
    "amoxor.d": "old = MEM64[X[s1]]; MEM64[X[s1]] = old ^ X[s2]; X[d] = old;",
    "amoxor.w": "old = MEM32[X[s1]]; MEM32[X[s1]] = old ^ X[s2][31:0]; X[d] = SExt32(old);",
    "amomin.d": "old = MEM64[X[s1]]; MEM64[X[s1]] = (SInt(old) < SInt(X[s2])) ? old : X[s2]; X[d] = old;",
    "amomin.w": "old = MEM32[X[s1]]; MEM32[X[s1]] = (SInt32(old) < SInt32(X[s2])) ? old : X[s2][31:0]; X[d] = SExt32(old);",
    "amomax.d": "old = MEM64[X[s1]]; MEM64[X[s1]] = (SInt(old) > SInt(X[s2])) ? old : X[s2]; X[d] = old;",
    "amomax.w": "old = MEM32[X[s1]]; MEM32[X[s1]] = (SInt32(old) > SInt32(X[s2])) ? old : X[s2][31:0]; X[d] = SExt32(old);",
    "amominu.d": "old = MEM64[X[s1]]; MEM64[X[s1]] = (old < X[s2]) ? old : X[s2]; X[d] = old;",
    "amominu.w": "old = MEM32[X[s1]]; MEM32[X[s1]] = (old < X[s2][31:0]) ? old : X[s2][31:0]; X[d] = SExt32(old);",
    "amomaxu.d": "old = MEM64[X[s1]]; MEM64[X[s1]] = (old > X[s2]) ? old : X[s2]; X[d] = old;",
    "amomaxu.w": "old = MEM32[X[s1]]; MEM32[X[s1]] = (old > X[s2][31:0]) ? old : X[s2][31:0]; X[d] = SExt32(old);",
    "cas.d": "old = MEM64[X[s1]]; if old == X[d] then MEM64[X[s1]] = X[s2]; X[d] = old;",
    "cas.w": "old = MEM32[X[s1]]; if old == X[d][31:0] then MEM32[X[s1]] = X[s2][31:0]; X[d] = SExt32(old);",
    # ---- class 2 ----
    "addi":  "X[d] = X[s1] + SExt(imm11);",
    "andi":  "X[d] = X[s1] & SExt(imm11);",
    "ori":   "X[d] = X[s1] | SExt(imm11);",
    "xori":  "X[d] = X[s1] ^ SExt(imm11);",
    "slti":  "X[d] = (SInt(X[s1]) < SInt(imm11)) ? 1 : 0;",
    "sltiu": "X[d] = (X[s1] < UInt(SExt(imm11))) ? 1 : 0;",
    "addiw": "X[d] = SExt32(X[s1] + SExt(imm11));",
    "slli":  "X[d] = X[s1] << (imm11 & 63);",
    "srli":  "X[d] = X[s1] >> (imm11 & 63);",
    "srai":  "X[d] = SInt(X[s1]) >> (imm11 & 63);",
    "csel":  "X[d] = (X[cr][0] != 0) ? X[s1] : X[s2];",
    "cmov":  "if (X[cr][0] != 0) then X[d] = X[s1];      // 否则 X[d] 不变",
    "cseli": "X[d] = (X[cr][0] != 0) ? X[s1] : SExt(imm7);",
    # ---- class 3 ----
    "lb":  "X[d] = SExt8(MEM8[X[s1] + SExt(imm12) << 0]);",
    "lbu": "X[d] = ZExt8(MEM8[X[s1] + SExt(imm12) << 0]);",
    "lh":  "X[d] = SExt16(MEM16[X[s1] + SExt(imm12) << 1]);",
    "lhu": "X[d] = ZExt16(MEM16[X[s1] + SExt(imm12) << 1]);",
    "lw":  "X[d] = SExt32(MEM32[X[s1] + SExt(imm12) << 2]);",
    "lwu": "X[d] = ZExt32(MEM32[X[s1] + SExt(imm12) << 2]);",
    "ld":  "X[d] = MEM64[X[s1] + SExt(imm12) << 3];",
    "sb":  "MEM8[X[s1] + SExt(imm12) << 0]  = X[d][7:0];",
    "sh":  "MEM16[X[s1] + SExt(imm12) << 1] = X[d][15:0];",
    "sw":  "MEM32[X[s1] + SExt(imm12) << 2] = X[d][31:0];",
    "sd":  "MEM64[X[s1] + SExt(imm12) << 3] = X[d];",
    "ldp": "addr = X[s1] + SExt(imm12) << 3; X[d] = MEM64[addr]; X[d+1] = MEM64[addr+8];  // rd 必须为偶数",
    "stp": "addr = X[s1] + SExt(imm12) << 3; MEM64[addr] = X[d]; MEM64[addr+8] = X[d+1];  // rd 必须为偶数",
    # ---- class 4 ----
    "ecall":   "系统调用（A7 传号；本表未规定特权语义）",
    "ebreak":  "断点陷入（调试器）",
    "wfi":     "等待中断（功能模型：NOP）",
    "fence":   "内存屏障（顺序一致性）",
    "fence.i": "取指屏障（自修改代码后刷新取指）",
    "pause":   "自旋提示（功能模型：NOP）",
    "rdcycle": "X[d] = 已执行周期数（实现相关，功能模型：步数）",
    "rdtime":  "X[d] = 时间计数（实现相关，功能模型：步数）",
    "lu12i":   "X[d] = SExt(imm18) << 12;",
    "auipc":   "X[d] = PC + (SExt(imm18) << 11);",
    "csrrw":   "t = CSR[csr]; CSR[csr] = X[rs1]; X[d] = t;",
    "csrrs":   "t = CSR[csr]; CSR[csr] = t | X[rs1]; X[d] = t;",
    "csrrc":   "t = CSR[csr]; CSR[csr] = t & ~X[rs1]; X[d] = t;",
    "csrrwi":  "t = CSR[csr]; CSR[csr] = uimm5; X[d] = t;",
    "csrrsi":  "t = CSR[csr]; CSR[csr] = t | uimm5; X[d] = t;",
    "csrrci":  "t = CSR[csr]; CSR[csr] = t & ~uimm5; X[d] = t;",
    # ---- class 5 ----
    "beq":  "if X[rs1] == X[rs2] then PC = PC + offset;",
    "bne":  "if X[rs1] != X[rs2] then PC = PC + offset;",
    "blt":  "if SInt(X[rs1]) <  SInt(X[rs2]) then PC = PC + offset;",
    "bge":  "if SInt(X[rs1]) >= SInt(X[rs2]) then PC = PC + offset;",
    "bltu": "if X[rs1] <  X[rs2] then PC = PC + offset;",
    "bgeu": "if X[rs1] >= X[rs2] then PC = PC + offset;",
    "beqz": "if X[rs1] == 0 then PC = PC + offset;",
    "bnez": "if X[rs1] != 0 then PC = PC + offset;",
    "bltz": "if SInt(X[rs1]) <  0 then PC = PC + offset;",
    "bgez": "if SInt(X[rs1]) >= 0 then PC = PC + offset;",
    "blez": "if SInt(X[rs1]) <= 0 then PC = PC + offset;",
    "bgtz": "if SInt(X[rs1]) >  0 then PC = PC + offset;",
    "tbz":  "if ((X[rs1] >> (rs2 & 63)) & 1) == 0 then PC = PC + offset;",
    "tbnz": "if ((X[rs1] >> (rs2 & 63)) & 1) != 0 then PC = PC + offset;",
    # ---- class 6 ----
    "jal":  "t = PC + 4; PC = PC + offset; if rd != 0 then X[rd] = t;   // rd=0 表示不链接",
    "jalr": "t = PC + 4; PC = X[rs1] + imm; if rd != 0 then X[rd] = t;  // rd=0 表示不链接",
}

FP_FMT = {"s": "f32", "d": "f64", "h": "f16", "bf": "bf16",
          "e4m3": "e4m3", "e5m2": "e5m2", "ue5m3": "ue5m3"}
FP_INT = {"w": "int32", "wu": "uint32", "l": "int64", "lu": "uint64"}


def sem_fp(m):
    """Semantics for class-1 FP mnemonics (generated from the mnemonic pattern)."""
    parts = m.split(".")
    op = parts[0]
    if op in ("fadd", "fsub", "fmul", "fdiv"):
        return "X[d] = %s_%s(X[s1], X[s2]);" % (op[1:].upper(), parts[1])
    if op in ("fmin", "fmax"):
        return "X[d] = %s_%s(X[s1], X[s2]);   // 任一操作数为 NaN → NaN" % (op.upper(), parts[1])
    if op in ("fsgnj", "fsgnjn", "fsgnjx"):
        how = {"fsgnj": "符号取自 rs2", "fsgnjn": "符号取 rs2 的反", "fsgnjx": "符号取两者异或"}[op]
        return "X[d] = %s_%s(X[s1], X[s2]);   // %s" % (op.upper(), parts[1], how)
    if op == "fsqrt":
        return "X[d] = FSQRT_%s(X[s1]);" % parts[1]
    if op in ("fmadd", "fmsub", "fnmadd", "fnmsub"):
        if op == "fmadd":
            return "X[d] = X[d] + X[s1] * X[s2];     // rd = 累加数，也是结果"
        if op == "fmsub":
            return "X[d] = X[d] - X[s1] * X[s2];"
        if op == "fnmadd":
            return "X[d] = -(X[d] + X[s1] * X[s2]);"
        return "X[d] = -(X[d] - X[s1] * X[s2]);"
    if op in ("feq", "flt", "fle"):
        return "X[d] = (%s_%s(X[s1], X[s2])) ? 1 : 0;" % (op[1:].upper(), parts[1])
    if op == "fcvt":
        dst, src = parts[1], parts[2]
        if dst in FP_FMT and src in FP_FMT:
            return "X[d] = FCVT_%s_%s(X[s1]);" % (FP_FMT[src], FP_FMT[dst])
        if dst in FP_INT and src in FP_FMT:
            return "X[d] = FCVT_%s_%s(X[s1]);   // 向零取整、饱和" % (FP_FMT[src], FP_INT[dst])
        if dst in FP_FMT and src in FP_INT:
            return "X[d] = FCVT_%s_%s(X[s1]);" % (FP_INT[src], FP_FMT[dst])
        raise SystemExit("unhandled fcvt: " + m)
    if op == "fclass":
        return "X[d] = FCLASS_%s(X[s1]);   // 10 位分类掩码" % parts[1]
    raise SystemExit("unhandled FP mnemonic: " + m)


G0_NAME = {
    0: "整数 ALU（group 0）",
    1: "位操作（group 1）",
    2: "一元 / 无符号除余（group 2）",
    3: "索引访存（group 3）",
    4: "AMO / CAS（group 4）",
    5: "AMO 高位 / CAS（group 5）",
}
G1_NAME = {
    0: "浮点算术（group 0）",
    1: "FMA（group 1）",
    2: "比较 / 浮点→整数（group 2）",
    3: "转换与分类（group 3）",
}


def adoc_escape(s):
    return s.replace("|", "\\|")


def load_rows():
    rows = list(csv.DictReader(CSV.open(encoding="utf-8")))
    out = []
    for r in rows:
        e = int(r["encoding"], 16)
        cls = int(r["class"])
        out.append({"mn": r["mnemonic"], "fmt": r["format"], "cls": cls,
                    "enc": e, "asm": r["assembly"], "d": decode(cls, e)})
    return out


def sem_of(mn):
    if mn in SEM:
        return SEM[mn]
    if mn.startswith("f"):
        return sem_fp(mn)
    raise SystemExit("missing semantics: " + mn)


# --------------------------------------------------------------------------
# Chapter text
# --------------------------------------------------------------------------
PREFACE = """= RM 指令集手册 · 标量卷
:doctype: book
:revnumber: {rev}
:revdate: {date}
:author: RM Authors
:toc: left
:toclevels: 3
:icons: font
:attribute-missing: warn
:lang: zh-CN

[NOTE]
====
本手册对应 **编码规范 v1.3.1**：**300 条** 32 位标量指令，**4 位主操作码**（class 在 bits[3:1]）。

* 编码向量：\x60RM-Test-Vectors-v13.csv\x60（\x60_tools/check-encodings-v13.py\x60 校验 300/300）
* 本手册由 \x60_tools/gen-isa-manual.py\x60 从编码向量生成，编码/字段/示例与实现一致
* 编码规则与预留空间：\x60docs/RM-编码规范-v1.md\x60
* 控制流（branch / JAL / JALR）的 ARM 体例详解：\x60docs/RM-ISA-控制流-ARM体例.md\x60
* 本手册**替代** v0.1（2026-11-30，7 位主操作码、416 条）的旧编码手册

> 本手册的编码字段取自向量表（实现）；附录 A 列出与 \x60docs/RM-编码规范-v1.md\x60
> 文字表格不一致的地方（以本手册/向量表为准）。
====

[preface]
== 前言

RM（RISC-V MILO）是一套从零设计的 64 位指令集，面向 Linux。核心设计取向是**减少跳转**：
短小的条件逻辑用条件选择（csel）与条件移动（cmov）完成，而不是产生分支。

本卷只规定**标量**指令。向量与矩阵指令的编码空间已在 class 7 与 64 位空间预留，本卷不做假设。

=== 范围

本卷规定：编程模型、指令编码、class 0–6 共 300 条标量指令、伪指令/别名、ABI 摘要、
编码空间预留。不规定：特权级与 MMU（M/S 模式、中断、异常向量）、向量与矩阵指令、
调试规范。

=== 规范性用语

shall / shall not / should / should not / may 按 RFC 2119 解释。伪代码中的
\x60UNDEFINED\x60 表示译码到未分配编码时的行为（实现相关，通常为非法指令陷入）。

== 文档约定

=== 位记法

字段写作 \x60d[hi:lo]\x60（\x60d\x60 为 32 位指令字，bit 31 为最高位）。0x 表示十六进制。
\x60X[n][hi:lo]\x60 表示寄存器 n 的第 hi..lo 位。

=== 寄存器记法

通用寄存器 \x60r0\x60–\x60r63\x60（6 位编码）；条件寄存器 \x60c0\x60–\x60c15\x60 即 \x60r0\x60–\x60r15\x60 的 **bit 0**。
汇编里的 ABI 名（ra、sp、tp、a0…a7、s0…s11）只是别名，映射见 §11。

=== 伪代码记号

| 记号 | 含义 |
|---|---|
| \x60X[n]\x60 | 通用寄存器 n 的 64 位值 |
| \x60X[n][0]\x60 | 位 0（条件寄存器的真值） |
| \x60SInt(x)\x60 / \x60UInt(x)\x60 | 把 64 位值解释为有符号 / 无符号 |
| \x60SInt32(x)\x60 / \x60SInt64(x)\x60 | 取低 32 位 / 64 位并解释为有符号 |
| \x60SExt(x)\x60 / \x60SExtN(x)\x60 / \x60SExt32(x)\x60 | 符号扩展到 64 位（N 位 / 32 位 / 字段宽度） |
| \x60ZExtN(x)\x60 | 零扩展到 64 位 |
| \x60MEMn[addr]\x60 | 访问 addr 处的 n 字节（小端） |
| \x60PC\x60 | 当前指令地址；顺序执行时 \x60PC = PC + 4\x60 |
| \x60DivS64\x60 / \x60RemS64\x60 等 | 有符号/无符号除法与取余（除零与溢出规则见各指令） |
| \x60UNDEFINED\x60 | 未分配编码 |

=== 指令字约定

* 每条指令 **32 位定长**（4 字节对齐）。
* 若未显式写 \x60PC = …\x60，指令执行后 \x60PC = PC + 4\x60。
* 未列出的位域组合为 \x60UNDEFINED\x60。
"""

MODEL = """== 1. 编程模型

=== 1.1 通用寄存器

64 个 64 位通用寄存器 \x60r0\x60–\x60r63\x60，6 位编码。**整数与全部标量浮点共用同一组寄存器**
（统一寄存器文件，ADR-001）：f16 / f32 / f64 / bf16 / e4m3 / e5m2 / ue5m3 的值都放在
GPR 的低位，没有独立的 FP 寄存器文件。

[IMPORTANT]
====
**没有硬连零寄存器。** \x60r0\x60 是普通通用寄存器，不是零寄存器。

* 需要常量 0 时，编译器/汇编器按 ABI 约定使用 **r63**（软件零寄存器）：
  进程入口把 r63 清零，之后由代码约定**只读**；ISA 本身不强制 r63 恒为 0。
* \x60JAL\x60 / \x60JALR\x60 的 \x60rd = 0\x60 是**编码规则**「不写目的寄存器 / 不链接」，
  与「r0 恒为 0」无关：\x60rd = 0\x60 时不修改 r0。
====

=== 1.2 条件寄存器

条件寄存器 \x60c0\x60–\x60c15\x60 就是 \x60r0\x60–\x60r15\x60 的 **bit 0**。\x60csel\x60 / \x60cmov\x60 / \x60cseli\x60 读 \x60X[cr][0]\x60；
值为 1 表示条件成立（选 \x60rs1\x60）。

=== 1.3 数据宽度与扩展

* 整数运算为 64 位；带 \x60w\x60 后缀的形式（\x60addw\x60、\x60sllw\x60、\x60mulw\x60、\x60divw\x60…）对低 32 位运算，
  结果**符号扩展**到 64 位。
* 浮点格式：\x60s\x60=f32、\x60d\x60=f64、\x60h\x60=f16、\x60bf\x60=bf16、\x60e4m3\x60、\x60e5m2\x60、\x60ue5m3\x60（8 位格式）。
* \x60long double\x60 与 \x60double\x60 同为 64 位（RM 没有原生 f128）。

=== 1.4 字节序与对齐

* 小端序（little-endian）。
* \x60ld\x60 / \x60sd\x60 / \x60ldp\x60 / \x60stp\x60 要求 8 字节对齐；\x60lw\x60/\x60sw\x60 4 字节；\x60lh\x60/\x60sh\x60 2 字节。
* 非对齐访问的行为由实现定义（编译器不生成非对齐访存）。

=== 1.5 特权级

本卷只规定 **U 模式可见**的指令与语义。M/S 模式、中断、异常向量、MMU/TLB 不在本卷范围
（特权架构未实现；\x60ecall\x60 在本卷中只规定其编码，不规定陷入语义）。

=== 1.6 执行模型

* 单线程顺序执行；\x60PC\x60 指向当前指令，顺序取下一条并 \x60PC += 4\x60。
* 分支/跳转改变 \x60PC\x60（见 class 5、6）。
* 没有标志寄存器：比较结果写入通用寄存器（0/1），条件选择读条件寄存器。
"""

ENCODING = """== 2. 指令编码

=== 2.1 编码空间

| 项 | 规定 |
|---|---|
| 指令长度 | 32 位定长，4 字节对齐（不使用 16 位压缩） |
| bit 0 | **长度位**：0 = 32 位标量；1 = 64 位扩展（预留） |
| class | **bits[3:1]**（8 类） |
| payload | bits[31:4]（28 位） |
| 寄存器 | 6 位（r0–r63） |

=== 2.2 类表

[%autowidth,options="header"]
|===
| class | 名称 | payload 28 位布局 | 指令数
| 0 | R3 整数 | rd6, rs1 6, rs2 6, funct8, flags2 | 96
| 1 | R3 浮点 | rd6, rs1 6, rs2 6, funct8, flags2(=fmt) | 146
| 2 | ALU/CSEL | rd6, rs1 6, subop1 + 15 位 | 13
| 3 | LOAD/STORE | rd6, rs1 6, funct4, imm12（按宽度缩放） | 13
| 4 | SYSTEM | rd6, subop1 + 21 位 | 16
| 5 | BRANCH | rs1 6, rs2 6, funct4, off12 | 14
| 6 | JAL/JALR | rd6, subop1 + 21 位 | 2
| 7 | 预留 | — | 0
|===

=== 2.3 立即数与偏移范围

| 项 | 范围 | 说明 |
|---|---|---|
| BRANCH \x60off12\x60 | ±8 KB | \x60off12 × 4\x60 |
| JAL \x60off21\x60 | ±4 MB | \x60off21 × 4\x60 |
| JALR \x60imm15\x60 | ±16 KB | 字节 |
| LOAD/STORE \x60imm12\x60 | lb ±2 KB、lh ±4 KB、lw/ld ±8 KB、ldp/stp ±16 KB | 按访问宽度缩放 |
| I-ALU \x60imm11\x60 | ±1 KB | 11 位有符号 |
| CSR \x60csr12\x60 | 4096 个 CSR | 12 位 |
| \x60lu12i\x60 | ±512 MB | \x60SExt(imm18) << 12\x60 |
| \x60auipc\x60 | ±256 MB | \x60SExt(imm18) << 11\x60 |
| \x60cseli\x60 \x60imm7\x60 | 7 位 | 符号扩展 |
| \x60csel/cmov\x60 \x60cr4\x60 | c0–c15 | 条件寄存器 |

=== 2.4 未分配编码

以下情况为 \x60UNDEFINED\x60：class 7；各 class 的保留 group / funct / subop；
\x60bit0 = 1\x60（64 位扩展区）。各章列出当前已分配的 group / funct 取值，未列出的即为未分配。
"""


def class0_chapter(rows):
    out = []
    out.append("== 3. class 0：R3 整数（96 条）")
    out.append("")
    out.append("=== 3.1 编码")
    out.append("")
    out.append("\x60\x60\x60")
    out.append(" 31    27 26    21 20    15 14      7 6  5 4  3   1 0")
    out.append("+--------+--------+--------+---------+----+----+-----+---+")
    out.append("|   rd   |  rs1   |  rs2   | funct8  |f2  |    class| 0 |")
    out.append("+--------+--------+--------+---------+----+----+-----+---+")
    out.append(" 31    26 25    20 19    14 13      6 5  4 3   1 0")
    out.append("")
    out.append("rd     : bits[31:26]")
    out.append("rs1    : bits[25:20]")
    out.append("rs2    : bits[19:14]")
    out.append("funct8 : bits[13:6] = group3[7:5] | op5[4:0]")
    out.append("flags2 : bits[5:4]（整数类保留，必须为 0）")
    out.append("class  : bits[3:1] = 0")
    out.append("\x60\x60\x60")
    out.append("")
    out.append("=== 3.2 Decode")
    out.append("")
    out.append("\x60\x60\x60")
    out.append("integer d = UInt(word);")
    out.append("if d[0] != 0 then UNDEFINED;                 // 64 位扩展区")
    out.append("if d[3:1] != 0 then UNDEFINED;               // 不是 class 0")
    out.append("integer rd  = d[31:26];")
    out.append("integer rs1 = d[25:20];")
    out.append("integer rs2 = d[19:14];")
    out.append("integer funct8 = d[13:6];")
    out.append("integer group = funct8[7:5];")
    out.append("integer op    = funct8[4:0];")
    out.append("if d[5:4] != 0 then UNDEFINED;               // flags2 保留")
    out.append("\x60\x60\x60")
    out.append("")
    out.append("=== 3.3 指令表")
    out.append("")
    out.append("说明：索引访存的汇编顺序是 \x60l?x rd, rs1, rs2\x60（地址 = rs1 + rs2）；")
    out.append("**索引存储与 AMO/CAS 的值操作数在 rd**：\x60s?x rd, rs1, rs2\x60 把 \x60X[rd]\x60 存到 \x60X[rs1]+X[rs2]\x60；")
    out.append("\x60amo* rd, rs2, (rs1)\x60 中 rd = 旧值（结果）、rs2 = 新值、rs1 = 地址。")
    out.append("")
    cur_g = None
    for r in rows:
        if r["cls"] != 0:
            continue
        g = r["d"]["group"]
        if g != cur_g:
            if cur_g is not None:
                out.append("|===")
                out.append("")
            cur_g = g
            out.append("==== " + G0_NAME.get(g, "group %d" % g))
            out.append("")
            out.append('[%autowidth,options="header"]')
            out.append("|===")
            out.append("| 助记符 | group/op | 示例编码 | 汇编示例 | 操作")
        d = r["d"]
        out.append("| \x60%s\x60 | g%d / op 0x%02X | \x60%s\x60 | \x60%s\x60 | %s" %
                   (r["mn"], d["group"], d["op"], "0x%08X" % r["enc"], r["asm"],
                    adoc_escape(sem_of(r["mn"]))))
    out.append("|===")
    out.append("")
    out.append("flags2 保留（当前必须为 0）；预留 group 5–7 及未列出的 op 为 \x60UNDEFINED\x60。")
    out.append("")
    return "\n".join(out)


def class1_chapter(rows):
    out = []
    out.append("== 4. class 1：R3 浮点（146 条）")
    out.append("")
    out.append("=== 4.1 编码")
    out.append("")
    out.append("\x60\x60\x60")
    out.append(" 31    27 26    21 20    15 14      7 6  5 4  3   1 0")
    out.append("+--------+--------+--------+---------+----+----+-----+---+")
    out.append("|   rd   |  rs1   |  rs2   | funct8  |fmt |    class| 0 |")
    out.append("+--------+--------+--------+---------+----+----+-----+---+")
    out.append(" 31    26 25    20 19    14 13      6 5  4 3   1 0")
    out.append("")
    out.append("funct8 : bits[13:6] = group2[7:6] | op6[5:0]")
    out.append("fmt    : bits[5:4]（flags2 的浮点含义）")
    out.append("class  : bits[3:1] = 1")
    out.append("\x60\x60\x60")
    out.append("")
    out.append("浮点格式编号 \x60fmt\x60：0 = s(f32)、1 = d(f64)、2 = h(f16)、3 = bf(bf16)。")
    out.append("")
    out.append("=== 4.2 Decode")
    out.append("")
    out.append("\x60\x60\x60")
    out.append("integer d = UInt(word);")
    out.append("if d[0] != 0 or d[3:1] != 1 then UNDEFINED;")
    out.append("integer rd  = d[31:26];")
    out.append("integer rs1 = d[25:20];")
    out.append("integer rs2 = d[19:14];")
    out.append("integer funct8 = d[13:6];")
    out.append("integer group = funct8[7:6];")
    out.append("integer op    = funct8[5:0];")
    out.append("integer fmt   = d[5:4];")
    out.append("\x60\x60\x60")
    out.append("")
    out.append("=== 4.3 指令表")
    out.append("")
    out.append("统一寄存器文件：浮点操作数和结果都用 GPR（\x60X[d]\x60），格式由 \x60fmt\x60 与助记符后缀决定。")
    out.append("")
    cur_g = None
    for r in rows:
        if r["cls"] != 1:
            continue
        g = r["d"]["group"]
        if g != cur_g:
            if cur_g is not None:
                out.append("|===")
                out.append("")
            cur_g = g
            out.append("==== " + G1_NAME.get(g, "group %d" % g))
            out.append("")
            out.append('[%autowidth,options="header"]')
            out.append("|===")
            out.append("| 助记符 | group/op/fmt | 示例编码 | 汇编示例 | 操作")
        d = r["d"]
        out.append("| \x60%s\x60 | g%d / op 0x%02X / fmt %d | \x60%s\x60 | \x60%s\x60 | %s" %
                   (r["mn"], d["group"], d["op"], d["fmt"], "0x%08X" % r["enc"], r["asm"],
                    adoc_escape(sem_of(r["mn"]))))
    out.append("|===")
    out.append("")
    out.append("=== 4.4 转换与分类")
    out.append("")
    out.append("* \x60fcvt.<dst>.<src>\x60：\x60<dst>\x60 与 \x60<src>\x60 可以是 fp 格式（s/d/h/bf/e4m3/e5m2/ue5m3）或整数（w/wu/l/lu）。")
    out.append("  * fp↔fp：group 3，\x60op = 6×src + dst'\x60（src ≠ dst）。")
    out.append("  * 整数→fp：group 3，\x60op = 48 + 4×fmt + kind\x60（kind：w=0, wu=1, l=2, lu=3）。")
    out.append("  * fp→整数：group 2，\x60op = 8 + 4×fmt + kind\x60；向零取整，越界饱和。")
    out.append("* \x60fclass.<fmt>\x60：group 3，\x60op = 42 + fmt\x60；结果 10 位掩码（同 RISC-V FCLASS）：")
    out.append("  0 -inf、1 负规格化、2 负次正规、3 -0、4 +0、5 正次正规、6 正规格化、7 +inf、8 sNaN、9 qNaN。")
    out.append("* \x60fmin\x60/\x60fmax\x60：任一操作数为 NaN 时结果为 NaN。")
    out.append("")
    return "\n".join(out)


def class2_chapter(rows):
    out = []
    out.append("== 5. class 2：ALU / CSEL（13 条）")
    out.append("")
    out.append("=== 5.1 编码")
    out.append("")
    out.append("\x60\x60\x60")
    out.append(" 31    27 26    21 20 19 18  16 15            5 4  3   1 0")
    out.append("+--------+--------+----+------+---------------+----+-----+---+")
    out.append("|   rd   |  rs1   |sub |      payload 15 位       |class| 0 |")
    out.append("+--------+--------+----+------+---------------+----+-----+---+")
    out.append(" 31    26 25    20 19 18    15 14            4 3   1 0")
    out.append("")
    out.append("sub = 0（I-ALU）：funct4[18:15] + imm11[14:4]")
    out.append("sub = 1（CSEL/CMOV/CSELI）：funct2[18:17] + 12 位 + 保留")
    out.append("     csel  : rs2[16:11] + cr[10:7]")
    out.append("     cmov  : 保留/0[16:11] + cr[10:7]（源操作数在 rs1[25:20]）")
    out.append("     cseli : imm7[16:10] + cr[9:6]")
    out.append("class  = bits[3:1] = 2")
    out.append("\x60\x60\x60")
    out.append("")
    out.append("=== 5.2 Decode")
    out.append("")
    out.append("\x60\x60\x60")
    out.append("integer d = UInt(word);")
    out.append("if d[0] != 0 or d[3:1] != 2 then UNDEFINED;")
    out.append("integer rd  = d[31:26];")
    out.append("integer rs1 = d[25:20];")
    out.append("integer sub = d[19];")
    out.append("if sub == 0 then")
    out.append("    integer funct4 = d[18:15];")
    out.append("    integer imm11  = SignExtend(d[14:4], 11);")
    out.append("else")
    out.append("    integer funct2 = d[18:17];")
    out.append("    if funct2 == 0 then integer rs2 = d[16:11]; integer cr = d[10:7];")
    out.append("    if funct2 == 1 then integer cr = d[10:7];")
    out.append("    if funct2 == 2 then integer imm7 = SignExtend(d[16:10], 7); integer cr = d[9:6];")
    out.append("\x60\x60\x60")
    out.append("")
    out.append("=== 5.3 指令表")
    out.append("")
    out.append('[%autowidth,options="header"]')
    out.append("|===")
    out.append("| 助记符 | 字段 | 示例编码 | 汇编示例 | 操作")
    for r in rows:
        if r["cls"] != 2:
            continue
        d = r["d"]
        if d["sub"] == 0:
            fld = "I-ALU funct4=0x%X" % d["funct4"]
        else:
            fld = "CSEL funct2=%d" % d["funct2"]
        out.append("| \x60%s\x60 | %s | \x60%s\x60 | \x60%s\x60 | %s" %
                   (r["mn"], fld, "0x%08X" % r["enc"], r["asm"], adoc_escape(sem_of(r["mn"]))))
    out.append("|===")
    out.append("")
    out.append("I-ALU \x60funct4\x60：0 addi、1 addiw、7 slli、8 srli、9 srai、0xA andi、0xB ori、0xC xori、")
    out.append("0xE slti、0xF sltiu（0x2–0x6、0xD 预留）。\x60csel/cmov\x60 的条件是 \x60X[cr][0]\x60；")
    out.append("\x60cmov\x60 条件不成立时不改 \x60X[d]\x60。")
    out.append("")
    return "\n".join(out)


def class3_chapter(rows):
    out = []
    out.append("== 6. class 3：LOAD / STORE（13 条）")
    out.append("")
    out.append("=== 6.1 编码")
    out.append("")
    out.append("\x60\x60\x60")
    out.append(" 31    27 26    21 20    17 16            5 4  3   1 0")
    out.append("+--------+--------+--------+--------------+----+-----+---+")
    out.append("|   rd   |  rs1   | funct4 |    imm12       |class| 0 |")
    out.append("+--------+--------+--------+--------------+----+-----+---+")
    out.append(" 31    26 25    20 19    16 15            4 3   1 0")
    out.append("")
    out.append("funct4 : load 0 lb, 1 lbu, 2 lh, 3 lhu, 4 lw, 5 lwu, 6 ld, 7 ldp")
    out.append("         store 8 sb, 9 sh, 10 sw, 11 sd, 12 stp")
    out.append("imm12  : bits[15:4]，有符号，按访问宽度缩放（imm = imm12 × 访问字节数）")
    out.append("class  : bits[3:1] = 3")
    out.append("\x60\x60\x60")
    out.append("")
    out.append("=== 6.2 Decode")
    out.append("")
    out.append("\x60\x60\x60")
    out.append("integer d = UInt(word);")
    out.append("if d[0] != 0 or d[3:1] != 3 then UNDEFINED;")
    out.append("integer rd  = d[31:26];")
    out.append("integer rs1 = d[25:20];")
    out.append("integer funct4 = d[19:16];")
    out.append("integer imm12  = SignExtend(d[15:4], 12);")
    out.append("integer scale = (funct4 == 2 || funct4 == 3 || funct4 == 9) ? 1")
    out.append("              : (funct4 == 4 || funct4 == 5 || funct4 == 10) ? 2")
    out.append("              : 3;                       // 字节偏移 = imm12 << scale")
    out.append("\x60\x60\x60")
    out.append("")
    out.append("=== 6.3 指令表")
    out.append("")
    out.append("\x60ldp\x60 / \x60stp\x60 的 \x60rd\x60 必须为偶数（寄存器对 \x60rd\x60、\x60rd+1\x60，地址连续 8 字节）。")
    out.append("")
    out.append('[%autowidth,options="header"]')
    out.append("|===")
    out.append("| 助记符 | funct4 | 缩放 | 示例编码 | 汇编示例 | 操作")
    for r in rows:
        if r["cls"] != 3:
            continue
        d = r["d"]
        f4 = d["funct4"]
        scale = {0: "×1", 1: "×1", 2: "×2", 3: "×2", 4: "×4", 5: "×4",
                 6: "×8", 7: "×8", 8: "×1", 9: "×2", 10: "×4", 11: "×8",
                 12: "×8"}[f4]
        out.append("| \x60%s\x60 | %d | %s | \x60%s\x60 | \x60%s\x60 | %s" %
                   (r["mn"], f4, scale, "0x%08X" % r["enc"], r["asm"],
                    adoc_escape(sem_of(r["mn"]))))
    out.append("|===")
    out.append("")
    out.append("funct4 13–15 预留（UNDEFINED）。")
    out.append("")
    return "\n".join(out)


def class4_chapter(rows):
    out = []
    out.append("== 7. class 4：SYSTEM（16 条）")
    out.append("")
    out.append("=== 7.1 编码")
    out.append("")
    out.append("\x60\x60\x60")
    out.append(" 31    27 26 25 24      19 18    16 15            5 4  3   1 0")
    out.append("+--------+---+--+---------+--------+--------------+----+-----+---+")
    out.append("|   rd   |sub|        payload 21 位               |class| 0 |")
    out.append("+--------+---+--+---------+--------+--------------+----+-----+---+")
    out.append("")
    out.append("sub = 0（CSR）：rs1[24:19] + funct3[18:16] + csr12[15:4]")
    out.append("sub = 1（SYS/T-U）：funct3[24:22] + imm18[21:4]")
    out.append("class = bits[3:1] = 4")
    out.append("\x60\x60\x60")
    out.append("")
    out.append("=== 7.2 Decode")
    out.append("")
    out.append("\x60\x60\x60")
    out.append("integer d = UInt(word);")
    out.append("if d[0] != 0 or d[3:1] != 4 then UNDEFINED;")
    out.append("integer rd  = d[31:26];")
    out.append("integer sub = d[25];")
    out.append("if sub == 0 then")
    out.append("    integer rs1 = d[24:19]; integer funct3 = d[18:16]; integer csr = d[15:4];")
    out.append("else")
    out.append("    integer funct3 = d[24:22]; integer imm18 = d[21:4];")
    out.append("\x60\x60\x60")
    out.append("")
    out.append("=== 7.3 指令表")
    out.append("")
    out.append("\x60lu12i\x60 / \x60auipc\x60 的 \x60imm18\x60 是**有符号** 18 位（\x60SExt(imm18) << 12\x60 / \x60<< 11\x60）。")
    out.append("CSR 的 \x60csrrwi/csrrsi/csrrci\x60 用 \x60rs1\x60 字段承载 5 位零扩展立即数 \x60uimm5\x60。")
    out.append("")
    out.append('[%autowidth,options="header"]')
    out.append("|===")
    out.append("| 助记符 | 字段 | 示例编码 | 汇编示例 | 操作")
    for r in rows:
        if r["cls"] != 4:
            continue
        d = r["d"]
        if d["sub"] == 0:
            fld = "CSR funct3=%d" % d["funct3"]
        else:
            fld = "SYS funct3=%d imm18=0x%02X" % (d["funct3"], d["imm18"])
        out.append("| \x60%s\x60 | %s | \x60%s\x60 | \x60%s\x60 | %s" %
                   (r["mn"], fld, "0x%08X" % r["enc"], r["asm"], adoc_escape(sem_of(r["mn"]))))
    out.append("|===")
    out.append("")
    out.append("CSR \x60funct3\x60：0 csrrw、1 csrrwi、2 csrrs、3 csrrsi、4 csrrc、5 csrrci（6–7 预留）。")
    out.append("SYS/T-U \x60funct3\x60：0 lu12i、1 auipc、2 SYS（imm18 为系统操作号 0–7）；3–7 预留。")
    out.append("")
    return "\n".join(out)


def class5_chapter(rows):
    out = []
    out.append("== 8. class 5：BRANCH（14 条）")
    out.append("")
    out.append("=== 8.1 编码")
    out.append("")
    out.append("\x60\x60\x60")
    out.append(" 31    27 26    21 20    17 16            5 4  3   1 0")
    out.append("+--------+--------+--------+--------------+----+-----+---+")
    out.append("|  rs1   |  rs2   | funct4 |    off12       |class| 0 |")
    out.append("+--------+--------+--------+--------------+----+-----+---+")
    out.append(" 31    26 25    20 19    16 15            4 3   1 0")
    out.append("")
    out.append("funct4 : 0 beq, 1 bne, 2 blt, 3 bge, 4 bltu, 5 bgeu")
    out.append("         6 beqz, 7 bnez, 8 bltz, 9 bgez, 10 blez, 11 bgtz")
    out.append("         12 tbz, 13 tbnz")
    out.append("off12  : bits[15:4]，有符号，字节偏移 = off12 × 4（±8 KB）")
    out.append("class  : bits[3:1] = 5")
    out.append("\x60\x60\x60")
    out.append("")
    out.append("=== 8.2 Decode")
    out.append("")
    out.append("\x60\x60\x60")
    out.append("integer d = UInt(word);")
    out.append("if d[0] != 0 or d[3:1] != 5 then UNDEFINED;")
    out.append("integer rs1 = d[31:26];")
    out.append("integer rs2 = d[25:20];")
    out.append("integer funct4 = d[19:16];")
    out.append("integer offset = SignExtend(d[15:4], 12) << 2;")
    out.append("\x60\x60\x60")
    out.append("")
    out.append("=== 8.3 指令表")
    out.append("")
    out.append('[%autowidth,options="header"]')
    out.append("|===")
    out.append("| 助记符 | funct4 | 示例编码 | 汇编示例 | 操作")
    for r in rows:
        if r["cls"] != 5:
            continue
        d = r["d"]
        out.append("| \x60%s\x60 | %d | \x60%s\x60 | \x60%s\x60 | %s" %
                   (r["mn"], d["funct4"], "0x%08X" % r["enc"], r["asm"],
                    adoc_escape(sem_of(r["mn"]))))
    out.append("|===")
    out.append("")
    out.append("未跳转时 \x60PC = PC + 4\x60。funct4 14–15 预留（UNDEFINED）。")
    out.append("")
    return "\n".join(out)


def class6_chapter(rows):
    out = []
    out.append("== 9. class 6：JAL / JALR（2 条）")
    out.append("")
    out.append("=== 9.1 编码")
    out.append("")
    out.append("\x60\x60\x60")
    out.append(" 31    27 26 25 24                5 4  3   1 0")
    out.append("+--------+---+--+-----------------+----+-----+---+")
    out.append("|   rd   |sub|      payload 21 位  |class| 0 |")
    out.append("+--------+---+--+-----------------+----+-----+---+")
    out.append("")
    out.append("sub = 0（JAL）：off21[24:4]，有符号，字节偏移 = off21 × 4（±4 MB）")
    out.append("sub = 1（JALR）：rs1[24:19] + imm15[18:4]（±16 KB）")
    out.append("class = bits[3:1] = 6")
    out.append("\x60\x60\x60")
    out.append("")
    out.append("=== 9.2 Decode")
    out.append("")
    out.append("\x60\x60\x60")
    out.append("integer d = UInt(word);")
    out.append("if d[0] != 0 or d[3:1] != 6 then UNDEFINED;")
    out.append("integer rd  = d[31:26];")
    out.append("integer sub = d[25];")
    out.append("if sub == 0 then")
    out.append("    integer offset = SignExtend(d[24:4], 21) << 2;")
    out.append("else")
    out.append("    integer rs1 = d[24:19];")
    out.append("    integer imm = SignExtend(d[18:4], 15);")
    out.append("\x60\x60\x60")
    out.append("")
    out.append("=== 9.3 指令表")
    out.append("")
    out.append('[%autowidth,options="header"]')
    out.append("|===")
    out.append("| 助记符 | subop | 示例编码 | 汇编示例 | 操作")
    for r in rows:
        if r["cls"] != 6:
            continue
        d = r["d"]
        out.append("| \x60%s\x60 | %d | \x60%s\x60 | \x60%s\x60 | %s" %
                   (r["mn"], d["sub"], "0x%08X" % r["enc"], r["asm"],
                    adoc_escape(sem_of(r["mn"]))))
    out.append("|===")
    out.append("")
    out.append("[IMPORTANT]")
    out.append("====")
    out.append("\x60JAL\x60 / \x60JALR\x60 的 **\x60rd = 0\x60 表示不链接**（不写 r0），这是编码规则；")
    out.append("r0 本身仍是普通寄存器（没有硬连零寄存器）。")
    out.append("====")
    out.append("")
    return "\n".join(out)


PSEUDO = """== 10. 伪指令与别名

伪指令由汇编器展开成一条或多条真实指令（\x60_tools/check-pseudo-v13.py\x60 校验展开后的机器码一致）。

=== 10.1 分支 / 比较

| 伪指令 | 展开 |
|---|---|
| \x60bgt rs1, rs2, off\x60 | \x60blt rs2, rs1, off\x60（源码交换） |
| \x60ble rs1, rs2, off\x60 | \x60bge rs2, rs1, off\x60 |
| \x60bgtu rs1, rs2, off\x60 | \x60bltu rs2, rs1, off\x60 |
| \x60bleu rs1, rs2, off\x60 | \x60bgeu rs2, rs1, off\x60 |
| \x60fgt.<fmt> rd, rs1, rs2\x60 | \x60flt.<fmt> rd, rs2, rs1\x60 |
| \x60fge.<fmt> rd, rs1, rs2\x60 | \x60fle.<fmt> rd, rs2, rs1\x60 |
| \x60fne.<fmt> rd, rs1, rs2\x60 | \x60feq.<fmt> rd, rs1, rs2\x60 + \x60xori rd, rd, 1\x60 |

=== 10.2 跳转 / 调用

| 伪指令 | 展开 |
|---|---|
| \x60j off\x60 / \x60b off\x60 | \x60jal r0, off\x60（不链接） |
| \x60call off\x60 / \x60bl off\x60 | \x60jal r16, off\x60（r16 = ra） |
| \x60jr rs\x60 | \x60jalr r0, rs, 0\x60（不链接） |
| \x60ret\x60 | \x60jalr r0, r16, 0\x60 |
| \x60nop\x60 | \x60addi r0, r0, 0\x60 |

=== 10.3 浮点访存别名（统一寄存器文件）

| 伪指令 | 展开 |
|---|---|
| \x60fld fd, imm(rs)\x60 | \x60ld rd, imm(rs)\x60（fd 与 rd 同号） |
| \x60fsd fs, imm(rs)\x60 | \x60sd rs, imm(rs)\x60 |
| \x60flw\x60 / \x60fsw\x60 | \x60lw\x60 / \x60sw\x60 |
| \x60flh\x60 / \x60fsh\x60 | \x60lh\x60 / \x60sh\x60 |
| \x60flb8\x60 / \x60fsb8\x60 | \x60lb\x60 / \x60sb\x60 |
| \x60fmv.x.d rd, fs\x60 / \x60fmv.d.x fd, rs\x60 | \x60mv rd, rs\x60（位模式搬运） |
| \x60fmv.x.w\x60 / \x60fmv.w.x\x60 | \x60mv rd, rs\x60 |

=== 10.4 常量 / 地址

| 伪指令 | 展开 |
|---|---|
| \x60li rd, imm\x60 | \x60lu12i rd, hi; addi rd, rd, lo\x60（\x60hi = (imm + 0x800) >> 12\x60，\x60lo = imm - (hi << 12)\x60） |
| \x60la rd, sym\x60 | \x60auipc rd, %pcrel_hi(sym); addi rd, rd, %pcrel_lo\x60（PC 相对，2 条指令） |
| \x60mv rd, rs\x60 | 真实指令 \x60mv\x60（class 0 group 2） |
| \x60nop\x60 | \x60addi r0, r0, 0\x60 |

[NOTE]
====
\x60li\x60 **不能**用 \x60addi rd, r0, imm\x60 的捷径：r0 不是零寄存器，必须先 \x60lu12i rd, 0\x60
建立零基址（与 ABI 的 r63 约定无关，\x60li\x60 允许自由写 rd）。
====
"""

ABI = """== 11. ABI 摘要

（完整规定见 \x60docs/RM-ABI-v1.md\x60；这里只列与指令集相关的部分。）

=== 11.1 寄存器角色

| 寄存器 | ABI 名 | 角色 | 保存者 |
|---|---|---|---|
| r0–r7 | — | 通用 | 调用者 |
| r8–r14 | s0–s6 | callee-saved | 被调用者 |
| r15 | — | 通用 / 条件寄存器 c15 | 调用者 |
| r16 | ra | 返回地址 | 调用者 |
| r17 | tp | 线程指针（不变量） | 保留 |
| r18 | sp | 栈指针 | 被调用者 |
| r19 | s7 | callee-saved | 被调用者 |
| r20 | — | 通用 | 调用者 |
| r21–r28 | a0–a7 | 参数 / 返回值（r21 = 返回值，r28 = syscall 号） | 调用者 |
| r29–r36 | s8–s15 | callee-saved | 被调用者 |
| r37–r52 | t0–t15 | 临时 | 调用者 |
| r53 | — | 保留（实现用） | — |
| r54–r62 | — | 通用 | 调用者 |
| r63 | — | **软件零**（进程入口清零，代码只读） | 保留 |

* 条件寄存器 c0–c15 = r0–r15 的 bit 0。
* 参数寄存器 r21–r28（8 个）；syscall 号在 r28，参数 r21–r26。
* 没有独立 FP 寄存器：浮点参数/返回值也用 r21 起。

=== 11.2 栈与调用

* 栈向下增长，16 字节对齐；\x60sp = r18\x60。
* 返回地址 \x60ra = r16\x60（调用者保存，不压栈）。
* 结构体 / 大于寄存器的参数按 ABI 走栈。

=== 11.3 线程指针

\x60tp = r17\x60 是**不变量**：内核/线程库维护它，编译器既不分配也不保存。

=== 11.4 浮点与 long double

* \x60long double\x60 = \x60double\x60（64 位）；没有原生 f128。
* 不支持严格浮点（无 FP 状态/控制寄存器，\x60-frounding-math\x60 会被禁用）。
"""

RESERVED = """== 12. 编码空间与预留

=== 12.1 class 与 group 预留

| 位置 | 当前使用 | 预留用途 |
|---|---|---|
| class 7 | 未用 | 新格式指令族（批量内存、指针/安全扩展、调试等） |
| class 0 group 0 | op 0x00–0x1E | 0x1F 及新的高位乘/位域/饱和扩展 |
| class 0 group 1 | op 0x00–0x18 | 0x19–0x1F：位域/clmul/crc/更多位操作 |
| class 0 group 2 | op 0x00–0x08 | 0x09–0x1F：更多一元（abs、bswap、sextw…） |
| class 0 group 3 | op 0x00–0x0A | 0x0B–0x1F：带缩放的索引访存变体 |
| class 0 group 4 | op 0x00–0x13 | 0x14–0x1F：更多原子操作（LR/SC 对等） |
| class 0 group 5–7 | 未用 | 原子扩展 / 打包 SIMD-in-GPR / 位与加密扩展 |
| class 1 group 0 | op 0x00–0x13 | 0x14–0x3F：fround/fmod 等 |
| class 1 group 1 | op 0x00–0x03 | 0x04–0x3F：带舍入/饱和的 FMA |
| class 1 group 2 | op 0x00–0x02、0x08–0x17 | 更多比较 / 转换 |
| class 1 group 3 | op 0x00–0x2D、0x30–0x3F（见 §4.4） | 新格式转换 / 扩展 fclass |
| class 2 | I-ALU funct4 0–9；CSEL funct2 0–2 | I-ALU 0xA–0xF；CSEL funct2 3 |
| class 3 | funct4 0–12 | 13–15：新宽度/新成对形式 |
| class 4 | CSR funct3 0–5；SYS/T-U funct3 0–2 | CSR funct3 6–7；SYS/T-U funct3 3–7 |
| class 5 | funct4 0–13 | 14–15：新条件 |
| class 6 | subop 0–1 | 无预留位 |
| 64 位空间 | bit0 = 1 | 向量/矩阵等更大扩展 |

=== 12.2 扩展规则

1. 加指令前先查预留表，**优先使用该族的预留槽**（保持布局一致）；
2. 预留槽用尽才考虑 class 7；
3. 更大扩展（向量/协处理器）走 64 位空间；
4. 每次新增都必须更新预留表并加测试向量（\x60RM-Test-Vectors-v13.csv\x60 + \x60check-encodings-v13.py\x60）。
"""

DIFFS = """== 附录 A：与编码规范 v1.3.1 文字表格的差异

本手册的编码取自 \x60RM-Test-Vectors-v13.csv\x60（实现与向量：300 条，\x60check-encodings-v13.py\x60
全过）。\x60docs/RM-编码规范-v1.md\x60 的**文字表格**在以下几处与实现不一致，以本手册为准
（建议下次修订规范时同步）：

| # | 位置 | 规范文字 | 实际（向量/实现） |
|---|---|---|---|
| 1 | class 0 指令数 | §2 写 69 个 | **96 条** |
| 2 | class 1 指令数 | §2 写 137 个 | **146 条** |
| 3 | \x60divu\x60 / \x60remu\x60 | §3.1 未列入 group 0 的 0–0x0F；group 2 写 0–6 | class 0 **group 2 op 0x07 / 0x08** |
| 4 | \x60mulh\x60 / \x60mulhsu\x60 / \x60mulhu\x60 | §A.4 写 group 0 op 0x10–0x1F 预留 | group 0 **op 0x1A / 0x1B / 0x1C** |
| 5 | \x60minu\x60 / \x60maxu\x60 | §A.3 未列 | group 0 **op 0x1D / 0x1E** |
| 6 | W 变体（addw…remuw） | §A.4 写 group 0 op 0x10–0x1F 预留 | group 0 **op 0x10–0x19** |
| 7 | 位操作（pack/packh/bset/bseti/bclr/bclri/binv/binvi/bext/bexti） | §3.1 group 1 写 0–0x0E，0x0F–0x1F 预留 | group 1 **op 0x0F–0x18**（pack=0x0F、packh=0x10、bclr=0x11、bclri=0x12、binv=0x13、binvi=0x14、bset=0x15、bseti=0x16、bext=0x17、bexti=0x18） |
| 8 | 浮点算术（fsgnj/fsgnjn/fsgnjx/fsqrt） | §3.2 写 6 sgnj、7 sgnjn、8 sgnjx、9 sqrt | **0x10 fsgnj、0x11 fsgnjn、0x12 fsgnjx、0x13 fsqrt**（op 4 未用；min=5、max=6 一致） |
| 9 | AMO / CAS | §3.1 把 cas.d/cas.w 列在 group 5 | **都在 group 4**：amoadd.d=0x00 … amomaxu.w=0x11、cas.d=0x12、cas.w=0x13（group 5 未用） |

> 其余（class 2 的 I-ALU/CSEL funct、class 3 的 funct4、class 4 的 CSR/SYS funct3、
> class 5 的 funct4、class 6 的 subop、FP 格式编号 s=0/d=1/h=2/bf=3、fp↔fp 转换的
> op 分配）与规范一致。
"""


def appendix_table(rows):
    out = []
    out.append("== 附录 B：完整编码表")
    out.append("")
    out.append("按 class 排序（示例编码的寄存器约定：rd = r8、rs1 = r9、rs2 = r10；")
    out.append("偏移 = +16 字节；条件寄存器 = c1）。")
    out.append("")
    out.append('[%autowidth,options="header"]')
    out.append("|===")
    out.append("| 助记符 | class | 编码 | 汇编示例 | 操作")
    for r in rows:
        out.append("| \x60%s\x60 | %d | \x60%s\x60 | \x60%s\x60 | %s" %
                   (r["mn"], r["cls"], "0x%08X" % r["enc"], r["asm"],
                    adoc_escape(sem_of(r["mn"]))))
    out.append("|===")
    out.append("")
    return "\n".join(out)


def history():
    return """== 附录 C：版本历史

* **v1.3.1（2026-12-14）**：按编码规范 v1.3.1 重写；300 条指令、4 位主操作码、
  class 在 bits[3:1]。原 v0.1（7 位主操作码、416 条）编码全部作废。
* v0.1（2026-11-30）：初版（已过时）。
"""


def gen_manual(rows):
    parts = []
    parts.append(PREFACE.format(rev=REV, date=DATE))
    parts.append(MODEL)
    parts.append(ENCODING)
    parts.append(class0_chapter(rows))
    parts.append(class1_chapter(rows))
    parts.append(class2_chapter(rows))
    parts.append(class3_chapter(rows))
    parts.append(class4_chapter(rows))
    parts.append(class5_chapter(rows))
    parts.append(class6_chapter(rows))
    parts.append(PSEUDO)
    parts.append(ABI)
    parts.append(RESERVED)
    parts.append(DIFFS)
    parts.append(appendix_table(rows))
    parts.append(history())
    return "\n".join(parts)


def gen_table(rows):
    out = []
    out.append("= RM 完整编码表")
    out.append(":doctype: book")
    out.append(":revnumber: %s" % REV)
    out.append(":revdate: %s" % DATE)
    out.append(":toc: left")
    out.append(":toclevels: 2")
    out.append(":lang: zh-CN")
    out.append("")
    out.append("本表由 \x60_tools/gen-isa-manual.py\x60 从 \x60RM-Test-Vectors-v13-full.csv\x60 生成，")
    out.append("与 \x60RM-ISA-Manual.adoc\x60 附录 B 同源。语义记号见手册 §0。")
    out.append("")
    out.append("NOTE: 示例统一取 rd = r8、rs1 = r9、rs2 = r10、imm = 16、偏移 = +16 字节、条件寄存器 = c1。")
    out.append("")
    out.append('[%autowidth,options="header"]')
    out.append("|===")
    out.append("| 助记符 | class | 编码 | 汇编示例 | 操作")
    for r in rows:
        out.append("| \x60%s\x60 | %d | \x60%s\x60 | \x60%s\x60 | %s" %
                   (r["mn"], r["cls"], "0x%08X" % r["enc"], r["asm"],
                    adoc_escape(sem_of(r["mn"]))))
    out.append("|===")
    out.append("")
    return "\n".join(out)


def main():
    rows = load_rows()
    if len(rows) != 300:
        raise SystemExit("expected 300 vectors, got %d" % len(rows))
    for r in rows:
        sem_of(r["mn"])
    OUT_MANUAL.write_text(gen_manual(rows) + "\n", encoding="utf-8")
    OUT_TABLE.write_text(gen_table(rows) + "\n", encoding="utf-8")
    print("wrote %s (%d lines)" % (OUT_MANUAL, len(OUT_MANUAL.read_text(encoding="utf-8").splitlines())))
    print("wrote %s (%d lines)" % (OUT_TABLE, len(OUT_TABLE.read_text(encoding="utf-8").splitlines())))


if __name__ == "__main__":
    main()
