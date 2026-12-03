// RM 汇编器（支持 .text/.data/.rodata/.bss 段、符号、伪指令）
// 输出：{ words: BigInt[]（text）, image: Uint8Array（内存初始镜像）, symbols: {name: addr}, dataBase, dataLen }
export const DATA_BASE = 0x10000;   // .data 起始
export const BSS_BASE  = 0x20000;   // .bss 起始
export const MEM_SIZE  = 0x100000;  // 64KB 模拟内存

const ABI = { ra:16, fp:17, sp:18, gp:19, tp:20 };
for (let i=0;i<8;i++) ABI["a"+i]=21+i;
for (let i=0;i<15;i++) ABI["t"+i]=29+i;
for (let i=0;i<16;i++) ABI["s"+i]=44+i;
ABI.t15=60; ABI.t16=61; ABI.t17=62;

function splitImm32(v) {
  // 返回 [hi19, lo12]，满足 v = hi*4096 + lo 且 lo 在 [-2048, 2047]
  let hi = Math.round(v / 4096);
  let lo = v - hi * 4096;
  if (lo > 2047) { hi += 1; lo -= 4096; }
  if (lo < -2048) { hi -= 1; lo += 4096; }
  return [hi, lo];
}
function parseReg(s) {
  if (ABI[s] !== undefined) return ABI[s];
  let m = s.match(/^r(\d+)$/); if (m) return Number(m[1]);
  m = s.match(/^f(\d+)$/); if (m) return Number(m[1]);
  m = s.match(/^c(\d+)$/); if (m) return Number(m[1]);
  throw new Error("坏寄存器: " + s);
}
const enc = {
  R: (m,f,o) => (BigInt(m)|(BigInt(f||0)<<7n)|(BigInt(o.rs2||0)<<14n)|(BigInt(o.rs1||0)<<20n)|(BigInt(o.rd||0)<<26n)),
  I: (m,f,o) => (BigInt(m)|(BigInt(f||0)<<7n)|(BigInt((o.imm|0)&0xfff)<<8n)|(BigInt(o.rs1||0)<<20n)|(BigInt(o.rd||0)<<26n)),
  U: (m,o) => (BigInt(m)|(BigInt((o.imm19|0)&0x7ffff)<<7n)|(BigInt(o.rd||0)<<26n)),
  MZ: (m,f,o) => (BigInt(m)|(BigInt(f||0)<<7n)|(BigInt((o.sh|0)&3)<<8n)|(BigInt((o.imm16|0)&0xffff)<<10n)|(BigInt(o.rd||0)<<26n)),
  B2: (m,o) => (BigInt(m)|(BigInt((o.off13|0)&0x1fff)<<7n)|(BigInt(o.rs2||0)<<20n)|(BigInt(o.rs1||0)<<26n)),
  B1: (m,o) => (BigInt(m)|(BigInt((o.off19|0)&0x7ffff)<<7n)|(BigInt(o.rs||0)<<26n)),
  J: (m,o) => (BigInt(m)|(BigInt((o.off25|0)&0x1ffffff)<<7n)),
  BT: (m,o) => (BigInt(m)|(BigInt((o.off13|0)&0x1fff)<<7n)|(BigInt(o.bit||0)<<20n)|(BigInt(o.rs||0)<<26n)),
  P: (m,o) => (BigInt(m)|(BigInt((o.imm13|0)&0x1fff)<<7n)|(BigInt(o.base||0)<<20n)|(BigInt(o.rd||0)<<26n)),
};

