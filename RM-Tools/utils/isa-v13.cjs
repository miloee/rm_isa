// RM ISA v1.3 encoder/decoder (32-bit scalar, 4-bit major: bit0 length + 3-bit class)
"use strict";

const FMT_ID = { s: 0, d: 1, h: 2, bf: 3, e4m3: 4, e5m2: 5, ue5m3: 6 };
const FMT_BY_ID = ["s", "d", "h", "bf", "e4m3", "e5m2", "ue5m3"];
const INT_FMT = { s: 0, d: 1, h: 2, bf: 3 };

const R3INT_G0 = ["add","sub","mul","div","rem","min","max","sll","srl","sra","and","or","xor","nor","slt","sltu"];
const R3INT_G0X = ["addw","subw","sllw","srlw","sraw","mulw","divw","divuw","remw","remuw","mulh","mulhsu","mulhu","minu","maxu"];
const R3INT_G1 = ["clz","ctz","cpop","rev8","rev16","rol","ror","andn","orn","xnor","sext.b","sext.h","zext.b","zext.h","orc.b"];
const R3INT_G1X = ["pack","packh","bclr","bclri","binv","binvi","bset","bseti","bext","bexti"];
const R3INT_G2 = ["mv","neg","not","sltz","sgtz","seqz","snez","divu","remu"];
const R3INT_IDX = ["lbx","lbux","lhx","lhux","lwx","lwux","ldx","sbx","shx","swx","sdx"];
const AMO_BASE = ["amoadd","amoswap","amoand","amoor","amoxor","amomin","amomax","amominu","amomaxu"];
const FP_ARITH = { add:0, sub:1, mul:2, div:3, min:5, max:6, sgnj:0x10, sgnjn:0x11, sgnjx:0x12, sqrt:0x13 };
const FP_FMA = ["fmadd","fmsub","fnmadd","fnmsub"];
const FP_CMP = ["feq","flt","fle"];
const IALU = { addi:0, addiw:1, slli:7, srli:8, srai:9, andi:0xA, ori:0xB, xori:0xC, slti:0xE, sltiu:0xF };
const LOAD = { lb:0, lbu:1, lh:2, lhu:3, lw:4, lwu:5, ld:6, ldp:7 };
const STORE = { sb:8, sh:9, sw:10, sd:11, stp:12 };
const LOADSCALE = { lb:1, lbu:1, lh:2, lhu:2, lw:4, lwu:4, ld:8, ldp:8, sb:1, sh:2, sw:4, sd:8, stp:8 };
const CSR = { csrrw:0, csrrwi:1, csrrs:2, csrrsi:3, csrrc:4, csrrci:5 };
const SYS = { ecall:0, ebreak:1, wfi:2, fence:3, "fence.i":4, pause:5, rdcycle:6, rdtime:7 };
const BR = { beq:0, bne:1, blt:2, bge:3, bltu:4, bgeu:5, beqz:6, bnez:7, bltz:8, bgez:9, blez:10, bgtz:11, tbz:12, tbnz:13 };

const CLASS = { R3int:0, R3fp:1, ALUCSEL:2, MEM:3, SYS:4, BRANCH:5, JMP:6 };

function mkWord(cls, wordFields) { return ((wordFields | (cls << 1)) >>> 0); }
function reg(s) {
  if (s === "ra") return 16;
  if (s === "sp") return 18;
  const m = /^[rf](\d+)$/.exec(s.trim());
  if (!m) throw new Error("bad reg " + s);
  return +m[1];
}
function num(s) {
  s = s.trim();
  let v;
  if (/^[+-]?0x/i.test(s)) v = parseInt(s, 16);
  else v = parseInt(s, 10);
  if (Number.isNaN(v)) throw new Error("bad num " + s);
  return v;
}
function chk(v, lo, hi, what) { if (v < lo || v > hi) throw new Error(what + " out of range: " + v); return v; }
function r3(cls, rd, a, b, funct, flags) {
  return mkWord(cls, chk(rd, 0, 63, "rd") << 26 | chk(a, 0, 63, "rs1") << 20 | (b === null ? 0 : chk(b, 0, 63, "rs2") << 14) | (chk(funct, 0, 255, "funct") << 6) | (chk(flags, 0, 3, "flags") << 4));
}

