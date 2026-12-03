// RM 汇编器 v1.3（RM 编码规范 v1.3.1）
// 设计：编码逻辑不手写，全部委托给 utils/isa-v13.cjs 的参考编码器；
//       助记符/操作数格式表从 isa-v13.json 派生（单一数据源，杜绝汇编器表与编码表漂移）。
// 支持 .text/.data/.rodata/.bss 段、符号、两遍汇编、伪指令（j/call/jr/ret/li/la/nop、
// bgt/ble/bgtu/bleu、fne/fgt/fge、fld/fsw 等 FP 访存别名、fmv.* -> mv）。
// 输出：{ words: BigInt[]（text）, image: Uint8Array（内存初始镜像）, symbols: {name: addr}, textSize, ... }
import { readFileSync } from "node:fs";
import { fileURLToPath } from "node:url";
import { createRequire } from "node:module";

const require = createRequire(import.meta.url);
const { encode: encodeV13 } = require("./utils/isa-v13.cjs");

export const DATA_BASE = 0x10000;   // .data 起始
export const BSS_BASE  = 0x20000;   // .bss 起始
export const MEM_SIZE  = 0x100000;  // 1MB 模拟内存

// ---------------- 寄存器 ----------------
const ABI = { ra: 16, fp: 17, sp: 18, gp: 19, tp: 20 };
for (let i = 0; i < 8; i++) ABI["a" + i] = 21 + i;
for (let i = 0; i < 15; i++) ABI["t" + i] = 29 + i;
for (let i = 0; i < 16; i++) ABI["s" + i] = 44 + i;
ABI.t15 = 60; ABI.t16 = 61; ABI.t17 = 62;

function parseReg(s) {
  const t = String(s).trim();
  if (ABI[t] !== undefined) return ABI[t];
  const m = /^(?:r|f)(\d+)$/.exec(t);           // ADR-001：rN 与 fN 是同一个 64 寄存器文件
  if (m) {
    const n = Number(m[1]);
    if (n > 63) throw new Error("寄存器越界: " + t);
    return n;
  }
  throw new Error("坏寄存器: " + t);
}
function condNum(s) {
  const m = /^c(1[0-5]|[0-9])$/.exec(String(s).trim());
  if (!m) throw new Error("坏条件寄存器: " + s);
  return Number(m[1]);
}

// ---------------- 从 isa-v13.json 派生助记符/操作数格式表 ----------------
// 每个助记符的操作数按参考汇编串的形态分类：
//   reg     rN/fN 寄存器（也接受 ABI 名）
//   cond    cN 条件寄存器
//   imm     裸立即数（按原值编码）
//   rel     +N / -N 形式：相对当前 PC 的字节偏移（也接受符号 => 目标地址-PC）
//   mem     imm(base) 访存（按访问大小由参考编码器缩放）
//   amoaddr (base) AMO/CAS 地址
function classifyOperand(op) {
  const t = op.trim();
  if (/^[rf]\d+$/.test(t)) return "reg";
  if (/^c\d+$/.test(t)) return "cond";
  if (/^\([^()]+\)$/.test(t)) return "amoaddr";
  if (/^[^()]+\([^()]+\)$/.test(t)) return "mem";
  if (/^[+-](?:0x[0-9a-fA-F]+|\d+)$/.test(t)) return "rel";
  return "imm";
}

function splitInsn(text) {
  const s = text.trim().replace(/\s+/g, " ");
  const sp = s.indexOf(" ");
  if (sp < 0) return { mn: s.toLowerCase(), ops: [] };
  const rest = s.slice(sp + 1).trim();
  return {
    mn: s.slice(0, sp).toLowerCase(),
    ops: rest ? rest.split(",").map((x) => x.trim()).filter(Boolean) : [],
  };
}