// 指令表
const T = {
  add:{f:"R",m:0x00,fn:0x00}, sub:{f:"R",m:0x00,fn:0x01}, and:{f:"R",m:0x00,fn:0x02}, or:{f:"R",m:0x00,fn:0x03},
  xor:{f:"R",m:0x00,fn:0x04}, sll:{f:"R",m:0x00,fn:0x06}, srl:{f:"R",m:0x00,fn:0x07}, sra:{f:"R",m:0x00,fn:0x08},
  slt:{f:"R",m:0x00,fn:0x09}, sltu:{f:"R",m:0x00,fn:0x0A}, mul:{f:"R",m:0x00,fn:0x0B}, div:{f:"R",m:0x00,fn:0x0F},
  divu:{f:"R",m:0x00,fn:0x10}, rem:{f:"R",m:0x00,fn:0x11}, remu:{f:"R",m:0x00,fn:0x12},
  clz:{f:"R",m:0x01,fn:0x00}, ctz:{f:"R",m:0x01,fn:0x01}, cpop:{f:"R",m:0x01,fn:0x02}, rev8:{f:"R",m:0x01,fn:0x04},
  andn:{f:"R",m:0x01,fn:0x10}, orn:{f:"R",m:0x01,fn:0x11}, xnor:{f:"R",m:0x01,fn:0x12},
  min:{f:"R",m:0x01,fn:0x13}, max:{f:"R",m:0x01,fn:0x14}, minu:{f:"R",m:0x01,fn:0x15}, maxu:{f:"R",m:0x01,fn:0x16},
  sextb:{f:"R",m:0x01,fn:0x0E}, sexth:{f:"R",m:0x01,fn:0x0F}, zextb:{f:"R",m:0x01,fn:0x10}, zexth:{f:"R",m:0x01,fn:0x11},
  orcb:{f:"R",m:0x01,fn:0x12}, rol:{f:"R",m:0x01,fn:0x05}, ror:{f:"R",m:0x01,fn:0x06},
  slli:{f:"R",m:0x00,fn:0x1D}, srli:{f:"R",m:0x00,fn:0x1E}, srai:{f:"R",m:0x00,fn:0x1F},
  addw:{f:"R",m:0x00,fn:0x13}, subw:{f:"R",m:0x00,fn:0x14}, sllw:{f:"R",m:0x00,fn:0x15},
  srlw:{f:"R",m:0x00,fn:0x16}, sraw:{f:"R",m:0x00,fn:0x17}, mulw:{f:"R",m:0x00,fn:0x18},
  divw:{f:"R",m:0x00,fn:0x19}, divuw:{f:"R",m:0x00,fn:0x1A}, remw:{f:"R",m:0x00,fn:0x1B}, remuw:{f:"R",m:0x00,fn:0x1C},
  mulh:{f:"R",m:0x00,fn:0x0C}, mulhu:{f:"R",m:0x00,fn:0x0D}, mulhsu:{f:"R",m:0x00,fn:0x0E}, nor:{f:"R",m:0x00,fn:0x05},
  mv:{f:"R",m:0x02,fn:0x00}, neg:{f:"R",m:0x02,fn:0x01}, not:{f:"R",m:0x02,fn:0x02}, seqz:{f:"R",m:0x02,fn:0x05}, snez:{f:"R",m:0x02,fn:0x06},
  addi:{f:"I",m:0x2E}, andi:{f:"I",m:0x2F}, ori:{f:"I",m:0x30}, xori:{f:"I",m:0x31}, slti:{f:"I",m:0x32}, sltiu:{f:"I",m:0x33},
  lb:{f:"I",m:0x35}, lbu:{f:"I",m:0x36}, lh:{f:"I",m:0x37}, lhu:{f:"I",m:0x38}, lw:{f:"I",m:0x39}, lwu:{f:"I",m:0x3A}, ld:{f:"I",m:0x3B},
  sb:{f:"I",m:0x3C}, sh:{f:"I",m:0x3D}, sw:{f:"I",m:0x3E}, sd:{f:"I",m:0x3F},
  beq:{f:"B2",m:0x58}, bne:{f:"B2",m:0x59}, blt:{f:"B2",m:0x5A}, bge:{f:"B2",m:0x5B}, bltu:{f:"B2",m:0x5C}, bgeu:{f:"B2",m:0x5D}, bgt:{f:"B2",m:0x5E}, ble:{f:"B2",m:0x5F}, bgtu:{f:"B2",m:0x60}, bleu:{f:"B2",m:0x61},
  beqz:{f:"B1",m:0x62}, bnez:{f:"B1",m:0x63}, bltz:{f:"B1",m:0x64}, bgez:{f:"B1",m:0x65}, blez:{f:"B1",m:0x66}, bgtz:{f:"B1",m:0x67},
  b:{f:"J",m:0x68}, bl:{f:"J",m:0x69}, jirl:{f:"B2",m:0x6A}, jr:{f:"B1",m:0x6B},
  tbz:{f:"BT",m:0x6C}, tbnz:{f:"BT",m:0x6D},
  lu12i:{f:"U",m:0x6E}, auipc:{f:"U",m:0x6F}, movz:{f:"MZ",m:0x70,fn:0}, movk:{f:"MZ",m:0x71,fn:0},
  ldp:{f:"P",m:0x09}, stp:{f:"P",m:0x0A},
  ret:{f:"RAW",m:0x72},
  ecall:{f:"SYS",fn:0}, ebreak:{f:"SYS",fn:1}, wfi:{f:"SYS",fn:2}, fence:{f:"SYS",fn:3},
  "fence.i":{f:"SYS",fn:4}, pause:{f:"SYS",fn:5}, rdcycle:{f:"SYS",fn:6}, rdtime:{f:"SYS",fn:7},
  csel:{f:"CSEL",op:0}, cmov:{f:"CSEL",op:1}, cseli:{f:"CSELI"},
};
// 浮点指令（R 格式；编码与 isa_table.json 一致）
Object.assign(T, {
  "fadd.s":{f:"R",m:0x0B,fn:0x0}, "fsub.s":{f:"R",m:0x0B,fn:0x1}, "fmul.s":{f:"R",m:0x0B,fn:0x2}, "fdiv.s":{f:"R",m:0x0B,fn:0x3},
  "fmin.s":{f:"R",m:0x0B,fn:0x4}, "fmax.s":{f:"R",m:0x0B,fn:0x5}, "fsgnj.s":{f:"R",m:0x0B,fn:0x6}, "fsgnjn.s":{f:"R",m:0x0B,fn:0x7}, "fsgnjx.s":{f:"R",m:0x0B,fn:0x8}, "fsqrt.s":{f:"R",m:0x0B,fn:0x9},
  "fadd.d":{f:"R",m:0x0C,fn:0x0}, "fsub.d":{f:"R",m:0x0C,fn:0x1}, "fmul.d":{f:"R",m:0x0C,fn:0x2}, "fdiv.d":{f:"R",m:0x0C,fn:0x3},
  "fmin.d":{f:"R",m:0x0C,fn:0x4}, "fmax.d":{f:"R",m:0x0C,fn:0x5}, "fsgnj.d":{f:"R",m:0x0C,fn:0x6}, "fsgnjn.d":{f:"R",m:0x0C,fn:0x7}, "fsgnjx.d":{f:"R",m:0x0C,fn:0x8}, "fsqrt.d":{f:"R",m:0x0C,fn:0x9},
  "feq.s":{f:"R",m:0x16,fn:0x50}, "flt.s":{f:"R",m:0x16,fn:0x51}, "fle.s":{f:"R",m:0x16,fn:0x52}, "fne.s":{f:"R",m:0x16,fn:0x53},
  "feq.d":{f:"R",m:0x16,fn:0x60}, "flt.d":{f:"R",m:0x16,fn:0x61}, "fle.d":{f:"R",m:0x16,fn:0x62}, "fne.d":{f:"R",m:0x16,fn:0x63},
  "fcvt.d.w":{f:"R",m:0x18,fn:0x60}, "fcvt.d.wu":{f:"R",m:0x18,fn:0x64}, "fcvt.d.l":{f:"R",m:0x18,fn:0x68},
  "fcvt.w.d":{f:"R",m:0x18,fn:0x62}, "fcvt.wu.d":{f:"R",m:0x18,fn:0x66}, "fcvt.l.d":{f:"R",m:0x18,fn:0x6A},
  "fmv.x.d":{f:"R",m:0x19,fn:0x2}, "fmv.d.x":{f:"R",m:0x19,fn:0x3},
});

