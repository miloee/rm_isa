#!/usr/bin/env node
//===- gen-rm-instrs.mjs - RM v1.3 instruction table generator -------------===//
//
// 从 RM-Test-Vectors-v13-full.csv 生成 RMInstrInfo.td。
//
// 生成器自检（任何一条失败都会以非零状态退出，绝不“假装通过”）：
//   1. bit0 == 0、class 列 == encoding 的 bits[3:1]；
//   2. 每条指令按 v1.3 布局从 operands 重新拼出指令字，必须与 CSV encoding 完全一致；
//   3. 固定字段（funct/subop/格式）与助记符语义一致（例如 fadd.d 的 flags2 必须是 1）；
//   4. 300 条编码互不重复。
//
// 用法: node gen-rm-instrs.mjs [csv] [out.td]
//===----------------------------------------------------------------------===//

import { readFileSync, writeFileSync } from "node:fs";

const CSV = process.argv[2] || "D:/dsh_workspace/RM-Test-Vectors-v13-full.csv";
const OUT = process.argv[3] || "D:/dsh_workspace/llvm-target/RM-mc/RMInstrInfo.td";

const errors = [];
const fail = (mn, msg) => errors.push(mn + ": " + msg);

// ---------------------------------------------------------------- CSV ------
function parseCsvLine(line) {
  const out = [];
  let cur = "";
  let quoted = false;
  for (let i = 0; i < line.length; i++) {
    const ch = line[i];
    if (quoted) {
      if (ch === '"') {
        if (line[i + 1] === '"') { cur += '"'; i++; } else quoted = false;
      } else cur += ch;
    } else if (ch === '"') quoted = true;
    else if (ch === ",") { out.push(cur); cur = ""; }
    else cur += ch;
  }
  out.push(cur);
  return out;
}

const lines = readFileSync(CSV, "utf8").split("\n").filter((l) => l.trim());
const header = parseCsvLine(lines[0]);
const rows = lines.slice(1).map((l) => {
  const c = parseCsvLine(l);
  const r = Object.fromEntries(header.map((h, i) => [h, c[i] ?? ""]));
  r.encoding = parseInt(r.encoding, 16) >>> 0;
  r.class = Number(r.class);
  return r;
});
if (rows.length === 0) throw new Error("empty csv: " + CSV);

// ------------------------------------------------------- bit helpers -------
const S = (w, hi, lo) => (w >>> lo) & ((1 << (hi - lo + 1)) - 1);

// ----------------------------------------------------------- operands ------
const ABI = { ra: 16, fp: 17, sp: 18, gp: 19, tp: 20 };
for (let i = 0; i < 8; i++) ABI["a" + i] = 21 + i;
for (let i = 0; i < 15; i++) ABI["t" + i] = 29 + i;
for (let i = 0; i < 16; i++) ABI["s" + i] = 44 + i;
ABI.t15 = 60; ABI.t16 = 61; ABI.t17 = 62;

function isReg(t) {
  t = t.trim();
  if (ABI[t] !== undefined) return true;
  return /^(?:[rf]\d+|c\d+)$/.test(t);
}
function regNum(t) {
  t = t.trim();
  if (ABI[t] !== undefined) return ABI[t];
  let m = /^[rf](\d+)$/.exec(t);
  if (m) return Number(m[1]);
  m = /^c(\d+)$/.exec(t);
  if (m) return Number(m[1]);
  throw new Error("bad register: " + t);
}
function evalInt(t) {
  t = t.trim();
  const m = /^([+-]?)(0x[0-9a-fA-F]+|\d+)$/.exec(t);
  if (!m) return null;
  const v = /^0x/i.test(m[2]) ? parseInt(m[2].slice(2), 16) : parseInt(m[2], 10);
  return m[1] === "-" ? -v : v;
}

function splitAsm(asm) {
  const sp = asm.indexOf(" ");
  if (sp < 0) return { mn: asm.trim(), ops: [] };
  const mn = asm.slice(0, sp).trim();
  let rest = asm.slice(sp + 1).trim();
  if (!rest) return { mn, ops: [] };
  const ops = [];
  let cur = "";
  let depth = 0;
  for (const ch of rest) {
    if (ch === "(") depth++;
    if (ch === ")") depth--;
    if (ch === "," && depth === 0) { ops.push(cur.trim()); cur = ""; }
    else cur += ch;
  }
  if (cur.trim()) ops.push(cur.trim());
  return { mn, ops };
}