const INSN = new Map();   // mnemonic -> { kinds, encoding, cls }
(function loadIsaTable() {
  const jsonPath = fileURLToPath(new URL("./isa-v13.json", import.meta.url));
  const table = JSON.parse(readFileSync(jsonPath, "utf8"));
  if (!table || !Array.isArray(table.instructions)) throw new Error("isa-v13.json 格式错误: " + jsonPath);
  for (const row of table.instructions) {
    const { mn, ops } = splitInsn(row.assembly);
    INSN.set(mn, { kinds: ops.map(classifyOperand), encoding: row.encoding, cls: row.class });
  }
})();

// 伪指令/别名表（规范第 4 节；不占编码）
const ALIAS_LOADSTORE = {      // FP 访存并入整数访存：按宽度同名映射
  flb8: "lb", fsb8: "sb",
  flh: "lh",  fsh: "sh",
  flw: "lw",  fsw: "sw",
  fld: "ld",  fsd: "sd",
};
const SWAP_BRANCH = { bgt: "blt", ble: "bge", bgtu: "bltu", bleu: "bgeu" }; // 交换 rs1/rs2
const FP_CMP_FMT = /^(s|d|h|bf)$/;

// ---------------- 表达式 ----------------
function evalExpr(s, sym) {
  s = String(s).trim();
  let m = /^([.A-Za-z_][\w.$]*)$/.exec(s);
  if (m) return sym && sym[m[1]] !== undefined ? sym[m[1]] : NaN;
  m = /^(-?)(0x[0-9a-fA-F]+|\d+)$/.exec(s);
  if (m) {
    const v = /^0x/i.test(m[2]) ? parseInt(m[2].slice(2), 16) : parseInt(m[2], 10);
    return m[1] === "-" ? -v : v;
  }
  m = /^([.A-Za-z_][\w.$]*)\s*([+-])\s*(0x[0-9a-fA-F]+|\d+)$/.exec(s);
  if (m) {
    const base = sym && sym[m[1]];
    if (base === undefined) return NaN;
    const v = /^0x/i.test(m[3]) ? parseInt(m[3].slice(2), 16) : parseInt(m[3], 10);
    return m[2] === "+" ? base + v : base - v;
  }
  return NaN;
}
function evalStrict(s, sym, line) {
  const v = evalExpr(s, sym);
  if (Number.isNaN(v)) throw new Error("无法求值" + (line ? "（" + line + "）" : "") + ": " + s);
  return v;
}
function tryEval(s, sym) {
  const v = evalExpr(s, sym);
  return Number.isNaN(v) ? null : v;
}
// 分支/跳转偏移：纯数字（含带 +/- 前缀）= 字节偏移（与测试向量一致）；符号表达式 = 目标地址 - PC
function evalPcRel(raw, sym, addr, line) {
  const s = String(raw).trim();
  let m = /^([+-])(0x[0-9a-fA-F]+|\d+)$/.exec(s);
  if (m) {
    const v = /^0x/i.test(m[2]) ? parseInt(m[2].slice(2), 16) : parseInt(m[2], 10);
    return m[1] === "-" ? -v : v;
  }
  m = /^(0x[0-9a-fA-F]+|\d+)$/.exec(s);
  if (m) return /^0x/i.test(m[1]) ? parseInt(m[1].slice(2), 16) : parseInt(m[1], 10);
  return evalStrict(s, sym, line) - addr;
}