export function assemble(src) {
  return assemble2(src);
}

// 两遍式汇编：第一遍只算符号地址（允许 .quad 引用后面的标签），第二遍才发数据/编码
function assemble2(src) {
  const lines = src.split("\n");
  const symbols = {};
  let section = "text";
  let textAddr = 0, dataAddr = DATA_BASE, bssAddr = BSS_BASE;
  const textLines = [];  // {addr, line}
  const dataMap = [];    // {off, bytes}
  const out = { words: [], image: new Uint8Array(MEM_SIZE), symbols, textSize: 0, dataEnd: DATA_BASE };
  const cleanLine = (raw) => raw.replace(/#.*$/, "").replace(/\/\/.*$/, "").trim();
  const listCount = (ps) => { const s = ps.join(" ").trim(); return s ? s.split(",").map(x => x.trim()).filter(Boolean).length : 0; };
  const byteLen = (line) => {
    const parts = line.split(/\s+/); const d = parts[0].toLowerCase();
    if (d === ".byte") return listCount(parts.slice(1));
    if (d === ".half") return 2 * listCount(parts.slice(1));
    if (d === ".word" || d === ".4byte") return 4 * listCount(parts.slice(1));
    if (d === ".quad" || d === ".8byte") return 8 * listCount(parts.slice(1));
    if (d === ".ascii" || d === ".asciz" || d === ".string") {
      const s = line.slice(d.length).trim().replace(/^"/, "").replace(/"$/, "");
      const n = Array.from(unescapeStr(s)).length;
      return d === ".ascii" ? n : n + 1;
    }
    if (d === ".zero" || d === ".space") return Number(parts[1] || 0);
    return 0;
  };
  const applySection = (d, line) => {
    if (d === ".text") { section = "text"; return true; }
    if (d === ".data" || d === ".rodata") { section = "data"; return true; }
    if (d === ".bss") { section = "bss"; return true; }
    if (d === ".section") { section = /bss/.test(line) ? "bss" : /rodata|\.data/.test(line) ? "data" : "text"; return true; }
    return false;
  };

  // ---- 第一遍：符号地址 ----
  for (const raw of lines) {
    let line = cleanLine(raw);
    if (!line) continue;
    let m;
    while ((m = line.match(/^([.A-Za-z_][\w.$]*):\s*(.*)$/))) {
      symbols[m[1]] = section === "text" ? textAddr : section === "data" ? dataAddr : bssAddr;
      line = m[2].trim();
      if (!line) break;
    }
    if (!line) continue;
    if (line.startsWith(".")) {
      const parts = line.split(/\s+/); const d = parts[0].toLowerCase();
      if (applySection(d, line)) continue;
      if (section === "data") { dataAddr += byteLen(line); out.dataEnd = dataAddr; }
      else if (section === "bss") bssAddr += byteLen(line);
      continue;
    }
    const op = line.split(/\s+/)[0];
    textLines.push({ addr: textAddr, line });
    textAddr += 4 * (op === "la" ? 2 : op === "li" ? liWidth(line) : 1);
  }
  out.textSize = textAddr;
  out.lines = textLines;

  // ---- 第二遍：数据内容（符号此时全部已知）----
  section = "text";
  let daddr = DATA_BASE, baddr = BSS_BASE;
  const dataPush = (bytes) => {
    if (section === "data") { dataMap.push({ off: daddr, bytes }); daddr += bytes.length; }
    else if (section === "bss") { baddr += bytes.length; }
  };
  for (const raw of lines) {
    let line = cleanLine(raw);
    if (!line) continue;
    let mm;
    while ((mm = line.match(/^([.A-Za-z_][\w.$]*):\s*(.*)$/))) { line = mm[2].trim(); if (!line) break; }
    if (!line || !line.startsWith(".")) continue;
    const parts = line.split(/\s+/); const d = parts[0].toLowerCase();
    if (applySection(d, line)) continue;
    const list = () => parseList(parts.slice(1), symbols);
    if (d === ".byte") { dataPush(list().map(x => x & 0xff)); continue; }
    if (d === ".half") { dataPush(flattenN(2, list())); continue; }
    if (d === ".word" || d === ".4byte") { dataPush(flattenN(4, list())); continue; }
    if (d === ".quad" || d === ".8byte") { dataPush(flattenN(8, list())); continue; }
    if (d === ".ascii" || d === ".asciz" || d === ".string") {
      const s = line.slice(d.length).trim().replace(/^"/, "").replace(/"$/, "");
      const bytes = Array.from(unescapeStr(s), ch => ch.charCodeAt(0));
      if (d !== ".ascii") bytes.push(0);
      dataPush(bytes); continue;
    }
    if (d === ".zero" || d === ".space") { dataPush(new Array(Number(parts[1] || 0)).fill(0)); continue; }
  }

  // ---- 编码文本 ----
  const wordMap = new Map();
  for (const tl of textLines) {
    const w = encodeLine(tl.line, tl.addr, symbols, out);
    w.forEach((wd, i) => wordMap.set(tl.addr + 4 * i, wd));
  }
  const n = Math.max(...wordMap.keys()) / 4 + 1;
  const finalWords = new Array(n).fill(0n);
  for (const [addr, w] of wordMap) finalWords[addr / 4] = w;
  out.words = finalWords;
  for (const d of dataMap) for (let i = 0; i < d.bytes.length; i++) out.image[d.off + i] = d.bytes[i];
  out.memStart = DATA_BASE;
  out.memEnd = Math.max(out.dataEnd, BSS_BASE);
  return out;
}
function liWidth(line) {
  const parts = line.split(/\s+/);
  const raw = (parts[2] || "0").trim();
  if (!/^-?(0x[0-9a-fA-F]+|\d+)$/.test(raw)) return 2;   // 符号地址：按两条算
  const v = evalExpr(raw, {});
  return (v >= -2048 && v <= 2047) ? 1 : 2;
}
function parseList(ps, sym) { return ps.join(" ").split(",").map(s => evalExpr(s.trim(), sym || {})).filter(x => !isNaN(x)); }
function flattenN(n, xs) { const out = []; for (const x of xs) for (let i = 0; i < n; i++) out.push(Number((BigInt(x) >> BigInt(8 * i)) & 0xffn)); return out; }
function unescapeStr(s) { return s.replace(/\\n/g, "\n").replace(/\\t/g, "\t").replace(/\\r/g, "\r").replace(/\\\\/g, "\\").replace(/\\"/g, '"').replace(/\\0/g, "\0"); }
function evalExprStrict(s, sym) {
  const v = evalExpr(s, sym);
  if (Number.isNaN(v) || v === 0 && /^[.A-Za-z_]/.test(s.trim())) {
    const nm = s.trim().replace(/[+-].*$/, "");
    if (sym[nm] === undefined) throw new Error("未定义符号: " + nm);
  }
  return v;
}
function evalExpr(s, sym) {
  s = s.trim();
  let m = s.match(/^([.A-Za-z_][\w.$]*)$/); if (m) return sym[m[1]] !== undefined ? sym[m[1]] : 0;
  m = s.match(/^(-?)(?:0x([0-9a-fA-F]+)|(\d+))$/); if (m) { const v = m[2] ? parseInt(m[2], 16) : parseInt(m[3], 10); return m[1] === "-" ? -v : v; }
  m = s.match(/^([.A-Za-z_][\w.$]*)([+-])(?:0x([0-9a-fA-F]+)|(\d+))$/);
  if (m) { const base = sym[m[1]] || 0; const v = m[3] ? parseInt(m[3], 16) : parseInt(m[4], 10); return m[2] === "+" ? base + v : base - v; }
  return NaN;
}
function encodeLine(line, addr, sym, out) {
  const parts = line.split(/\s+/); const op = parts[0];
  const ops = line.slice(op.length).trim().split(",").map(s => s.trim()).filter(s => s !== "");
  // 伪指令
  if (op === "la") {
    const r = parseReg(ops[0]); const addrV = evalExpr(ops[1], sym);
    const [hi, lo] = splitImm32(addrV);
    return [enc.U(0x6E, { rd: r, imm19: hi & 0x7ffff }), enc.I(0x2E, 0, { rd: r, rs1: r, imm: lo })];
  }
  if (op === "li") {
    const r = parseReg(ops[0]); const v = evalExpr(ops[1], sym);
    if (v >= -2048 && v <= 2047) return [enc.I(0x2E, 0, { rd: r, rs1: 0, imm: v })];
    const [hi, lo] = splitImm32(v);
    return [enc.U(0x6E, { rd: r, imm19: hi & 0x7ffff }), enc.I(0x2E, 0, { rd: r, rs1: r, imm: lo })];
  }
  if (op === "nop") return [enc.I(0x2E, 0, { rd: 0, rs1: 0, imm: 0 })];
  if (op === "j") return [enc.J(0x68, { off25: (evalExprStrict(ops[0], sym) - addr) >> 2 })];
  if (op === "call") return [enc.J(0x69, { off25: (evalExprStrict(ops[0], sym) - addr) >> 2 })];
  if (op === "ret") return [enc.B1(0x72, { rs: 16, off19: 0 })];
  if (op === "ecall" || op === "ebreak" || op === "wfi" || op === "fence" || op === "fence.i" || op === "pause" || op === "rdcycle" || op === "rdtime") {
    const fn = { ecall:0, ebreak:1, wfi:2, fence:3, "fence.i":4, pause:5, rdcycle:6, rdtime:7 }[op];
    const rd = ops[0] ? parseReg(ops[0]) : 0;
    return [enc.R(0x04, fn, { rd, rs1: 0, rs2: 0 })];
  }
  if (op === "csel" || op === "cmov") {
    const cr = parseInt((op === "cmov" ? ops[2] : ops[3]).replace(/^c/, ""), 10);
    const inv = (op === "cmov" ? ops[3] : ops[4]) === "inv" ? 1 : 0;
    const opn = op === "cmov" ? 1 : 0;
    const rs2 = op === "cmov" ? 0 : parseReg(ops[2]);
    return [enc.R(0x03, (cr<<3)|(inv<<2)|opn, { rd: parseReg(ops[0]), rs1: parseReg(ops[1]), rs2 })];
  }
  if (op === "cseli") {
    const cr = parseInt(ops[3].replace(/^c/, ""), 10);
    const imm8 = evalExpr(ops[2], sym) & 0xff;
    return [enc.I(0x52, 0, { rd: parseReg(ops[0]), rs1: parseReg(ops[1]), imm: (cr<<8)|imm8 })];
  }
  const t = T[op];
  if (!t) throw new Error("未知助记符: " + op + " | " + line);
  const isMem = ops.length >= 2 && /\([^)]*\)$/.test(ops[ops.length - 1]);
  if (t.f === "R") {
    const rd = parseReg(ops[0]), rs1 = ops[1] ? parseReg(ops[1]) : 0;
    let rs2 = 0;
    if (ops[2] !== undefined) rs2 = /^-?[0-9]|^0x/.test(ops[2]) ? evalExpr(ops[2], sym) : parseReg(ops[2]);
    return [enc.R(t.m, t.fn, { rd, rs1, rs2 })];
  }
  if (t.f === "I") {
    if (isMem) {
      const m = ops[ops.length - 1].match(/^(-?(?:0x[0-9a-fA-F]+|\d+))\(([\w$]+)\)$/);
      if (!m) throw new Error("坏内存操作数: " + line);
      const imm = evalExpr(m[1], sym), base = parseReg(m[2]);
      return [enc.I(t.m, 0, { rd: parseReg(ops[0]), rs1: base, imm })];
    }
    const imm = evalExpr(ops[2], sym);
    return [enc.I(t.m, 0, { rd: parseReg(ops[0]), rs1: parseReg(ops[1]), imm })];
  }
  if (t.f === "U") {
    // lu12i/auipc 的操作数就是 imm19（已是高 12 位），不再右移
    const v = evalExpr(ops[1], sym);
    return [enc.U(t.m, { rd: parseReg(ops[0]), imm19: v })];
  }
  if (t.f === "MZ") { const raw = (ops[2] || "0"); const sh = /lsl/i.test(raw) ? Number(raw.replace(/\D/g, "")) / 16 : Number(raw.replace(/\D/g, "")); return [enc.MZ(t.m, t.fn, { rd: parseReg(ops[0]), imm16: evalExpr(ops[1], sym), sh })]; }
  if (t.f === "B2") {
    const rs1 = parseReg(ops[0]), rs2 = parseReg(ops[1]);
    // jirl 的第三操作数是“相对 rs1 的立即偏移（字节）”，不是绝对目标；其它 B2 是分支目标地址
    const off13 = op === "jirl" ? (evalExpr(ops[2], sym) >> 2) : ((evalExpr(ops[2], sym) - addr) >> 2);
    return [enc.B2(t.m, { rs1, rs2, off13 })];
  }
  if (t.f === "B1") {
    const rs = parseReg(ops[0]);
    // jr 的第二操作数是立即偏移；条件分支是目标标签
    const off = op === "jr" ? (evalExpr(ops[1], sym) >> 2) : ((evalExpr(ops[1], sym) - addr) >> 2);
    return [enc.B1(t.m, { rs, off19: off })];
  }
  if (t.f === "J") { const target = evalExprStrict(ops[0], sym); return [enc.J(t.m, { off25: (target - addr) >> 2 })]; }
  if (t.f === "BT") { const rs = parseReg(ops[0]); const bit = evalExpr(ops[1], sym); const target = evalExpr(ops[2], sym); return [enc.BT(t.m, { rs, bit, off13: (target - addr) >> 2 })]; }
  if (t.f === "P") { const m = ops[1].match(/^(-?\d+)\((\w+)\)$/); const rd = parseReg(ops[0]); return [enc.P(t.m, { rd, base: parseReg(m[2]), imm13: Number(m[1]) >> 3 })]; }
  if (t.f === "RAW") return [BigInt(t.m) | (16n << 26n)];
  throw new Error("未实现格式: " + op);
}