function classify(t) {
  t = t.trim();
  let m = /^(\S*)\((\S+)\)$/.exec(t);
  if (m && isReg(m[2])) {
    const inner = m[1].trim();
    if (inner === "") return { kind: "mem", imm: 0, base: regNum(m[2]), raw: t };
    const v = evalInt(inner);
    if (v === null) throw new Error("bad memory offset: " + t);
    return { kind: "mem", imm: v, base: regNum(m[2]), raw: t };
  }
  if (/^\(.*\)$/.test(t)) {
    const inner = t.slice(1, -1).trim();
    if (isReg(inner)) return { kind: "mem0", base: regNum(inner), raw: t };
  }
  if (isReg(t)) return { kind: "reg", reg: regNum(t), raw: t };
  const v = evalInt(t);
  if (v !== null) return { kind: "imm", val: v, raw: t };
  throw new Error("bad operand: " + t);
}

// ------------------------------------------------------- format checks -----
const FP_FMT = { s: 0, d: 1, h: 2, bf: 3, e4m3: 4, e5m2: 5, ue5m3: 6 };
function fpFmtOf(mn) {
  const m = /^(?:f[a-z]+|fcvt|fclass)\.(e4m3|e5m2|ue5m3|bf|s|d|h)(?:\.(?:e4m3|e5m2|ue5m3|bf|s|d|h|w|wu|l|lu))?$/.exec(mn);
  if (!m) return null;
  return FP_FMT[m[1]] !== undefined ? FP_FMT[m[1]] : null;
}
const LOAD_FUNCT = { lb: 0, lbu: 1, lh: 2, lhu: 3, lw: 4, lwu: 5, ld: 6, ldp: 7 };
const STORE_FUNCT = { sb: 8, sh: 9, sw: 10, sd: 11, stp: 12 };
const FUNCT_SCALE = { 0: 1, 1: 1, 2: 2, 3: 2, 4: 4, 5: 4, 6: 8, 7: 8, 8: 1, 9: 2, 10: 4, 11: 8, 12: 8 };
const CSR_FUNCT = { csrrw: 0, csrrwi: 1, csrrs: 2, csrrsi: 3, csrrc: 4, csrrci: 5 };
const SYS_FUNCT = { ecall: 0, ebreak: 1, wfi: 2, fence: 3, "fence.i": 4, pause: 5, rdcycle: 6, rdtime: 7 };
const U_FUNCT = { lu12i: 0, auipc: 1 };
const B2_FUNCT = { beq: 0, bne: 1, blt: 2, bge: 3, bltu: 4, bgeu: 5 };
const B1_FUNCT = { beqz: 6, bnez: 7, bltz: 8, bgez: 9, blez: 10, bgtz: 11 };
const BT_FUNCT = { tbz: 12, tbnz: 13 };

const NAME = (mn) => mn.toUpperCase().replace(/\./g, "_");
const hex = (v) => "0x" + (v >>> 0).toString(16).toUpperCase();

// Cross-check the funct8 of fp conversions / fclass against the documented
// v1.3.1 appendix-B layout (formats live in funct8, flags2 is 0).
const INT_KIND = { w: 0, wu: 1, l: 2, lu: 3 };
function checkFpOpcode(mn, funct8) {
  const parts = mn.split(".");
  const group = funct8 >> 6;
  const op = funct8 & 63;
  if (parts[0] === "fclass") {
    const fmt = FP_FMT[parts[1]];
    if (fmt === undefined) { fail(mn, "fclass format unknown"); return; }
    if (group !== 3) fail(mn, "fclass must live in fp group 3, got group " + group);
    if (op !== 42 + fmt) fail(mn, "fclass op should be " + (42 + fmt) + ", got " + op);
    return;
  }
  const dst = parts[1];
  const src = parts[2];
  if (dst === undefined || src === undefined) { fail(mn, "malformed fcvt mnemonic"); return; }
  if (INT_KIND[dst] !== undefined) {
    // fp -> int: group 2, op = 8 + fmt(src)*4 + kind(dst)
    if (group !== 2) fail(mn, "fp->int conversion must live in fp group 2, got group " + group);
    const fmt = FP_FMT[src];
    if (fmt === undefined) { fail(mn, "fcvt source format unknown: " + src); return; }
    const want = 8 + fmt * 4 + INT_KIND[dst];
    if (op !== want) fail(mn, "fp->int op should be " + want + ", got " + op);
  } else if (INT_KIND[src] !== undefined) {
    // int -> fp: group 3, op = 48 + fmt(dst)*4 + kind(src)
    if (group !== 3) fail(mn, "int->fp conversion must live in fp group 3, got group " + group);
    const fmt = FP_FMT[dst];
    if (fmt === undefined) { fail(mn, "fcvt dest format unknown: " + dst); return; }
    const want = 48 + fmt * 4 + INT_KIND[src];
    if (op !== want) fail(mn, "int->fp op should be " + want + ", got " + op);
  } else {
    // fp -> fp: group 3, op = 6*src + (dst > src ? dst-1 : dst)
    if (group !== 3) fail(mn, "fp->fp conversion must live in fp group 3, got group " + group);
    const sfmt = FP_FMT[src], dfmt = FP_FMT[dst];
    if (sfmt === undefined || dfmt === undefined) { fail(mn, "fcvt fp format unknown"); return; }
    if (sfmt === dfmt) fail(mn, "fcvt with identical src/dst format");
    const want = 6 * sfmt + (dfmt > sfmt ? dfmt - 1 : dfmt);
    if (op !== want) fail(mn, "fp->fp op should be " + want + ", got " + op);
  }
}