function encode(asm) {
  const low = asm.replace(/f(\d+)/g, "r$1").replace(/\s+/g, " ").trim();
  if (low === "ret") return encode("jalr r0, r16, 0");
  let pj = /^jr (r\d+)$/.exec(low); if (pj) return encode("jalr r0, " + pj[1] + ", 0");
  const s = asm.replace(/\bra\b/g, "r16").replace(/\bsp\b/g, "r18").replace(/f(\d+)/g, "r$1").replace(/\s+/g, " ").trim();
  let m;
  // --- R3 int / FP 3-reg
  m = /^([a-z0-9._]+) r(\d+), r(\d+), r(\d+)$/.exec(s);
  if (m) {
    const mn = m[1], rd = +m[2], a = +m[3], b = +m[4];
    if (R3INT_G0.includes(mn)) return r3(CLASS.R3int, rd, a, b, R3INT_G0.indexOf(mn), 0);
    if (R3INT_G0X.includes(mn)) return r3(CLASS.R3int, rd, a, b, 0x10 + R3INT_G0X.indexOf(mn), 0);
    if (R3INT_G1.includes(mn)) return r3(CLASS.R3int, rd, a, b, 0x20 | R3INT_G1.indexOf(mn), 0);
    if (mn === "divu" || mn === "remu") return r3(CLASS.R3int, rd, a, b, 0x40 | (R3INT_G2.indexOf(mn)), 0);
    if (R3INT_G1X.includes(mn)) return r3(CLASS.R3int, rd, a, b, 0x20 | (0x0F + R3INT_G1X.indexOf(mn)), 0);
    if (R3INT_IDX.includes(mn)) return r3(CLASS.R3int, rd, a, b, 0x60 | R3INT_IDX.indexOf(mn), 0);
    const fa = /^(fadd|fsub|fmul|fdiv|fmin|fmax|fsgnj|fsgnjn|fsgnjx|fsqrt)\.(s|d|h|bf)$/.exec(mn);
    if (fa) return r3(CLASS.R3fp, rd, a, b, FP_ARITH[fa[1].slice(1)], FMT_ID[fa[2]]);
    const fm = /^(fmadd|fmsub|fnmadd|fnmsub)\.(s|d|h|bf)$/.exec(mn);
    if (fm) return r3(CLASS.R3fp, rd, a, b, 0x40 | FP_FMA.indexOf(fm[1]), FMT_ID[fm[2]]);
    const fc = /^(feq|flt|fle)\.(s|d|h|bf)$/.exec(mn);
    if (fc) return r3(CLASS.R3fp, rd, a, b, 0x80 | FP_CMP.indexOf(fc[1]), FMT_ID[fc[2]]);
    throw new Error("unknown r3: " + asm);
  }
  // --- R3 2-reg (unary/convert/int-fp convert/fclass)
  m = /^([a-z0-9._]+) r(\d+), r(\d+)$/.exec(s);
  if (m) {
    const mn = m[1], rd = +m[2], a = +m[3];
    if (R3INT_G1.includes(mn)) return r3(CLASS.R3int, rd, a, null, 0x20 | R3INT_G1.indexOf(mn), 0);
    if (R3INT_G2.includes(mn)) return r3(CLASS.R3int, rd, a, null, 0x40 | R3INT_G2.indexOf(mn), 0);
    if (R3INT_IDX.includes(mn)) return r3(CLASS.R3int, rd, a, null, 0x60 | R3INT_IDX.indexOf(mn), 0);
    if (mn === "sfence.vma") throw new Error("n/a");
    const fsq = /^fsqrt\.(s|d|h|bf)$/.exec(mn);
    if (fsq) return r3(CLASS.R3fp, rd, a, null, 0x13, FMT_ID[fsq[1]]);
    const fcl = /^fclass\.(s|d|h|bf)$/.exec(mn);
    if (fcl) return r3(CLASS.R3fp, rd, a, null, 0xC0 | (42 + FMT_ID[fcl[1]]), 0);
    // int -> fp: fcvt.<fmt>.<w|wu|l|lu>
    let c = /^fcvt\.(s|d|h|bf)\.(w|wu|l|lu)$/.exec(mn);
    if (c) return r3(CLASS.R3fp, rd, a, null, 0xC0 | (48 + INT_FMT[c[1]] * 4 + ["w","wu","l","lu"].indexOf(c[2])), 0);
    // fp -> int: fcvt.<w|wu|l|lu>.<fmt>
    c = /^fcvt\.(w|wu|l|lu)\.(s|d|h|bf)$/.exec(mn);
    if (c) return r3(CLASS.R3fp, rd, a, null, 0x80 | (8 + INT_FMT[c[2]] * 4 + ["w","wu","l","lu"].indexOf(c[1])), 0);
    // fp <-> fp: fcvt.<dst>.<src>
    c = /^fcvt\.(s|d|h|bf|e4m3|e5m2|ue5m3)\.(s|d|h|bf|e4m3|e5m2|ue5m3)$/.exec(mn);
    if (c) { const src = FMT_ID[c[2]], dst = FMT_ID[c[1]]; if (src === dst) throw new Error("same-format fcvt not encoded: " + asm); return r3(CLASS.R3fp, rd, a, null, 0xC0 | (6 * src + (dst > src ? dst - 1 : dst)), 0); }
    throw new Error("unknown r3b: " + asm);
  }
  // --- AMO / CAS
  m = /^(amoadd|amoswap|amoand|amoor|amoxor|amomin|amomax|amominu|amomaxu)\.(d|w) r(\d+), r(\d+), \(r(\d+)\)$/.exec(s);
  if (m) return r3(CLASS.R3int, +m[3], +m[5], +m[4], 0x80 | (AMO_BASE.indexOf(m[1]) * 2 + (m[2] === "w" ? 1 : 0)), 0);
  m = /^cas\.(d|w) r(\d+), r(\d+), \(r(\d+)\)$/.exec(s);
  if (m) return r3(CLASS.R3int, +m[2], +m[4], +m[3], 0x80 | 0x12 + (m[1] === "w" ? 1 : 0), 0);
  // --- 立即数位操作（rs2 字段存立即数）
  m = /^(bclri|binvi|bseti|bexti) r(\d+), r(\d+), (\d+)$/.exec(s);
  if (m) return r3(CLASS.R3int, +m[2], +m[3], chk(+m[4], 0, 63, "bit imm"), 0x20 | (0x0F + R3INT_G1X.indexOf(m[1])), 0);
  // --- csel / cmov / cseli
  m = /^csel r(\d+), r(\d+), r(\d+), c(\d+)$/.exec(s);
  if (m) return mkWord(CLASS.ALUCSEL, (+m[1] << 26) | (+m[2] << 20) | (1 << 19) | (0 << 17) | (+m[3] << 11) | (+m[4] << 7));
  m = /^cmov r(\d+), r(\d+), c(\d+)$/.exec(s);
  if (m) return mkWord(CLASS.ALUCSEL, (+m[1] << 26) | (+m[2] << 20) | (1 << 19) | (1 << 17) | (+m[3] << 7));
  m = /^cseli r(\d+), r(\d+), (-?\d+|0x[0-9a-f]+), c(\d+)$/.exec(s);
  if (m) return mkWord(CLASS.ALUCSEL, (+m[1] << 26) | (+m[2] << 20) | (1 << 19) | (2 << 17) | (chk(num(m[3]), -64, 63, "cseli imm") & 0x7f) << 10 | (+m[4] << 6));
  // --- I-ALU
  m = /^(addi|addiw|slli|srli|srai|andi|ori|xori|slti|sltiu) r(\d+), r(\d+), (-?\d+|0x[0-9a-f]+)$/.exec(s);
  if (m) return mkWord(CLASS.ALUCSEL, (+m[2] << 26) | (+m[3] << 20) | (IALU[m[1]] << 15) | (chk(num(m[4]), -1024, 1023, "imm11") & 0x7ff) << 4);
  // --- load / store
  m = /^(lb|lbu|lh|lhu|lw|lwu|ld|ldp) r(\d+), (-?\d+|0x[0-9a-f]+)\(r(\d+)\)$/.exec(s);
  if (m) { const sc = LOADSCALE[m[1]]; return mkWord(CLASS.MEM, (+m[2] << 26) | (+m[4] << 20) | (LOAD[m[1]] << 16) | (chk(num(m[3]), -(1 << 11) * sc, ((1 << 11) - 1) * sc, "load off") / sc & 0xfff) << 4); }
  m = /^(sb|sh|sw|sd|stp) r(\d+), (-?\d+|0x[0-9a-f]+)\(r(\d+)\)$/.exec(s);
  if (m) { const sc = LOADSCALE[m[1]]; return mkWord(CLASS.MEM, (+m[2] << 26) | (+m[4] << 20) | (STORE[m[1]] << 16) | (chk(num(m[3]), -(1 << 11) * sc, ((1 << 11) - 1) * sc, "store off") / sc & 0xfff) << 4); }
  // --- CSR
  m = /^(csrrw|csrrwi|csrrs|csrrsi|csrrc|csrrci) r(\d+), (0x[0-9a-f]+|\d+), (r\d+|\d+)$/.exec(s);
  if (m) { const rv = /^r/.test(m[4]) ? reg(m[4]) : chk(num(m[4]), 0, 31, "imm5"); return mkWord(CLASS.SYS, (+m[2] << 26) | (0 << 25) | (rv << 19) | (CSR[m[1]] << 16) | (chk(num(m[3]), 0, 4095, "csr") << 4)); }
  // --- lu12i / auipc
  m = /^(lu12i|auipc) r(\d+), (0x[0-9a-f]+|\d+)$/.exec(s);
  if (m === null) { }
  m = /^(lu12i|auipc) r(\d+), (-?0x[0-9a-f]+|-?\d+)$/.exec(s);
  if (m) return mkWord(CLASS.SYS, (+m[2] << 26) | (1 << 25) | ((m[1] === "lu12i" ? 0 : 1) << 22) | (chk(num(m[3]), -(1 << 17), (1 << 17) - 1, "imm18") & 0x3ffff) << 4);
  // --- sys
  m = /^(ecall|ebreak|wfi|fence|fence\.i|pause|rdcycle|rdtime)(?: r(\d+))?$/.exec(s);
  if (m) return mkWord(CLASS.SYS, ((m[2] === undefined ? 0 : +m[2]) << 26) | (1 << 25) | (2 << 22) | (SYS[m[1]]) << 4);
  // --- branches
  m = /^(beq|bne|blt|bge|bltu|bgeu) r(\d+), r(\d+), ([+-]?0x[0-9a-f]+|[+-]?\d+)$/.exec(s);
  if (m) return mkWord(CLASS.BRANCH, (+m[2] << 26) | (+m[3] << 20) | (BR[m[1]] << 16) | ((chk(num(m[4]), -8192, 8188, "branch off") / 4) & 0xfff) << 4);
  m = /^(beqz|bnez|bltz|bgez|blez|bgtz) r(\d+), ([+-]?0x[0-9a-f]+|[+-]?\d+)$/.exec(s);
  if (m) return mkWord(CLASS.BRANCH, (+m[2] << 26) | (BR[m[1]] << 16) | ((chk(num(m[3]), -8192, 8188, "branch off") / 4) & 0xfff) << 4);
  m = /^(tbz|tbnz) r(\d+), (\d+), ([+-]?0x[0-9a-f]+|[+-]?\d+)$/.exec(s);
  if (m) return mkWord(CLASS.BRANCH, (+m[2] << 26) | (chk(num(m[3]), 0, 63, "bit") << 20) | (BR[m[1]] << 16) | ((chk(num(m[4]), -8192, 8188, "branch off") / 4) & 0xfff) << 4);
  // --- jal / jalr
  m = /^(jal|j) (?:r(\d+), )?([+-]?0x[0-9a-f]+|[+-]?\d+)$/.exec(s);
  if (m) { const rd = m[2] === undefined ? 16 : +m[2]; return mkWord(CLASS.JMP, (rd << 26) | (0 << 25) | ((chk(num(m[3]), -(1 << 21) * 4, ((1 << 21) - 1) * 4, "jal off") / 4) & 0x1fffff) << 4); }
  m = /^(jalr|jr) (?:r(\d+), )?r(\d+)(?:, (-?0x[0-9a-f]+|-?\d+))?$/.exec(s);
  if (m) { const rd = m[2] === undefined ? 0 : +m[2]; return mkWord(CLASS.JMP, (rd << 26) | (1 << 25) | (+m[3] << 19) | (chk(num(m[4] || "0"), -16384, 16383, "jalr imm") & 0x7fff) << 4); }
  throw new Error("cannot encode: " + asm);
}