// ---------------- 编码（委托参考编码器） ----------------
function encOne(canonical, line) {
  try {
    return BigInt(encodeV13(canonical) >>> 0);
  } catch (e) {
    throw new Error("编码失败 [" + canonical + "] " + e.message + (line ? " | " + line : ""));
  }
}
function renderOperand(kind, raw, addr, sym, line) {
  const t = String(raw).trim();
  switch (kind) {
    case "reg": {
      try { return "r" + parseReg(t); }
      catch (e) {
        // csrrwi/csrrsi/csrrci 的第三操作数在参考汇编里写作寄存器，但也允许裸数字 imm5
        const v = tryEval(t, sym);
        if (v !== null) return String(v);
        throw e;
      }
    }
    case "cond": return "c" + condNum(t);
    case "imm": return String(evalStrict(t, sym, line));
    case "rel": return String(evalPcRel(t, sym, addr, line));
    case "mem": {
      const m = /^([^()]*)\(([^()]+)\)$/.exec(t);
      if (!m) throw new Error("坏内存操作数: " + t + (line ? " | " + line : ""));
      const off = m[1].trim() === "" ? 0 : evalStrict(m[1], sym, line);
      return off + "(r" + parseReg(m[2]) + ")";
    }
    case "amoaddr": {
      const m = /^\(([^()]+)\)$/.exec(t);
      if (!m) throw new Error("坏原子地址操作数: " + t + (line ? " | " + line : ""));
      return "(r" + parseReg(m[1]) + ")";
    }
    default: throw new Error("未知操作数类型: " + kind);
  }
}
function encodeViaTable(mn, ops, addr, sym, line) {
  const t = INSN.get(mn);
  if (!t) throw new Error("未知助记符: " + mn + (line ? " | " + line : ""));
  let kinds = t.kinds;
  // ecall/ebreak/.../rdcycle/rdtime 允许显式写 rd（参考编码器支持）
  if (kinds.length === 0 && ops.length === 1) kinds = ["reg"];
  if (kinds.length !== ops.length) {
    throw new Error("操作数个数不符: " + mn + " 需要 " + kinds.length + " 个，得到 " + ops.length +
      (line ? " | " + line : ""));
  }
  const rendered = ops.map((o, i) => renderOperand(kinds[i], o, addr, sym, line));
  const canonical = mn + (rendered.length ? " " + rendered.join(", ") : "");
  return [encOne(canonical, line)];
}

// li/la 物化序列：I-ALU 立即数只有 imm11（[-1024, 1023]），
// 少数低 12 位残差需要 lu12i + 多条 addi（最多 3 条 addi）。
function splitAddends(r) {
  const out = [];
  while (r > 1023n) { out.push(1023n); r -= 1023n; }
  while (r < -1024n) { out.push(-1024n); r += 1024n; }
  out.push(r);
  return out;
}
// li/la: 支持任意 64 位常量。
// 1) [-1024,1023] -> addi；2) 可用 lu12i+addi；3) 否则按 12 位分组：lu12i 0 + (slli 12 + addi)×6。
function liPlan(v, rd) {
  const val = typeof v === "bigint" ? v : BigInt(v);
  // RM 没有恒零寄存器：小立即数也要先 lu12i rd, 0 得到零。
  if (val >= -1024n && val <= 1023n)
    return ["lu12i r" + rd + ", 0", "addi r" + rd + ", r" + rd + ", " + String(val)];
  let hi = val >= 0n ? val / 4096n : -((-val + 4095n) / 4096n);
  let r = val - hi * 4096n;
  if (r >= 2048n) { hi += 1n; r -= 4096n; }
  if (hi >= -131072n && hi <= 131071n) {
    const seq = ["lu12i r" + rd + ", " + String(hi)];
    if (r !== 0n)
      for (const lo of splitAddends(r))
        seq.push("addi r" + rd + ", r" + rd + ", " + String(lo));
    return seq;
  }
  const seq = ["lu12i r" + rd + ", 0"];
  for (let i = 5n; i >= 0n; i--) {
    if (i !== 5n) seq.push("slli r" + rd + ", r" + rd + ", 12");
    const g = (val >> (12n * i)) & 0xfffn;
    if (g !== 0n) for (const lo of splitAddends(g)) seq.push("addi r" + rd + ", r" + rd + ", " + String(lo));
  }
  return seq;
}
function parseBigImm(raw) {
  let s = raw.trim();
  let neg = false;
  if (s.startsWith("-")) { neg = true; s = s.slice(1); }
  else if (s.startsWith("+")) s = s.slice(1);
  const v = s.startsWith("0x") || s.startsWith("0X") ? BigInt(s) : BigInt(s);
  return neg ? -v : v;
}
function liWordCount(op, ops, sym) {
  if (ops.length < 2) return 1;
  try {
    return liPlan(parseBigImm(ops[1]), 0).length;
  } catch {
    // 符号操作数：符号已知时用符号值估算实际长度（保证布局迭代收敛）
    try {
      const v = evalStrict(ops[1], sym, null);
      return liPlan(BigInt(Math.trunc(v)), 0).length;
    } catch {
      return 32;
    }
  }
}
function isFne(mn) { return /^fne\.(s|d|h|bf)$/.test(mn); }