// --------------------------------------------------------- per-row build ---
const seen = new Map();
const defs = [];
const notes = [];

function expect(mn, desc, got, want) {
  if (got !== want) fail(mn, desc + " mismatch: encoding says " + got + ", expected " + want);
}

for (const row of rows) {
  const mn = row.mnemonic;
  const w = row.encoding;
  const cls = row.class;
  try {
    // ---- global invariants
    if ((w & 1) !== 0) fail(mn, "bit0 (length bit) is 1, expected 0 for 32-bit scalar");
    expect(mn, "class bits[3:1]", S(w, 3, 1), cls);
    const { ops: rawOps } = splitAsm(row.assembly);
    const ops = rawOps.map(classify);

    let defText = null;
    let encCheck = 0; // recomputed word

    const regAt = (i) => {
      if (!ops[i] || ops[i].kind !== "reg") { fail(mn, "operand " + i + " is not a register: " + rawOps[i]); return 0; }
      return ops[i].reg;
    };
    const immAt = (i) => {
      if (!ops[i] || ops[i].kind !== "imm") { fail(mn, "operand " + i + " is not an immediate: " + rawOps[i]); return 0; }
      return ops[i].val;
    };

    if (cls === 0 || cls === 1) {
      // R3 family: funct8[13:6] flags2[5:4]
      const funct8 = S(w, 13, 6);
      const flags = S(w, 5, 4);
      if (cls === 0) {
        expect(mn, "class 0 flags2 (must be 0)", flags, 0);
      } else if (mn.startsWith("fcvt") || mn.startsWith("fclass")) {
        // conversions/classification put the formats in funct8, flags2 stays 0 (appendix B)
        expect(mn, "class 1 flags2 (conversion must be 0)", flags, 0);
        checkFpOpcode(mn, funct8);
      } else {
        const f = fpFmtOf(mn);
        if (f === null) fail(mn, "class 1 mnemonic has no recognizable fp format suffix");
        else expect(mn, "class 1 flags2 (fp format)", flags, f);
      }
      const fam = (funct8 >> 5) & 7;
      if (ops.length === 3 && ops[2].kind === "mem") {
        // AMO / CAS: rd, rs2(value), (rs1 address)
        const rd = regAt(0), rs2 = regAt(1), rs1 = ops[2].base;
        expect(mn, "rd", S(w, 31, 26), rd);
        expect(mn, "rs2", S(w, 19, 14), rs2);
        expect(mn, "rs1", S(w, 25, 20), rs1);
        encCheck = (cls << 1) | (rd << 26) | (rs1 << 20) | (rs2 << 14) | (funct8 << 6) | (flags << 4);
        defText = "def " + NAME(mn) + " : RM_R3Mem<" + cls + ", " + hex(funct8) + ", " + flags +
          ", (outs GPR:$rd), (ins GPR:$rs2, GPR:$rs1), \"" + mn + " $rd, $rs2, (${rs1})\">;";
      } else if (ops.length === 3 && ops[2].kind === "imm") {
        // R2I: rd, rs1, imm6 in rs2 field
        const rd = regAt(0), rs1 = regAt(1), imm = immAt(2);
        expect(mn, "rd", S(w, 31, 26), rd);
        expect(mn, "rs1", S(w, 25, 20), rs1);
        expect(mn, "imm6 (rs2 field)", S(w, 19, 14), imm & 63);
        encCheck = (cls << 1) | (rd << 26) | (rs1 << 20) | ((imm & 63) << 14) | (funct8 << 6) | (flags << 4);
        defText = "def " + NAME(mn) + " : RM_R2I<" + cls + ", " + hex(funct8) + ", " + flags +
          ", (outs GPR:$rd), (ins GPR:$rs1, uimm6:$imm), \"" + mn + " $rd, $rs1, $imm\">;";
      } else if (ops.length === 3) {
        // R3: rd, rs1, rs2
        const rd = regAt(0), rs1 = regAt(1), rs2 = regAt(2);
        expect(mn, "rd", S(w, 31, 26), rd);
        expect(mn, "rs1", S(w, 25, 20), rs1);
        expect(mn, "rs2", S(w, 19, 14), rs2);
        encCheck = (cls << 1) | (rd << 26) | (rs1 << 20) | (rs2 << 14) | (funct8 << 6) | (flags << 4);
        defText = "def " + NAME(mn) + " : RM_R3<" + cls + ", " + hex(funct8) + ", " + flags +
          ", (outs GPR:$rd), (ins GPR:$rs1, GPR:$rs2), \"" + mn + " $rd, $rs1, $rs2\">;";
      } else if (ops.length === 2) {
        // R2: rd, rs1; rs2 field forced to 0
        const rd = regAt(0), rs1 = regAt(1);
        expect(mn, "rd", S(w, 31, 26), rd);
        expect(mn, "rs1", S(w, 25, 20), rs1);
        expect(mn, "rs2 field (must be 0 for R2 form)", S(w, 19, 14), 0);
        encCheck = (cls << 1) | (rd << 26) | (rs1 << 20) | (funct8 << 6) | (flags << 4);
        defText = "def " + NAME(mn) + " : RM_R2<" + cls + ", " + hex(funct8) + ", " + flags +
          ", (outs GPR:$rd), (ins GPR:$rs1), \"" + mn + " $rd, $rs1\">;";
      } else {
        fail(mn, "class 0/1 with unexpected operand count " + ops.length);
      }
      if (cls === 0 && fam > 5) notes.push(mn + ": integer funct group " + fam + " (beyond documented groups 0-5)");
      if (cls === 1 && fam === 3 && (funct8 & 63) > 0x4b) notes.push(mn + ": fp funct op beyond documented 0x4B");
    } else if (cls === 2) {
      const subop = S(w, 19, 19);
      const funct2 = S(w, 18, 17);
      const funct4 = S(w, 18, 15);
      if (ops.length === 4 && ops[3].kind === "reg") {
        // CSEL / CSELI
        const cr = ops[3].reg;
        if (ops[2].kind === "imm") {
          expect(mn, "subop (cseli)", subop, 1);
          expect(mn, "funct2 (cseli)", funct2, 2);
          const rd = regAt(0), rs1 = regAt(1), imm = immAt(2);
          expect(mn, "rd", S(w, 31, 26), rd);
          expect(mn, "rs1", S(w, 25, 20), rs1);
          expect(mn, "imm7", S(w, 16, 10), imm & 127);
          expect(mn, "cr", S(w, 9, 6), cr);
          expect(mn, "reserved bits[5:4]", S(w, 5, 4), 0);
          encCheck = (2 << 1) | (rd << 26) | (rs1 << 20) | (1 << 19) | (2 << 17) |
            ((imm & 127) << 10) | (cr << 6);
          defText = "def " + NAME(mn) + " : RM_CSELI<(outs GPR:$rd), (ins GPR:$rs1, uimm7:$imm, CReg:$cr), \"" +
            mn + " $rd, $rs1, $imm, $cr\">;";
        } else {
          expect(mn, "subop (csel)", subop, 1);
          expect(mn, "funct2 (csel)", funct2, 0);
          const rd = regAt(0), rs1 = regAt(1), rs2 = regAt(2);
          expect(mn, "rd", S(w, 31, 26), rd);
          expect(mn, "rs1", S(w, 25, 20), rs1);
          expect(mn, "rs2", S(w, 16, 11), rs2);
          expect(mn, "cr", S(w, 10, 7), cr);
          expect(mn, "reserved bits[6:4]", S(w, 6, 4), 0);
          encCheck = (2 << 1) | (rd << 26) | (rs1 << 20) | (1 << 19) |
            ((rs2 & 63) << 11) | (cr << 7);
          defText = "def " + NAME(mn) + " : RM_CSEL<(outs GPR:$rd), (ins GPR:$rs1, GPR:$rs2, CReg:$cr), \"" +
            mn + " $rd, $rs1, $rs2, $cr\">;";
        }
      } else if (ops.length === 3 && ops[2].kind === "reg") {
        // CMOV
        expect(mn, "subop (cmov)", subop, 1);
        expect(mn, "funct2 (cmov)", funct2, 1);
        const rd = regAt(0), rs1 = regAt(1), cr = ops[2].reg;
        expect(mn, "rd", S(w, 31, 26), rd);
        expect(mn, "rs1", S(w, 25, 20), rs1);
        expect(mn, "reserved bits[16:11]", S(w, 16, 11), 0);
        expect(mn, "cr", S(w, 10, 7), cr);
        expect(mn, "reserved bits[6:4]", S(w, 6, 4), 0);
        encCheck = (2 << 1) | (rd << 26) | (rs1 << 20) | (1 << 19) | (1 << 17) | (cr << 7);
        defText = "def " + NAME(mn) + " : RM_CMOV<(outs GPR:$rd), (ins GPR:$rs1, CReg:$cr), \"" +
          mn + " $rd, $rs1, $cr\">;";
      } else if (ops.length === 3 && ops[2].kind === "imm") {
        // I-ALU
        expect(mn, "subop (i-alu)", subop, 0);
        const rd = regAt(0), rs1 = regAt(1), imm = immAt(2);
        expect(mn, "rd", S(w, 31, 26), rd);
        expect(mn, "rs1", S(w, 25, 20), rs1);
        expect(mn, "imm11", S(w, 14, 4), imm & 2047);
        encCheck = (2 << 1) | (rd << 26) | (rs1 << 20) | (funct4 << 15) | ((imm & 2047) << 4);
        defText = "def " + NAME(mn) + " : RM_I<" + hex(funct4) +
          ", (outs GPR:$rd), (ins GPR:$rs1, simm11:$imm), \"" + mn + " $rd, $rs1, $imm\">;";
      } else {
        fail(mn, "class 2 with unexpected operand shape");
      }
    } else if (cls === 3) {
      const funct = S(w, 19, 16);
      const scale = FUNCT_SCALE[funct];
      const isStore = funct >= 8;
      if (scale === undefined) { fail(mn, "class 3 reserved funct " + funct); continue; }
      const wantFunct = (isStore ? STORE_FUNCT : LOAD_FUNCT)[mn];
      if (wantFunct === undefined) fail(mn, "class 3 mnemonic not in load/store funct table");
      else expect(mn, "load/store funct", funct, wantFunct);
      if (ops.length !== 2 || ops[1].kind !== "mem") { fail(mn, "class 3 expects 'val, imm(base)'"); continue; }
      const rd = regAt(0);
      const mem = ops[1];
      expect(mn, "rd field", S(w, 31, 26), rd);
      expect(mn, "base register", S(w, 25, 20), mem.base);
      if (mem.imm % scale !== 0) fail(mn, "offset " + mem.imm + " is not a multiple of access size " + scale);
      expect(mn, "scaled imm12", S(w, 15, 4), (mem.imm / scale) & 4095);
      encCheck = (3 << 1) | (rd << 26) | (mem.base << 20) | (funct << 16) | (((mem.imm / scale) & 4095) << 4);
      const memOp = "memimm" + scale;
      defText = isStore
        ? "def " + NAME(mn) + " : RM_STORE<" + hex(funct) + ", (ins " + memOp + ":$imm, GPR:$rs1, GPR:$rd), \"" +
          mn + " $rd, ${imm}(${rs1})\">;"
        : "def " + NAME(mn) + " : RM_LOAD<" + hex(funct) + ", (outs GPR:$rd), (ins " + memOp + ":$imm, GPR:$rs1), \"" +
          mn + " $rd, ${imm}(${rs1})\">;";
    } else if (cls === 4) {
      const subop = S(w, 25, 25);
      if (ops.length === 0) {
        // SYS
        expect(mn, "subop (sys)", subop, 1);
        const funct3 = S(w, 24, 22);
        const imm18 = S(w, 21, 4);
        expect(mn, "rd field (must be 0)", S(w, 31, 26), 0);
        const want = SYS_FUNCT[mn];
        if (want === undefined) fail(mn, "unknown system instruction");
        else { expect(mn, "sys funct3", funct3, 2); expect(mn, "sys imm18", imm18, want); }
        encCheck = (4 << 1) | (1 << 25) | (funct3 << 22) | (imm18 << 4);
        defText = "def " + NAME(mn) + " : RM_SYS<" + funct3 + ", " + imm18 + ", \"" + mn + "\">;";
      } else if (ops.length === 3) {
        // CSR: rd, csr, rs1 (the "i" variants encode zimm in the rs1 field)
        expect(mn, "subop (csr)", subop, 0);
        const funct3 = S(w, 18, 16);
        const rd = regAt(0), csr = immAt(1);
        const src = ops[2];
        const zimm = src.kind === "reg" ? src.reg : src.val;
        expect(mn, "rd", S(w, 31, 26), rd);
        expect(mn, "csr12", S(w, 15, 4), csr & 4095);
        expect(mn, "rs1/zimm field", S(w, 24, 19), zimm & 63);
        const want = CSR_FUNCT[mn];
        if (want === undefined) fail(mn, "unknown csr instruction");
        else expect(mn, "csr funct3", funct3, want);
        encCheck = (4 << 1) | (rd << 26) | ((zimm & 63) << 19) | (funct3 << 16) | ((csr & 4095) << 4);
        const isImmForm = mn.endsWith("i");
        defText = "def " + NAME(mn) + " : RM_CSR<" + funct3 + ", (outs GPR:$rd), (ins csr12:$csr, " +
          (isImmForm ? "zimm6" : "GPR") + ":$rs1), \"" + mn + " $rd, $csr, $rs1\">;";
      } else if (ops.length === 2) {
        // U: lu12i / auipc
        expect(mn, "subop (u)", subop, 1);
        const funct3 = S(w, 24, 22);
        const rd = regAt(0), imm18 = immAt(1);
        expect(mn, "rd", S(w, 31, 26), rd);
        expect(mn, "imm18", S(w, 21, 4), imm18 & 0x3ffff);
        const want = U_FUNCT[mn];
        if (want === undefined) fail(mn, "unknown U instruction");
        else expect(mn, "U funct3", funct3, want);
        encCheck = (4 << 1) | (rd << 26) | (1 << 25) | (funct3 << 22) | ((imm18 & 0x3ffff) << 4);
        defText = "def " + NAME(mn) + " : RM_U<" + funct3 +
          ", (outs GPR:$rd), (ins uimm18:$imm18), \"" + mn + " $rd, $imm18\">;";
      } else {
        fail(mn, "class 4 with unexpected operand count " + ops.length);
      }
    } else if (cls === 5) {
      const funct = S(w, 19, 16);
      const off = immAt(ops.length - 1);
      expect(mn, "branch offset (scaled /4)", S(w, 15, 4) * 4, off);
      if (off % 4 !== 0) fail(mn, "branch offset " + off + " is not 4-byte aligned");
      if (ops.length === 3 && ops[1].kind === "reg") {
        // B2
        const want = B2_FUNCT[mn];
        if (want === undefined) fail(mn, "class 5 (B2 shape) mnemonic not in B2 table");
        else expect(mn, "B2 funct", funct, want);
        const rs1 = regAt(0), rs2 = regAt(1);
        expect(mn, "rs1", S(w, 31, 26), rs1);
        expect(mn, "rs2", S(w, 25, 20), rs2);
        encCheck = (5 << 1) | (rs1 << 26) | (rs2 << 20) | (funct << 16) | (((off / 4) & 4095) << 4);
        defText = "def " + NAME(mn) + " : RM_B2<" + hex(funct) +
          ", (outs), (ins GPR:$rs1, GPR:$rs2, off12:$off12), \"" + mn + " $rs1, $rs2, $off12\">;";
      } else if (ops.length === 2) {
        // B1
        const want = B1_FUNCT[mn];
        if (want === undefined) fail(mn, "class 5 (B1 shape) mnemonic not in B1 table");
        else expect(mn, "B1 funct", funct, want);
        const rs1 = regAt(0);
        expect(mn, "rs1", S(w, 31, 26), rs1);
        expect(mn, "rs2 field (must be 0)", S(w, 25, 20), 0);
        encCheck = (5 << 1) | (rs1 << 26) | (funct << 16) | (((off / 4) & 4095) << 4);
        defText = "def " + NAME(mn) + " : RM_B1<" + hex(funct) +
          ", (outs), (ins GPR:$rs1, off12:$off12), \"" + mn + " $rs1, $off12\">;";
      } else if (ops.length === 3 && ops[1].kind === "imm") {
        // BT
        const want = BT_FUNCT[mn];
        if (want === undefined) fail(mn, "class 5 (BT shape) mnemonic not in BT table");
        else expect(mn, "BT funct", funct, want);
        const rs1 = regAt(0), bit = immAt(1);
        expect(mn, "rs1", S(w, 31, 26), rs1);
        expect(mn, "bit position", S(w, 25, 20), bit & 63);
        encCheck = (5 << 1) | (rs1 << 26) | ((bit & 63) << 20) | (funct << 16) | (((off / 4) & 4095) << 4);
        defText = "def " + NAME(mn) + " : RM_BT<" + hex(funct) +
          ", (outs), (ins GPR:$rs1, uimm6:$bitpos, off12:$off12), \"" + mn + " $rs1, $bitpos, $off12\">;";
      } else {
        fail(mn, "class 5 with unexpected operand shape");
      }
    } else if (cls === 6) {
      const subop = S(w, 25, 25);
      if (ops.length === 2) {
        expect(mn, "subop (jal)", subop, 0);
        const rd = regAt(0), off = immAt(1);
        expect(mn, "rd", S(w, 31, 26), rd);
        expect(mn, "off21 (scaled /4)", S(w, 24, 4) * 4, off);
        if (off % 4 !== 0) fail(mn, "jal offset " + off + " is not 4-byte aligned");
        encCheck = (6 << 1) | (rd << 26) | (((off / 4) & 0x1fffff) << 4);
        defText = "def " + NAME(mn) + " : RM_JAL<(outs GPR:$rd), (ins off21:$off21), \"" +
          mn + " $rd, $off21\">;";
      } else if (ops.length === 3) {
        expect(mn, "subop (jalr)", subop, 1);
        const rd = regAt(0), rs1 = regAt(1), off = immAt(2);
        expect(mn, "rd", S(w, 31, 26), rd);
        expect(mn, "rs1", S(w, 24, 19), rs1);
        expect(mn, "imm15", S(w, 18, 4), off & 0x7fff);
        encCheck = (6 << 1) | (rd << 26) | (1 << 25) | (rs1 << 19) | ((off & 0x7fff) << 4);
        defText = "def " + NAME(mn) + " : RM_JALR<(outs GPR:$rd), (ins GPR:$rs1, simm15:$imm), \"" +
          mn + " $rd, $rs1, $imm\">;";
      } else {
        fail(mn, "class 6 with unexpected operand count " + ops.length);
      }
    } else {
      fail(mn, "class " + cls + " not part of the v1.3 scalar encoding space");
    }

    if (defText) {
      if (encCheck >>> 0 !== w) fail(mn, "recomputed word " + hex(encCheck) + " != csv " + hex(w));
      if (seen.has(w)) fail(mn, "encoding " + hex(w) + " collides with " + seen.get(w));
      seen.set(w, mn);
      defs.push({ name: NAME(mn), text: defText, mnemonic: mn, word: w });
    }
  } catch (e) {
    fail(mn, "exception: " + e.message);
  }
}