module.exports = { encode, CLASS, FMT_ID, FMT_BY_ID };

function sext(v, bits) { return (v << (32 - bits)) >> (32 - bits); }
const SYSNAMES = ["ecall","ebreak","wfi","fence","fence.i","pause","rdcycle","rdtime"];
function decode(w) {
  w = w >>> 0;
  const cls = (w & 0xe) >> 1;
  const rd = "r" + ((w >>> 26) & 0x3f), rs1 = "r" + ((w >>> 20) & 0x3f), rs2 = "r" + ((w >>> 14) & 0x3f);
  const reg20 = "r" + ((w >>> 20) & 0x3f), reg19 = "r" + ((w >>> 19) & 0x3f);
  if (cls === 0) {
    const funct = (w >>> 6) & 0xff, g = funct >>> 5, op = funct & 0x1f;
    if (g === 0) { if (op < 16) return { m: R3INT_G0[op], ops: [rd, rs1, rs2] }; const x = op - 0x10; if (x < R3INT_G0X.length) return { m: R3INT_G0X[x], ops: [rd, rs1, rs2] }; }
    if (g === 1) { if (op < R3INT_G1.length) { const mn = R3INT_G1[op]; const ternary = ["rol","ror","andn","orn","xnor"].includes(mn); return { m: mn, ops: ternary ? [rd, rs1, rs2] : [rd, rs1] }; } const x = op - 0x0F; if (x >= 0 && x < R3INT_G1X.length) { const mn = R3INT_G1X[x]; if (["bclri","binvi","bseti","bexti"].includes(mn)) return { m: mn, ops: [rd, rs1, (w >>> 14) & 0x3f] }; return { m: mn, ops: [rd, rs1, rs2] }; } }
    if (g === 2 && op < R3INT_G2.length) { const mn = R3INT_G2[op]; return { m: mn, ops: (mn === "divu" || mn === "remu") ? [rd, rs1, rs2] : [rd, rs1] }; }
    if (g === 3 && op < R3INT_IDX.length) return { m: R3INT_IDX[op], ops: [rd, rs1, rs2] };
    if (g === 4) { if (op < 18) return { m: AMO_BASE[op >> 1] + (op & 1 ? ".w" : ".d"), ops: [rd, rs2, rs1] }; if (op === 0x12 || op === 0x13) return { m: "cas." + (op & 1 ? "w" : "d"), ops: [rd, rs2, rs1] }; }
    return { m: "unknown", ops: [] };
  }
  if (cls === 1) {
    const funct = (w >>> 6) & 0xff, flags = (w >>> 4) & 0x3, g = funct >>> 6, op = funct & 0x3f;
    const fmt = FMT_BY_ID[flags];
    if (g === 0) {
      if (op < 4) return { m: ["fadd","fsub","fmul","fdiv"][op] + "." + fmt, ops: [rd, rs1, rs2] };
      const named = { 5: "fmin", 6: "fmax", 0x10: "fsgnj", 0x11: "fsgnjn", 0x12: "fsgnjx", 0x13: "fsqrt" };
      if (named[op]) return { m: named[op] + "." + fmt, ops: op === 0x13 ? [rd, rs1] : [rd, rs1, rs2] };
    }
    if (g === 1 && op < 4) return { m: FP_FMA[op] + "." + fmt, ops: [rd, rs1, rs2] };
    if (g === 2 && op < 3) return { m: FP_CMP[op] + "." + fmt, ops: [rd, rs1, rs2] };
    if (g === 2 && op >= 8 && op < 24) { const q = op - 8, f = FMT_BY_ID[Math.floor(q / 4)], kind = ["w","wu","l","lu"][q % 4]; return { m: "fcvt." + kind + "." + f, ops: [rd, rs1] }; }
    if (g === 3) {
      if (op < 42) { const src = Math.floor(op / 6), d = op % 6, dst = d < src ? d : d + 1; return { m: "fcvt." + FMT_BY_ID[dst] + "." + FMT_BY_ID[src], ops: [rd, rs1] }; }
      if (op < 46) return { m: "fclass." + FMT_BY_ID[op - 42], ops: [rd, rs1] };
      if (op >= 48) { const q = op - 48, f = Math.floor(q / 4), kind = ["w","wu","l","lu"][q % 4]; return { m: "fcvt." + FMT_BY_ID[f] + "." + kind, ops: [rd, rs1] }; }
    }
    return { m: "unknown", ops: [] };
  }
  if (cls === 2) {
    const sub = (w >>> 19) & 1;
    if (sub === 0) {
      const f = (w >>> 15) & 0xf, imm = sext((w >>> 4) & 0x7ff, 11);
      const names = ["addi","addiw",null,null,null,null,null,"slli","srli","srai","andi","ori","xori",null,"slti","sltiu"];
      if (names[f]) return { m: names[f], ops: [rd, rs1, imm] };
    } else {
      const f = (w >>> 17) & 0x3;
      if (f === 0) return { m: "csel", ops: [rd, rs1, "r" + ((w >>> 11) & 0x3f), "c" + ((w >>> 7) & 0xf)] };
      if (f === 1) return { m: "cmov", ops: [rd, rs1, "c" + ((w >>> 7) & 0xf)] };
      return { m: "cseli", ops: [rd, rs1, sext((w >>> 10) & 0x7f, 7), "c" + ((w >>> 6) & 0xf)] };
    }
    return { m: "unknown", ops: [] };
  }
  if (cls === 3) {
    const f = (w >>> 16) & 0xf, raw = sext((w >>> 4) & 0xfff, 12);
    const loads = ["lb","lbu","lh","lhu","lw","lwu","ld","ldp"], stores = ["sb","sh","sw","sd","stp"];
    if (f < 8) return { m: loads[f], ops: [rd, raw * LOADSCALE[loads[f]], rs1] };
    if (f < 13) return { m: stores[f - 8], ops: [rd, raw * LOADSCALE[stores[f - 8]], rs1] };
    return { m: "unknown", ops: [] };
  }
  if (cls === 4) {
    const sub = (w >>> 25) & 1;
    if (sub === 0) {
      const csr = (w >>> 4) & 0xfff, f = (w >>> 16) & 7;
      const names = ["csrrw","csrrwi","csrrs","csrrsi","csrrc","csrrci"];
      const immForm = (f & 1) === 1;
      if (!names[f]) return { m: "unknown", ops: [] };
      return { m: names[f], ops: [rd, csr, immForm ? ((w >>> 19) & 0x1f) : reg19] };
    }
    const f = (w >>> 22) & 7, imm = (w >>> 4) & 0x3ffff;
    if (f === 0) return { m: "lu12i", ops: [rd, sext(imm, 18)] };
    if (f === 1) return { m: "auipc", ops: [rd, sext(imm, 18)] };
    if (f === 2) { const op = imm & 7; if (op >= SYSNAMES.length) return { m: "unknown", ops: [] }; return { m: SYSNAMES[op], ops: op >= 6 ? [rd] : [] }; }
    return { m: "unknown", ops: [] };
  }
  if (cls === 5) {
    const f = (w >>> 16) & 0xf, off = sext((w >>> 4) & 0xfff, 12) * 4, bit = (w >>> 20) & 0x3f;
    const names = ["beq","bne","blt","bge","bltu","bgeu","beqz","bnez","bltz","bgez","blez","bgtz","tbz","tbnz"];
    if (!names[f]) return { m: "unknown", ops: [] };
    if (f < 6) return { m: names[f], ops: [rd, reg20, off] };
    if (f < 12) return { m: names[f], ops: [rd, off] };
    return { m: names[f], ops: [rd, bit, off] };
  }
  if (cls === 6) {
    const sub = (w >>> 25) & 1;
    if (sub === 0) return { m: "jal", ops: [rd, sext((w >>> 4) & 0x1fffff, 21) * 4] };
    return { m: "jalr", ops: [rd, reg19, sext((w >>> 4) & 0x7fff, 15)] };
  }
  return { m: "unknown", ops: [] };
}
function toAsm(d) {
  const { m, ops } = d;
  if (m === "unknown") return "unknown";
  const isAmo = AMO_BASE.some(b => m.startsWith(b + ".")) || /^cas\./.test(m);
  if (isAmo) return m + " " + ops[0] + ", " + ops[1] + ", (" + ops[2] + ")";
  if (LOADSCALE[m] !== undefined) return m + " " + ops[0] + ", " + ops[1] + "(" + ops[2] + ")";
  if (m === "csel" || m === "cseli") return m + " " + ops[0] + ", " + ops[1] + ", " + ops[2] + ", " + ops[3];
  if (m === "cmov") return m + " " + ops[0] + ", " + ops[1] + ", " + ops[2];
  if (m.startsWith("csr")) return m + " " + ops[0] + ", 0x" + Number(ops[1]).toString(16) + ", " + ops[2];
  if (m === "lu12i" || m === "auipc") return m + " " + ops[0] + ", " + ops[1];
  if (m === "jal") return "jal " + ops[0] + ", " + (ops[1] >= 0 ? "+0x" + ops[1].toString(16) : "-0x" + (-ops[1]).toString(16));
  if (m === "jalr") return "jalr " + ops[0] + ", " + ops[1] + ", " + ops[2];
  if (["beq","bne","blt","bge","bltu","bgeu"].includes(m)) return m + " " + ops[0] + ", " + ops[1] + ", " + (ops[2] >= 0 ? "+" : "") + ops[2];
  if (["beqz","bnez","bltz","bgez","blez","bgtz"].includes(m)) return m + " " + ops[0] + ", " + (ops[1] >= 0 ? "+" : "") + ops[1];
  if (m === "tbz" || m === "tbnz") return m + " " + ops[0] + ", " + ops[1] + ", " + (ops[2] >= 0 ? "+" : "") + ops[2];
  if (Object.prototype.hasOwnProperty.call(SYS, m)) return m + (ops.length ? " " + ops[0] : "");
  return m + (ops.length ? " " + ops.join(", ") : "");
}
module.exports = { encode, decode, toAsm, CLASS, FMT_ID, FMT_BY_ID };