// 单条源语句展开成多少条 32 位指令（第一遍布局用）
function instructionWords(op, ops, sym) {
  const mn = op.toLowerCase();
  if (mn === "la" || mn === "li") return liWordCount(op, ops, sym);
  if (isFne(mn)) return 2;                 // feq + xori（无取反编码，展开实现）
  return 1;
}

// 单条源语句 -> 指令字数组（第二遍；符号此时全部已知）
function encodeInstruction(op, ops, addr, sym, line) {
  const mn = op.toLowerCase();
  // 1) v1.3 表内指令
  if (INSN.has(mn)) return encodeViaTable(mn, ops, addr, sym, line);
  // 2) 表外别名
  if (ALIAS_LOADSTORE[mn]) return encodeViaTable(ALIAS_LOADSTORE[mn], ops, addr, sym, line);
  if (mn.startsWith("fmv.")) return encodeViaTable("mv", ops, addr, sym, line);
  if (SWAP_BRANCH[mn]) {
    if (ops.length !== 3) throw new Error("操作数个数不符: " + mn + (line ? " | " + line : ""));
    return encodeViaTable(SWAP_BRANCH[mn], [ops[1], ops[0], ops[2]], addr, sym, line);
  }
  let m = /^f(gt|ge)\.(s|d|h|bf)$/.exec(mn);
  if (m && FP_CMP_FMT.test(m[2])) {
    // fgt a,b == flt b,a；fge a,b == fle b,a
    return encodeViaTable((m[1] === "gt" ? "flt" : "fle") + "." + m[2], [ops[0], ops[2], ops[1]], addr, sym, line);
  }
  if (isFne(mn)) {
    // fne = !feq，编码层没有取反操作 -> feq + xori rd, rd, 1
    if (ops.length !== 3) throw new Error("操作数个数不符: " + mn + (line ? " | " + line : ""));
    const rd = "r" + parseReg(ops[0]);
    const feq = encOne("feq." + mn.slice(4) + " " + rd + ", r" + parseReg(ops[1]) + ", r" + parseReg(ops[2]), line);
    const xori = encOne("xori " + rd + ", " + rd + ", 1", line);
    return [feq, xori];
  }
  // 3) 跳转伪指令
  if (mn === "j" || mn === "b" || mn === "call" || mn === "bl") {
    if (ops.length !== 1) throw new Error("操作数个数不符: " + mn + (line ? " | " + line : ""));
    const rd = (mn === "call" || mn === "bl") ? 16 : 0;
    return [encOne("jal r" + rd + ", " + evalPcRel(ops[0], sym, addr, line), line)];
  }
  if (mn === "jr") {
    if (ops.length !== 1) throw new Error("操作数个数不符: jr" + (line ? " | " + line : ""));
    return [encOne("jalr r0, r" + parseReg(ops[0]) + ", 0", line)];
  }
  if (mn === "ret") return [encOne("jalr r0, r16, 0", line)];
  if (mn === "nop") return [encOne("addi r0, r0, 0", line)];
  // 4) 立即数物化
  if (mn === "li" || mn === "la") {
    if (ops.length !== 2) throw new Error("操作数个数不符: " + mn + (line ? " | " + line : ""));
    const rd = parseReg(ops[0]);
    const key = ops[1].trim();
    const v = (sym && Object.prototype.hasOwnProperty.call(sym, key))
      ? evalStrict(ops[1], sym, line)
      : parseBigImm(ops[1]);
    return liPlan(v, rd).map((c) => encOne(c, line));
  }
  throw new Error("未知助记符: " + op + (line ? " | " + line : ""));
}