// ------------------------------------------------------------- check -------
if (defs.length !== rows.length) {
  errors.push("generator produced " + defs.length + " definitions for " + rows.length + " rows");
}
if (errors.length) {
  console.error("=== gen-rm-instrs: " + errors.length + " ERRORS ===");
  for (const e of errors) console.error("  " + e);
  process.exit(1);
}

// -------------------------------------------------------------- emit -------
const operandDefs = [
  "// 操作数类型（汇编匹配 / 编码 / 反汇编共用的元信息）",
  "def simm11 : Operand<i32> { let ParserMatchClass = ImmAsmOperand; let DecoderMethod = \"DecodeSImm<11>\"; }",
  "def simm15 : Operand<i32> { let ParserMatchClass = ImmAsmOperand; let DecoderMethod = \"DecodeSImm<15>\"; }",
  "def uimm6  : Operand<i32> { let ParserMatchClass = ImmAsmOperand; let DecoderMethod = \"DecodeUImm<6>\"; }",
  "def uimm7  : Operand<i32> { let ParserMatchClass = ImmAsmOperand; let DecoderMethod = \"DecodeUImm<7>\"; }",
  // uimm18 is used by lu12i/auipc: a symbol expression becomes an address
  // materialisation fixup (R_RM_ADDR / R_RM_PCREL_ADDR), other values encode.
  "def uimm18 : Operand<i32> { let ParserMatchClass = ImmAsmOperand; let EncoderMethod = \"getUImm18\"; let DecoderMethod = \"DecodeUImm<18>\"; }",
  "def imm32  : Operand<i64> { let ParserMatchClass = ImmAsmOperand; }",
  "def csr12  : Operand<i32> { let ParserMatchClass = ImmAsmOperand; let DecoderMethod = \"DecodeUImm<12>\"; }",
  "def zimm6  : Operand<i32> { let ParserMatchClass = ZImm6AsmOperand; let DecoderMethod = \"DecodeUImm<6>\"; }",
  "",
  "// 分支/跳转目标：编码时除以 4（或直接产生 PC-relative fixup）",
  "def off12 : Operand<iPTR> {",
  "  let ParserMatchClass = ImmAsmOperand;",
  "  let EncoderMethod = \"getBranchTarget\";",
  "  let DecoderMethod = \"DecodeSImmScaled<12,2>\";",
  "}",
  "def off21 : Operand<iPTR> {",
  "  let ParserMatchClass = ImmAsmOperand;",
  "  let EncoderMethod = \"getJALTarget\";",
  "  let DecoderMethod = \"DecodeSImmScaled<21,2>\";",
  "}",
  "",
  "// 访存立即数：按访问大小缩放（lb x1 / lh x2 / lw x4 / ld,ldp,stp x8）",
  "def memimm1 : Operand<iPTR> {",
  "  let ParserMatchClass = ImmAsmOperand;",
  "  let EncoderMethod = \"getMemImm1\";",
  "  let DecoderMethod = \"DecodeSImmScaled<12,0>\";",
  "}",
  "def memimm2 : Operand<iPTR> {",
  "  let ParserMatchClass = ImmAsmOperand;",
  "  let EncoderMethod = \"getMemImm2\";",
  "  let DecoderMethod = \"DecodeSImmScaled<12,1>\";",
  "}",
  "def memimm4 : Operand<iPTR> {",
  "  let ParserMatchClass = ImmAsmOperand;",
  "  let EncoderMethod = \"getMemImm4\";",
  "  let DecoderMethod = \"DecodeSImmScaled<12,2>\";",
  "}",
  "def memimm8 : Operand<iPTR> {",
  "  let ParserMatchClass = ImmAsmOperand;",
  "  let EncoderMethod = \"getMemImm8\";",
  "  let DecoderMethod = \"DecodeSImmScaled<12,3>\";",
  "}",
  "",
  "// li rd, imm: assembler pseudo, expanded to a lu12i + addi sequence by",
  "// RMAsmParser (the encoding has no single-instruction load-immediate form).",
  "def LI : RM_AsmPseudo<(outs GPR:$rd), (ins imm32:$imm), \"li $rd, $imm\">;",
  "",
];

const head = [
  "//===- RMInstrInfo.td - RM Instruction Definitions --------*- tablegen -*-===//",
  "//",
  "// 自动生成，请勿手改：RM-mc/utils/gen-rm-instrs.mjs（输入 RM-Test-Vectors-v13-full.csv）。",
  "// 每个 def 对应编码规范 v1.3.1 表内的一条指令；生成器已逐条重算编码并与 CSV 断言一致。",
  "//",
  "",
  "include \"RMInstrFormats.td\"",
  "",
  "// 汇编器操作数匹配类：zimm6 同时接受寄存器（统一寄存器文件）和 6 位立即数。",
  "def ZImm6AsmOperand : AsmOperandClass {",
  "  let Name = \"ZImm6\";",
  "  let PredicateMethod = \"isZImm6\";",
  "  let RenderMethod = \"addZImm6Operands\";",
  "}",
  "",
];

const out = head.concat(operandDefs).concat(defs.map((d) => d.text)).join("\n") + "\n";
writeFileSync(OUT, out, "utf8");
console.log("generated " + OUT + ": " + defs.length + " instructions");
if (notes.length) {
  console.log("notes (" + notes.length + "):");
  for (const n of notes) console.log("  " + n);
}