// ---------------- 汇编器本体 ----------------
function splitText(src) {
  return src.split("\n");
}
const LIST_COUNT = (ps) => {
  const s = ps.join(" ").trim();
  return s ? s.split(",").map((x) => x.trim()).filter(Boolean).length : 0;
};
function unescapeStr(s) {
  return s.replace(/\\n/g, "\n").replace(/\\t/g, "\t").replace(/\\r/g, "\r")
    .replace(/\\\\/g, "\\").replace(/\\"/g, '"').replace(/\\0/g, "\0");
}
// 数据指令占用的字节数（只对 .data/.bss 有意义）
function byteLen(line) {
  const parts = line.split(/\s+/);
  const d = parts[0].toLowerCase();
  if (d === ".byte") return LIST_COUNT(parts.slice(1));
  if (d === ".half") return 2 * LIST_COUNT(parts.slice(1));
  if (d === ".word" || d === ".4byte") return 4 * LIST_COUNT(parts.slice(1));
  if (d === ".quad" || d === ".8byte") return 8 * LIST_COUNT(parts.slice(1));
  if (d === ".ascii" || d === ".asciz" || d === ".string") {
    const raw = line.slice(d.length).trim().replace(/^"/, "").replace(/"$/, "");
    const n = Array.from(unescapeStr(raw)).length;
    return d === ".ascii" ? n : n + 1;
  }
  if (d === ".zero" || d === ".space") return Number(parts[1] || 0);
  return 0;
}
function sectionOf(d, line) {
  if (d === ".text") return "text";
  if (d === ".data" || d === ".rodata") return "data";
  if (d === ".bss") return "bss";
  if (d === ".section") return /bss/.test(line) ? "bss" : /rodata|\.data/.test(line) ? "data" : "text";
  return null;
}
function evalList(ps, sym) {
  return ps.join(" ").split(",").map((s) => evalExpr(s.trim(), sym)).filter((x) => !Number.isNaN(x));
}
function flattenN(n, xs) {
  const out = [];
  for (const x of xs) for (let i = 0; i < n; i++) out.push(Number((BigInt(x) >> BigInt(8 * i)) & 0xffn));
  return out;
}

// 解析源文件为 item 流（标签、数据指令、文本指令）
function parseItems(src) {
  const items = [];
  for (const raw of splitText(src)) {
    let line = raw.replace(/#.*$/, "").replace(/\/\/.*$/, "").trim();
    if (!line) continue;
    let m;
    while ((m = line.match(/^([.A-Za-z_][\w.$]*):\s*(.*)$/))) {
      items.push({ type: "label", name: m[1] });
      line = m[2].trim();
      if (!line) break;
    }
    if (!line) continue;
    if (line.startsWith(".")) {
      items.push({ type: "dir", text: line });
      continue;
    }
    const sp = line.search(/\s/);
    const op = sp < 0 ? line : line.slice(0, sp);
    const rest = sp < 0 ? "" : line.slice(sp + 1).trim();
    items.push({ type: "insn", op, ops: rest ? rest.split(",").map((s) => s.trim()).filter(Boolean) : [], srcLine: line });
  }
  return items;
}
// 第一遍布局：给定每条指令的字数，计算标签地址与各段范围
function layoutPass(items, widths) {
  const symbols = {};
  let section = "text";
  let textAddr = 0, dataAddr = DATA_BASE, bssAddr = BSS_BASE, dataEnd = DATA_BASE;
  const textItems = [];
  const dirItems = [];
  for (let i = 0; i < items.length; i++) {
    const it = items[i];
    if (it.type === "label") {
      symbols[it.name] = section === "text" ? textAddr : section === "data" ? dataAddr : bssAddr;
      continue;
    }
    if (it.type === "dir") {
      const d = it.text.split(/\s+/)[0].toLowerCase();
      const ns = sectionOf(d, it.text);
      if (ns) { section = ns; continue; }
      const n = byteLen(it.text);
      if (section === "data") { it.addr = dataAddr; dataAddr += n; dataEnd = dataAddr; }
      else if (section === "bss") { it.addr = bssAddr; bssAddr += n; }
      it.section = section;
      dirItems.push(it);
      continue;
    }
    textItems.push({ op: it.op, ops: it.ops, srcLine: it.srcLine, addr: textAddr });
    textAddr += 4 * (widths[i] || 1);
  }
  return { symbols, textAddr, dataEnd, textItems, dirItems };
}

export function assemble(src) {
  const items = parseItems(String(src));
  // 迭代布局：li/la 展开长度依赖符号地址，而符号地址又依赖前面指令长度 —— 取不动点
  let widths = items.map(() => 0);
  let prevSym = {};
  let layout = null;
  for (let iter = 0; iter < 12; iter++) {
    widths = items.map((it) => (it.type === "insn" ? instructionWords(it.op, it.ops, prevSym) : 0));
    layout = layoutPass(items, widths);
    const settled = items.every((it, i) =>
      it.type !== "insn" || instructionWords(it.op, it.ops, layout.symbols) === widths[i]);
    if (settled) break;
    prevSym = layout.symbols;
  }
  const symbols = layout.symbols;

  const out = {
    words: [],
    image: new Uint8Array(MEM_SIZE),
    symbols,
    textSize: layout.textAddr,
    dataEnd: layout.dataEnd,
  };
  out.lines = layout.textItems.map((t) => ({ addr: t.addr, line: t.srcLine }));

  // 数据内容（符号此时已知）
  for (const it of layout.dirItems) {
    if (it.section !== "data") continue;
    const d = it.text.split(/\s+/)[0].toLowerCase();
    const parts = it.text.split(/\s+/);
    let bytes = null;
    if (d === ".byte") bytes = evalList(parts.slice(1), symbols).map((x) => x & 0xff);
    else if (d === ".half") bytes = flattenN(2, evalList(parts.slice(1), symbols));
    else if (d === ".word" || d === ".4byte") bytes = flattenN(4, evalList(parts.slice(1), symbols));
    else if (d === ".quad" || d === ".8byte") bytes = flattenN(8, evalList(parts.slice(1), symbols));
    else if (d === ".ascii" || d === ".asciz" || d === ".string") {
      const raw = it.text.slice(d.length).trim().replace(/^"/, "").replace(/"$/, "");
      bytes = Array.from(unescapeStr(raw), (ch) => ch.charCodeAt(0));
      if (d !== ".ascii") bytes.push(0);
    } else if (d === ".zero" || d === ".space") bytes = new Array(Number(parts[1] || 0)).fill(0);
    if (!bytes) continue;
    if (it.addr + bytes.length > MEM_SIZE) throw new Error("数据超出内存: " + it.text);
    for (let i = 0; i < bytes.length; i++) out.image[it.addr + i] = bytes[i];
  }

  // 文本编码
  const words = new Array(layout.textAddr / 4).fill(0n);
  const nop = encOne("addi r0, r0, 0");
  for (let k = 0; k < layout.textItems.length; k++) {
    const ti = layout.textItems[k];
    const end = k + 1 < layout.textItems.length ? layout.textItems[k + 1].addr
                                               : layout.textAddr;
    const planned = (end - ti.addr) / 4;
    const ws = encodeInstruction(ti.op, ti.ops, ti.addr, symbols, ti.srcLine);
    if (ws.length > planned)
      throw new Error("内部错误：伪指令展开长度超出 " + ti.op + " | " + ti.srcLine);
    for (let i = 0; i < ws.length; i++) words[ti.addr / 4 + i] = ws[i];
    // 符号未知时按上限预留的长度，用 nop 填充
    for (let i = ws.length; i < planned; i++) words[ti.addr / 4 + i] = nop;
  }
  out.words = words;
  out.memStart = DATA_BASE;
  out.memEnd = Math.max(out.dataEnd, BSS_BASE);
  return out;
}

export default assemble;
