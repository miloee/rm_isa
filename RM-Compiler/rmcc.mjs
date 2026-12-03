#!/usr/bin/env node
// RM 编译器 v2：LLVM IR（含全局/结构体/switch/alloca）-> RM 汇编
// 流水线：模块解析 -> 条件执行 pass -> 指令选择（栈式） -> 汇编+数据段
import { readFileSync, writeFileSync } from "node:fs";

// ---------------- 类型布局 ----------------
const tsize = new Map([["i1",1],["i8",1],["i16",2],["i32",4],["i64",8],["ptr",8],["float",4],["double",8]]);
function sizeofT(ty, types) {
  if (!ty) return 8;
  if (tsize.has(ty)) return tsize.get(ty);
  if (ty.startsWith("[")) { const m = ty.match(/^\[\s*(\d+)\s+x\s+(.+)\]$/); return Number(m[1]) * sizeofT(m[2], types); }
  if (types.has(ty)) return types.get(ty).size;
  return 8;
}
function alignOf(ty, types) {
  const s = sizeofT(ty, types) || 8;
  return s >= 8 ? 8 : s;
}
function layoutStruct(fields, types) {
  let off = 0, maxA = 1;
  const offs = [];
  for (const f of fields) {
    const a = alignOf(f, types); maxA = Math.max(maxA, a);
    off = Math.ceil(off / a) * a;
    offs.push(off);
    off += sizeofT(f, types);
  }
  return { offs, fields, size: Math.ceil(off / maxA) * maxA, align: maxA };
}
// GEP 偏移分解：常量部分 + 动态项
export function gepParts(tyTok, idxs, types) {
  let offConst = 0; const terms = []; let cur = tyTok;
  const elemOf = (ty) => { const m = ty && ty.match(/^[s*d+s+xs+(.+)]$/); return m ? m[1] : null; };
  for (let k = 0; k < idxs.length; k++) {
    const idx = idxs[k];
    if (k > 0 && cur && cur.startsWith("%") && types.has(cur)) {
      const st = types.get(cur);
      if (/^\d+$/.test(idx)) { const f = Number(idx); offConst += st.offs[f] || 0; cur = st.fields[f] || "i8"; continue; }
      break;
    }
    const stride = (k === 0) ? sizeofT(cur, types) : (elemOf(cur) ? sizeofT(elemOf(cur), types) : sizeofT(cur, types));
    if (/^-?\d+$/.test(idx)) offConst += Number(idx) * stride; else terms.push({ v: idx, stride });
    const e = elemOf(cur);
    if (e) cur = e; else if (cur && cur.startsWith("%") && types.has(cur)) cur = types.get(cur).fields[0] || "i8";
  }
  return { offConst, terms };
}

// ---------------- 模块解析 ----------------
export function parseModule(text) {
  const lines = text.split("\n");
  const mod = { globals: [], types: new Map(), funcs: [] };
  let cur = null, curBB = null;
  // 预扫描所有 %struct 定义并解析（结构体可以引用后面才定义的结构体，必须按依赖顺序布局）
  {
    const typeDefs = new Map();
    const stripT = (l) => l.replace(/;.*$/, "").trim();
    for (const raw of lines) {
      const mm = stripT(raw).match(/^(%\w[\w.]*)\s*=\s*type\s*\{(.*)\}$/);
      if (mm) {
        const fields = mm[2].split(/,(?![^\[]*\])/).map(s => s.trim()).filter(Boolean);
        if (!typeDefs.has(mm[1])) typeDefs.set(mm[1], fields);
      }
    }
    const resolve = (name, stack) => {
      if (mod.types.has(name) || stack.includes(name)) return;
      const fields = typeDefs.get(name);
      if (!fields) return;
      for (const f of fields) {
        for (const ref of (f.match(/%[\w.]+/g) || [])) if (typeDefs.has(ref)) resolve(ref, stack.concat([name]));
      }
      mod.types.set(name, layoutStruct(fields, mod.types));
    };
    for (const nm of typeDefs.keys()) resolve(nm, []);
  }
  const strip = (l) => l.replace(/;.*$/, "")
    .replace(/,?\s*![\w.]+\s*!\d+/g, "")
    .replace(/,?\s*![\w.]+(?!\s*\d)/g, "")
    .replace(/\s+#\d+\s*$/, "")
    .trim();
  for (let li = 0; li < lines.length; li++) {
    let line = strip(lines[li]);
    if (!line) continue;
    // 跨行 switch：把后续行拼接到 ] 结束
    if (/^switch\b/.test(line) && !line.includes("]")) {
      while (li + 1 < lines.length) {
        const nxt = strip(lines[++li]);
        if (!nxt) continue;
        line += " " + nxt;
        if (nxt.includes("]")) break;
      }
    }
    let m;
    // 类型定义 %struct.X = type { ... }
    if ((m = line.match(/^(%\w[\w.]*)\s*=\s*type\s*\{(.*)\}$/))) {
      const name = m[1]; const fields = m[2].split(/,(?![^\[]*\])/).map(s => s.trim()).filter(Boolean);
      mod.types.set(name, layoutStruct(fields, mod.types));
      continue;
    }
    // 全局变量/常量
    if ((m = line.match(/^(@[\w.$]+)\s*=\s*(.*?)\s+(?:constant|global)\s+(.*)$/))) {
      if (/\bexternal\b/.test(m[2])) continue;   // extern 声明不是定义，不能重复发射数据
      mod.globals.push(parseGlobal(m[1], m[3], mod.types));
      continue;
    }
    // 函数
    if (/^define\b/.test(line)) {
      // 函数定义行可能带 calling convention、internal、unnamed_addr、属性组等，参数里还有 captures(...)
      // 这里按括号配对找参数表的右括号，避免正则回溯踩到嵌套括号
      const am = line.match(/@([\w.$]+)\(/);
      let ps = "";
      if (am) {
        const start = line.indexOf("(", am.index + am[0].length - 1);
        let depth = 0, end = -1;
        for (let ci = start; ci < line.length; ci++) {
          if (line[ci] === "(") depth++;
          else if (line[ci] === ")") { depth--; if (depth === 0) { end = ci; break; } }
        }
        ps = end > start ? line.slice(start + 1, end).trim() : "";
      }
      cur = { name: am ? am[1] : "?", params: [], blocks: [], values: new Map() };
      if (ps) for (const p of ps.split(/,(?![^(]*\))/)) {
        const ty = (p.match(/\b(i\d+|ptr|float|double)\b/) || [])[1];
        const nm = (p.match(/%[\w.]+/g) || []).pop();
        if (ty && nm) { const pr = { ty, name: nm }; cur.params.push(pr); cur.values.set(nm, { ty }); }
      }
      mod.funcs.push(cur); curBB = null; continue;
    }
    if (!cur) continue;
    if (line === "}") { cur = null; continue; }
    if ((m = line.match(/^([\w.]+):/))) { curBB = { label: m[1], instrs: [] }; cur.blocks.push(curBB); continue; }
    if (!curBB) { curBB = { label: "entry", instrs: [] }; cur.blocks.push(curBB); }
    line = expandConstExprs(line, cur, mod);
    const ins = parseIns(line, cur, mod);
    if (ins) curBB.instrs.push(ins);
    else if (!/^declare\b/.test(line)) console.error("[rmcc] 未解析:", line.slice(0, 120));
  }
  for (const fn of mod.funcs) {
    // 常量表达式指令统一插到入口块最前面（先算好，phi 入边拷贝时才有值）
    if (fn.ceInstrs && fn.ceInstrs.length && fn.blocks.length) fn.blocks[0].instrs.unshift(...fn.ceInstrs);
    const labels = new Set(fn.blocks.map(b => b.label));
    const entry = fn.blocks[0]?.label;
    for (const b of fn.blocks) for (const i of b.instrs) if (i.op === "phi") for (const inc of i.inc) if (!labels.has(inc.bb)) inc.bb = entry;
  }
  return mod;
}
function readType(s) {
  s = s.trim();
  if (s[0] === "[") {
    let d = 0;
    for (let i = 0; i < s.length; i++) {
      if (s[i] === "[") d++;
      else if (s[i] === "]") { d--; if (d === 0) return [s.slice(0, i+1), s.slice(i+1)]; }
    }
    return [s, ""];
  }
  const m = s.match(/^(%[\w.]+|i\d+|ptr|float|double|void)\s*(.*)$/s);
  return m ? [m[1], m[2]] : ["i64", s];
}
function parseGlobal(name, rest, types) {
  let ty = "i64", init = "0", isStr = false, strBytes = null;
  // 字符串常量
  let mm = rest.match(/^\[\s*(\d+)\s+x\s+i8\]\s+c"((?:[^"\\]|\\.)*)"/);
  if (mm) {
    isStr = true;
    strBytes = Array.from(unescape(mm[2]), ch => ch.charCodeAt(0));
    ty = "[ " + mm[1] + " x i8 ]";
  } else {
    const [tyTok, tailRaw] = readType(rest);
    ty = tyTok.trim();
    let tail = (tailRaw || "0").trim();
    tail = tail.replace(/,\s*align\s+\d+.*$/, "").replace(/^zeroinitializer$/, "0").trim();
    init = tail || "0";
  }
  return { name, ty, init, isStr, strBytes, size: sizeofT(ty, types) };
}
// LLVM IR 的字符串转义是 \XX 十六进制（\0A=换行、\22=引号、\5C=反斜杠）
function unescape(s) { return s.replace(/\\([0-9a-fA-F]{2})/g, (m, h) => String.fromCharCode(parseInt(h, 16))); }

// ---------------- 指令解析 ----------------
// 把 IR 中的常量表达式（如 load i32, ptr getelementptr (...)) 展开成独立指令
function expandConstExprs(line, fn, mod) {
  let m;
  // 常量表达式都是“常量基址 + 常量偏移”，与所在块无关；统一收进函数入口块，
  // 否则 phi 入边上的常量表达式会在目标块里才算，入边拷贝时槽里还是旧值。
  fn.ceInstrs = fn.ceInstrs || [];
  const re = /(getelementptr(?:\s+\w+)*)\s*\(([^()]*)\)/;
  while ((m = re.exec(line))) {
    const inner = m[2];
    const parts = inner.split(",").map(s => s.trim());
    const tyTok = parts[0];
    const base = (parts[1] || "").replace(/^ptr\s+/, "");
    const idxs = parts.slice(2).map(x => x.replace(/^(?:i\d+|%[\w.]+)\s+/, ""));
    fn.__ce = (fn.__ce || 0) + 1;
    const tmp = "%ce" + fn.__ce;
    fn.ceInstrs.push({ op: "gep", ty: "ptr", dst: tmp, base, typeTok: tyTok, idxs, types: mod.types });
    line = line.replace(m[0], tmp);
  }
  // 其它常量表达式：RM 里指针和整数是同一 64 位表示，ptrtoint/inttoptr/bitcast 都直接取源操作数
  line = line.replace(/ptrtoint\s*\(\s*ptr\s+([%@][\w.$]+)\s+to\s+i\d+\s*\)/g, "$1");
  line = line.replace(/inttoptr\s*\(\s*i\d+\s+([%@][\w.$]+|-?\d+)\s+to\s+ptr\s*\)/g, "$1");
  line = line.replace(/bitcast\s*\(\s*ptr\s+([%@][\w.$]+)\s+to\s+ptr\s*\)/g, "$1");
  return line;
}
function parseIns(line, fn, mod) {
  let m, r;
  if (/^(?:tail\s+|musttail\s+|notail\s+)?call\s+void\s+@llvm\.assume\b/.test(line)) return { op:"nop" };
  if ((r = line.match(/^(%[\w.]+)\s*=\s*phi\s+(\w+)\s+(.*)$/))) {
    const inc = []; const re = /\[\s*(%[\w.]+|@[\w.]+|-?\d+(?:\.\d*)?(?:[eE][-+]?\d+)?|true|false|null|undef|poison)\s*,\s*%([\w.]+)\s*\]/g; let x;
    while ((x = re.exec(r[3]))) inc.push({ v: x[1], bb: x[2] });
    if (inc.length === 0) console.error("[rmcc] phi 未解析: " + line.slice(0, 120));
    return { op:"phi", dst:r[1], ty:r[2], inc };
  }
  if ((r = line.match(/^(%[\w.]+)\s*=\s*alloca\s+([^,]+)(?:,\s*align\s+\d+)?$/)))
    return { op:"alloca", dst:r[1], ty:r[2].trim(), size: sizeofT(r[2].trim(), mod.types) };
  m = line.match(/^(%[\w.]+)\s*=\s*(.+)$/);
  const body = m ? m[2] : line, dst = m ? m[1] : null;
  if ((r = body.match(/^switch\s+(\w+)\s+([^,]+),\s*label\s+%([\w.]+)\s*\[(.*)\]$/))) {
    const cases = []; const re = /(\w+)\s+(-?\d+),\s*label\s+%([\w.]+)/g; let x;
    while ((x = re.exec(r[4]))) cases.push({ ty: x[1], val: x[2], label: x[3] });
    return { op:"switch", ty:r[1], val:r[2].trim(), def:r[3], cases };
  }
  if ((r = body.match(/^(add|sub|mul|and|or|xor|shl|lshr|ashr|sdiv|udiv|srem|urem)\s+(?:\w+\s+)*(\w+)\s+([^,]+),\s*(.+)$/)))
    return { op:r[1], ty:r[2], dst, a:r[3].trim(), b:r[4].trim() };
  if ((r = body.match(/^icmp\s+(?:(?:samesign|nuw|nsw)\s+)*(\w+)\s+(\w+)\s+([^,]+),\s*(.+)$/)))
    return { op:"icmp", cond:r[1], ty:r[2], dst, a:r[3].trim(), b:r[4].trim() };
  if ((r = body.match(/^select\s+\w+\s+([^,]+),\s*(\w+)\s+([^,]+),\s*\w+\s+(.+)$/)))
    return { op:"select", ty:r[2], dst, c:r[1].trim(), a:r[3].trim(), b:r[4].trim() };
  if ((r = body.match(/^load\s+(?:volatile\s+|atomic\s+)*(\w+),\s*ptr\s+([^,\s]+)/))) return { op:"load", ty:r[1], dst, addr:r[2] };
  if ((r = body.match(/^store\s+(?:volatile\s+|atomic\s+)*(\w+)\s+([^,]+),\s*ptr\s+([^,\s]+)/))) return { op:"store", ty:r[1], val:r[2].trim(), addr:r[3] };
  if ((r = body.match(/^getelementptr\s+(?:inbounds\s+)?(?:nuw\s+)?(?:nusw\s+)?(.+)$/))) {
    const s = r[1];
    const tyTok = (s.match(/^(%[\w.]+|\[[^\]]+\]|i\d+|ptr|float|double)/) || [])[1];
    const rest = s.slice(tyTok ? tyTok.length : 0);
    const parts = rest.split(",").map(x => x.trim()).filter(Boolean);
    const base = (parts[0] || "").replace(/^ptr\s+/, "");
    const idxs = parts.slice(1).map(x => x.replace(/^(?:i\d+|%[\w.]+)\s+/, ""));
    return { op:"gep", ty:"ptr", dst, base, typeTok:tyTok, idxs, types:mod.types };
  }
  if ((r = body.match(/^(?:tail\s+|musttail\s+|notail\s+)?call\s+[^@%]*?(@[\w.$]+|%[\w.]+)\((.*)\)$/))) {
    // 返回类型被忽略；r[1]=callee, r[2]=args
    const args = []; const astr = (r[2] || "").trim();
    if (astr) for (const a of astr.split(/,(?![^(]*\))/)) {
      const am = a.match(/(i\d+|ptr|float|double)\s+(?:[\w.()]+\s+)*?(%[\w.]+|@[\w.]+|-?\d+(?:\.\d*)?(?:[eE][-+]?\d+)?|-?f?0x[0-9a-fA-F]+)\s*$/);
      if (am) args.push({ ty: am[1], v: am[2] });
    }
    return { op:"call", ty:"i32", dst, callee: r[1].startsWith("@") ? r[1].slice(1) : r[1], args };
  }
  if ((r = body.match(/^ret\s+(\w+)\s+(.+)$/))) return { op:"ret", ty:r[1], val:r[2].trim() };
  if (/^ret\s+void$/.test(body)) return { op:"ret", ty:"void" };
  if ((r = body.match(/^br\s+i1\s+([^,]+),\s*label\s+%([\w.]+),\s*label\s+%([\w.]+)$/))) return { op:"brcond", cond:r[1].trim(), t:r[2], f:r[3] };
  if ((r = body.match(/^br\s+label\s+%([\w.]+)$/))) return { op:"br", target:r[1] };
  if ((r = body.match(/^(zext|sext|trunc)\s+(?:[\w.]+\s+)*?(i\d+|ptr)\s+(%[\w.]+|@[\w.]+|-?\d+)\s+to\s+(\w+)$/))) return { op:r[1], srcTy:r[2], ty:r[4], dst, a:r[3].trim() };
  if ((r = body.match(/^(ptrtoint|inttoptr|bitcast|addrspacecast)\s+\w+\s+(\S+)\s+to\s+(\w+)$/))) return { op:"bitcast", ty:r[3], dst, a:r[2] };
  if ((r = body.match(/^(uitofp|sitofp|fptoui|fptosi|fpext|fptrunc|fneg)\s+(?:[\w.]+\s+)*([\w.]+)\s+(%[\w.]+|@[\w.]+|-?\d+(?:\.\d+)?(?:e[-+]?\d+)?|-?f?0x[0-9a-fA-F]+)\s*(?:to\s+([\w.]+))?$/))) return { op:"fp1", k:r[1], srcTy:r[2], ty:r[4] || "i64", dst, a:r[3].trim() };
  if ((r = body.match(/^(fadd|fsub|fmul|fdiv|frem)\s+(?:[\w.]+\s+)*([\w.]+)\s+([^,]+),\s*(.+)$/))) return { op:"fp2", k:r[1], ty:r[2], dst, a:r[3].trim(), b:r[4].trim() };
  if ((r = body.match(/^fcmp\s+(?:[\w.]+\s+)*(\w+)\s+(\w+)\s+([^,]+),\s*(.+)$/))) return { op:"fpcmp", cond:r[1], ty:r[2], dst, a:r[3].trim(), b:r[4].trim() };
  if ((r = body.match(/^freeze\s+\w+\s+(.+)$/))) return { op:"copy", dst, a:r[1].trim() };
  if ((r = body.match(/^unreachable$/))) return { op:"unreachable" };
  return null;
}

// ---------------- 条件执行 pass ----------------
export function ifConvert(fn) {
  const byLabel = new Map(fn.blocks.map(b => [b.label, b]));
  let n = 0;
  const PURE = new Set(["add","sub","and","or","xor","icmp","load","gep","zext","sext","trunc","select","shl","lshr","ashr"]);
  for (const b of fn.blocks) {
    const ins = b.instrs.find(i => i.op === "brcond");
    if (!ins) continue;
    const T = byLabel.get(ins.t), E = byLabel.get(ins.f);
    if (!T || !E) continue;
    const tReal = T.instrs.filter(i => !["br"].includes(i.op));
    const eReal = E.instrs.filter(i => !["br"].includes(i.op));
    if (tReal.length !== 1 || eReal.length !== 1) continue;
    if (!PURE.has(tReal[0].op) || !PURE.has(eReal[0].op)) continue;
    const tbr = T.instrs.find(i => i.op === "br"), ebr = E.instrs.find(i => i.op === "br");
    if (!tbr || !ebr || tbr.target !== ebr.target) continue;
    const M = byLabel.get(tbr.target);
    if (!M) continue;
    const phi = M.instrs.find(i => i.op === "phi" && i.inc.length === 2 && i.inc.some(x => x.bb === T.label) && i.inc.some(x => x.bb === E.label));
    if (!phi) continue;
    const tv = phi.inc.find(x => x.bb === T.label).v, ev = phi.inc.find(x => x.bb === E.label).v;
    b.instrs = b.instrs.filter(i => i !== ins).concat([{ op:"select", dst:phi.dst, ty:phi.ty, c:ins.cond, a:tv, b:ev }]);
    M.instrs = M.instrs.map(i => i === phi ? { op:"cp", dst:phi.dst, ty:phi.ty, a:phi.dst } : i);
    phi.inc = [{ v: phi.dst, bb: b.label }];
    n++;
  }
  return n;
}

// ---------------- 代码生成 ----------------
const ARG = ["r21","r22","r23","r24","r25","r26","r27","r28"];
const RET = "r21", SP = "r18", RA = "r16";
export function codegen(func, mod) {
  if (!process.env.RM_NO_IFC) ifConvert(func);
  const out = [];
  const linesData = [];
  const slot = new Map();
  const T0 = "r29", T1 = "r30", T2 = "r31";
  let frame = 0, allocaOff = 0;
  const isSym = (v) => typeof v === "string" && v.startsWith("@");
  const isLit = (v) => /^-?\d+$/.test(String(v));
  // 收集所有值
  const vals = new Set(func.params.map(p => p.name));
  for (const b of func.blocks) for (const i of b.instrs) {
    if (i.dst && !i.dst.startsWith("%")) { /* skip */ }
    if (i.dst) vals.add(i.dst);
    for (const k of ["a","b","c","addr","val"]) if (i[k] && String(i[k]).startsWith("%")) vals.add(i[k]);
    if (i.cond && i.cond.startsWith("%")) vals.add(i.cond);
    if (i.args) for (const a of i.args) if (a.v.startsWith("%")) vals.add(a.v);
    if (i.inc) for (const x of i.inc) if (x.v.startsWith("%")) vals.add(x.v);
    if (i.op === "alloca") allocaOff += Math.max(8, Math.ceil(i.size / 8) * 8);
  }
  // 帧内布局（全部相对 sp 正偏移）：[0, arrTotal) 数组区，其后是值槽，最后是保存的 ra
  const allocaAddr = new Map();
  let arrTotal = 0;
  for (const bb of func.blocks) for (const ins of bb.instrs) {
    if (ins.op !== "alloca") continue;
    const sz = Math.max(8, Math.ceil(ins.size / 8) * 8);
    allocaAddr.set(ins.dst, arrTotal);
    arrTotal += sz;
  }
  // phi 入边拷贝必须“同时”完成（可能有 x=phi(...,y), y=phi(...,x) 这种交换），
  // 先全部读到临时槽，再写正式槽。临时槽放在 alloca 区末尾。
  let maxPhi = 0;
  for (const b of func.blocks) maxPhi = Math.max(maxPhi, b.instrs.filter(i => i.op === "phi").length);
  const phiBase = arrTotal;
  arrTotal += maxPhi * 8;
  let off = arrTotal;
  for (const v of vals) { off += 8; slot.set(v, off); }
  // 最后一格值槽之后必须留出 8 字节给保存的 ra（frame-8），否则最后一个槽会盖掉返回地址
  frame = Math.ceil((off + 16) / 16) * 16;
  const hasCall = func.blocks.some(b => b.instrs.some(i => i.op === "call" && i.callee && !i.callee.startsWith("llvm.")));
  const L = (l) => ".L" + func.name + "_" + l;
  const E = (s) => out.push("  " + s);
  // I-ALU 只有 imm11（[-1024,1023]）：超出的低 12 位残差拆成多条 addi
  const split11 = (r) => {
    const out = [];
    while (r > 1023) { out.push(1023); r -= 1023; }
    while (r < -1024) { out.push(-1024); r += 1024; }
    out.push(r);
    return out;
  };
  const loadImm = (reg, v) => {
    v = Number(v);
    if (!Number.isSafeInteger(v) || v < -2147483648 || v > 2147483647) { loadImm64(reg, BigInt(Math.trunc(v))); return; }
    if (v >= -1024 && v <= 1023) { E("addi  " + reg + ", r0, " + v); return; }
    const hi = Math.round(v / 4096);
    const lo = v - hi * 4096;
    if (hi < -131072 || hi > 131071) { E("li    " + reg + ", " + v); return; }   // lu12i 只有 imm18，超出交给 li
    E("lu12i " + reg + ", " + hi);
    if (lo !== 0) for (const a of split11(lo)) E("addi  " + reg + ", " + reg + ", " + a);
  };
  // 64 位立即数：v1.3 无 movz/movk，用 li 让汇编器展开（lu12i + addi/slli 序列）
  const loadImm64 = (reg, v) => {
    const s = BigInt.asIntN(64, BigInt(v));
    if (s >= -2147483648n && s <= 2147483647n) { loadImm(reg, Number(s)); return; }
    E("li    " + reg + ", " + String(s));
  };
  const isHexFPLit = (s) => /^-?f?0x[0-9a-fA-F]{8}(?:[0-9a-fA-F]{8})?$/.test(String(s).trim());
  const fpBits = (v) => {
    const s = String(v).trim();
    if (isHexFPLit(s)) {
      const neg = s.startsWith("-");
      const hex = s.replace(/^-/, "").replace(/^f?0x/, "");
      if (hex.length === 16) { let x = BigInt("0x" + hex); if (neg) x = BigInt.asUintN(64, -x); return x; }
      // 32 位 float 位模式：先还原成 float 再拓宽为 double
      const u = parseInt(hex, 16) >>> 0;
      const f32 = new DataView(new ArrayBuffer(4)); f32.setUint32(0, u, true);
      const val = f32.getFloat32(0, true);
      const b = new DataView(new ArrayBuffer(8)); b.setFloat64(0, neg ? -val : val, true); return b.getBigUint64(0, true);
    }
    const b = new DataView(new ArrayBuffer(8)); b.setFloat64(0, Number(v), true); return b.getBigUint64(0, true);
  };
  const isFPLit = (v) => { const s = String(v).trim(); return isHexFPLit(s) || (/^-?(?:\d+\.\d*|\.\d+|\d+)(?:[eE][-+]?\d+)?$/.test(s) && /[.eE]/.test(s)); };
  // 统一寄存器文件：FP 操作数就是整数寄存器的位视图（fN 是 rN 的别名）
  const F = (ireg) => "f" + ireg.slice(1);
  const loadFP = (_freg, ireg, v) => {
    if (isFPLit(v)) loadImm64(ireg, fpBits(v)); else loadOp(ireg, v);
  };
  // i8/i16/i32 结果符号扩展（寄存器是 64 位）
  // 注意：ISA 的 slli/srai 是 32 位 W 形式，64 位归一化必须用寄存器移位
  const SH = "r28";
  const zx = (reg, ty) => {
    const w = { i1:1, i8:8, i16:16, i32:32 }[ty] || 0;
    if (!w || w >= 64) return;
    loadImm(SH, 64 - w);
    E("sll   " + reg + ", " + reg + ", " + SH);
    E("srl   " + reg + ", " + reg + ", " + SH);
  };
  const norm = (ty, reg) => {
    const sh = ty === "i32" ? 32 : ty === "i8" ? 56 : ty === "i16" ? 48 : 0;
    if (!sh) return;
    loadImm(SH, sh);
    E("sll   " + reg + ", " + reg + ", " + SH);
    E("sra   " + reg + ", " + reg + ", " + SH);
  };
  // 帧偏移可能超过 imm12：用 r63 作为地址暂存
  const memAddr = (o) => { if (o >= -2048 && o <= 2047) return false; loadImm("r63", o); E("add r63, sp, r63"); return true; };
  const memLoad = (reg, o) => { const big = memAddr(o); E("ld    " + reg + ", " + (big ? "0(r63)" : o + "(sp)")); };
  const memStore = (reg, o) => { const big = memAddr(o); E("sd    " + reg + ", " + (big ? "0(r63)" : o + "(sp)")); };
  const loadOp = (reg, v) => {
    if (isLit(v)) { loadImm(reg, Number(v)); return; }
    if (v === "true") { loadImm(reg, 1); return; }
    if (v === "false" || v === "null" || v === "undef" || v === "poison" || v === "none") { loadImm(reg, 0); return; }
    if (isFPLit(v)) { loadImm64(reg, fpBits(v)); return; }
    if (isSym(v)) { E("la    " + reg + ", " + v.slice(1)); return; }
    const s = slot.get(v);
    if (s === undefined) { loadImm(reg, 0); return; }
    memLoad(reg, s);
  };
  const storeVal = (reg, v) => { const s = slot.get(v); if (s === undefined) return; memStore(reg, s); };

  out.push(func.name + ":");
  if (frame <= 1023) E("addi  sp, sp, -" + frame); else { loadImm(T2, -frame); E("add  sp, sp, " + T2); }
  if (hasCall) memStore(RA, frame - 8);   // 帧大时偏移超过 imm12，必须走 memStore
  func.params.forEach((p, i) => { if (i < 8) storeVal(ARG[i], p.name); });

  const blockMap = new Map(func.blocks.map(b => [b.label, b]));
  const emitEdge = (from, to) => {
    const tb = blockMap.get(to);
    if (!tb) return;
    const copies = [];
    for (const ins of tb.instrs) {
      if (ins.op !== "phi") continue;
      const inc = ins.inc.find(x => x.bb === from);
      if (!inc) continue;
      copies.push({ dst: ins.dst, v: inc.v });
    }
    if (copies.length === 0) return;
    // 第一阶段：把入边值读进临时槽（此时正式槽还是旧值）
    copies.forEach((c, i) => { loadOp(T0, c.v); memStore(T0, phiBase + i * 8); });
    // 第二阶段：临时槽写回正式槽
    copies.forEach((c, i) => { memLoad(T0, phiBase + i * 8); storeVal(T0, c.dst); });
  };
  // switch 辅助：生成比较链
  for (const bb of func.blocks) {
    out.push(L(bb.label) + ":");
    for (const ins of bb.instrs) {
      switch (ins.op) {
        case "cp": case "phi": case "nop": break;
        case "copy": { loadOp(T0, ins.a); storeVal(T0, ins.dst); break; }
        case "alloca": {
          const a = allocaAddr.has(ins.dst) ? allocaAddr.get(ins.dst) : -8;
          if (a >= -1024 && a <= 1023) E("addi  " + T0 + ", sp, " + a);
          else { loadImm("r63", a); E("add  " + T0 + ", sp, r63"); }
          storeVal(T0, ins.dst); break;
        }
        case "add": case "sub": case "mul": case "and": case "or": case "xor": {
          loadOp(T0, ins.a); loadOp(T1, ins.b);
          E(ins.op + "   " + T2 + ", " + T0 + ", " + T1); norm(ins.ty, T2); storeVal(T2, ins.dst); break;
        }
        case "sdiv": case "udiv": case "srem": case "urem": {
          const op = { sdiv:"div", udiv:"divu", srem:"rem", urem:"remu" }[ins.op];
          loadOp(T0, ins.a); loadOp(T1, ins.b);
          if (ins.op === "udiv" || ins.op === "urem") { zx(T0, ins.ty); zx(T1, ins.ty); }
          E(op + "   " + T2 + ", " + T0 + ", " + T1); norm(ins.ty, T2); storeVal(T2, ins.dst); break;
        }
        case "shl": case "lshr": case "ashr": {
          const op = { shl:"sll", lshr:"srl", ashr:"sra" }[ins.op];
          loadOp(T0, ins.a); loadOp(T1, ins.b);
          if (ins.op !== "ashr") zx(T0, ins.ty);   // 无符号移位前清掉符号扩展位
          E(op + "   " + T2 + ", " + T0 + ", " + T1); norm(ins.ty, T2); storeVal(T2, ins.dst); break;
        }
        case "icmp": {
          const c = ins.cond;
          loadOp(T0, ins.a); loadOp(T1, ins.b);
          // 槽里存的是 64 位符号扩展值：窄类型的比较必须先按宽度归一到有/无符号语义
          if (c === "slt" || c === "sgt" || c === "sle" || c === "sge") { norm(ins.ty, T0); norm(ins.ty, T1); }
          else if (c === "ult" || c === "ugt" || c === "ule" || c === "uge") { zx(T0, ins.ty); zx(T1, ins.ty); }
          if (c === "slt") E("slt   " + T2 + ", " + T0 + ", " + T1);
          else if (c === "ult") E("sltu  " + T2 + ", " + T0 + ", " + T1);
          else if (c === "sge" || c === "uge") { E((c==="sge"?"slt   ":"sltu  ") + T2 + ", " + T1 + ", " + T0); E("xori  " + T2 + ", " + T2 + ", 1"); }
          else if (c === "sgt" || c === "ugt") E((c==="sgt"?"slt   ":"sltu  ") + T2 + ", " + T1 + ", " + T0);
          else if (c === "sle" || c === "ule") { E((c==="sle"?"slt   ":"sltu  ") + T2 + ", " + T1 + ", " + T0); E("xori  " + T2 + ", " + T2 + ", 1"); }
          else if (c === "eq") { E("xor   " + T2 + ", " + T0 + ", " + T1); E("seqz  " + T2 + ", " + T2); }
          else if (c === "ne") { E("xor   " + T2 + ", " + T0 + ", " + T1); E("snez  " + T2 + ", " + T2); }
          storeVal(T2, ins.dst); break;
        }
        case "select": {
          loadOp("r1", ins.c); loadOp(T0, ins.a); loadOp(T1, ins.b);
          E("csel  " + T2 + ", " + T0 + ", " + T1 + ", c1"); storeVal(T2, ins.dst); break;
        }
        case "load": {
          loadOp(T0, ins.addr);
          const ldop = { i8:"lbu", i16:"lhu", i32:"lw", i64:"ld", ptr:"ld" }[ins.ty] || "ld";
          E(ldop + (ldop.length===3?"   ":"    ") + T1 + ", 0(" + T0 + ")"); storeVal(T1, ins.dst); break;
        }
        case "store": {
          loadOp(T0, ins.val); loadOp(T1, ins.addr);
          const stop = { i8:"sb", i16:"sh", i32:"sw", i64:"sd", ptr:"sd" }[ins.ty] || "sd";
          E(stop + "    " + T0 + ", 0(" + T1 + ")"); break;
        }
        case "gep": {
          const { offConst, terms } = gepParts(ins.typeTok, ins.idxs, mod.types);
          loadOp(T0, ins.base);
          for (const tm of terms) {
            loadOp(T1, tm.v);
            if (tm.stride !== 1) { loadImm(T2, tm.stride); E("mul   " + T1 + ", " + T1 + ", " + T2); }
            E("add   " + T0 + ", " + T0 + ", " + T1);
          }
          if (offConst) { loadImm(T1, offConst); E("add   " + T0 + ", " + T0 + ", " + T1); }
          storeVal(T0, ins.dst); break;
        }
        case "bitcast": { loadOp(T0, ins.a); storeVal(T0, ins.dst); break; }
        case "fp1": {
          // 浮点值在槽里存 8 字节原始位模式；统一寄存器文件下 fN 就是 rN 的别名，直接搬运位型
          const k = ins.k;
          if (k === "sitofp" || k === "uitofp") {
            loadOp(T0, ins.a);
            const src64 = /i64|ptr/.test(ins.srcTy || "");
            const op = k === "sitofp" ? (src64 ? "fcvt.d.l " : "fcvt.d.w ") : (src64 ? "fcvt.d.l " : "fcvt.d.wu ");
            E(op + F(T2) + ", " + T0); storeVal(T2, ins.dst);
          } else if (k === "fptosi" || k === "fptoui") {
            loadFP("f1", T0, ins.a);
            const dst64 = /i64/.test(ins.ty || "");
            const op = k === "fptosi" ? (dst64 ? "fcvt.l.d " : "fcvt.w.d ") : (dst64 ? "fcvt.l.d " : "fcvt.wu.d ");
            E(op + T2 + ", " + F(T0)); storeVal(T2, ins.dst);
          } else if (k === "fpext" || k === "fptrunc") {
            // 所有浮点统一按 double 表示，宽度转换是恒等
            loadOp(T0, ins.a); storeVal(T0, ins.dst);
          } else if (k === "fneg") {
            loadOp(T0, ins.a); loadImm64("r63", 0x8000000000000000n);
            E("xor   " + T2 + ", " + T0 + ", r63"); storeVal(T2, ins.dst);
          }
          break;
        }
        case "fp2": {
          loadFP("f1", T0, ins.a); loadFP("f2", T1, ins.b);
          const m = { fadd:"fadd.d", fsub:"fsub.d", fmul:"fmul.d", fdiv:"fdiv.d" }[ins.k];
          E((m || "fdiv.d") + " " + F(T2) + ", " + F(T0) + ", " + F(T1));
          storeVal(T2, ins.dst); break;
        }
        case "fpcmp": {
          loadFP("f1", T0, ins.a); loadFP("f2", T1, ins.b);
          const c = ins.cond;
          const uno = () => { E("fne.d " + T0 + ", " + F(T0) + ", " + F(T0)); E("fne.d " + T1 + ", " + F(T1) + ", " + F(T1)); E("or    " + T2 + ", " + T0 + ", " + T1); };
          const withUno = (body) => { body(); E("mv    r63, " + T2); uno(); E("or    " + T2 + ", " + T2 + ", r63"); };
          if (c === "true") E("addi  " + T2 + ", r0, 1");
          else if (c === "false") E("addi  " + T2 + ", r0, 0");
          else if (c === "uno") uno();
          else if (c === "ord") { uno(); E("xori  " + T2 + ", " + T2 + ", 1"); }
          else if (c === "oeq") E("feq.d " + T2 + ", " + F(T0) + ", " + F(T1));
          else if (c === "ueq") withUno(() => E("feq.d " + T2 + ", " + F(T0) + ", " + F(T1)));
          else if (c === "one" || c === "une") E("fne.d " + T2 + ", " + F(T0) + ", " + F(T1));
          else if (c === "olt") E("flt.d " + T2 + ", " + F(T0) + ", " + F(T1));
          else if (c === "ult") withUno(() => E("flt.d " + T2 + ", " + F(T0) + ", " + F(T1)));
          else if (c === "ole") E("fle.d " + T2 + ", " + F(T0) + ", " + F(T1));
          else if (c === "ule") withUno(() => E("fle.d " + T2 + ", " + F(T0) + ", " + F(T1)));
          else if (c === "ogt") E("flt.d " + T2 + ", " + F(T1) + ", " + F(T0));
          else if (c === "ugt") withUno(() => E("flt.d " + T2 + ", " + F(T1) + ", " + F(T0)));
          else if (c === "oge") E("fle.d " + T2 + ", " + F(T1) + ", " + F(T0));
          else if (c === "uge") withUno(() => E("fle.d " + T2 + ", " + F(T1) + ", " + F(T0)));
          else E("addi  " + T2 + ", r0, 0");
          storeVal(T2, ins.dst); break;
        }
        case "zext": {
          loadOp(T0, ins.a);
          const zb = { i1:1, i8:8, i16:16, i32:32 }[ins.srcTy] || 0;
          if (zb && zb < 64) { loadImm(SH, 64 - zb); E("sll   " + T0 + ", " + T0 + ", " + SH); E("srl   " + T0 + ", " + T0 + ", " + SH); }
          storeVal(T0, ins.dst); break;
        }
        case "sext": {
          loadOp(T0, ins.a);
          const sb = { i1:1, i8:8, i16:16, i32:32 }[ins.srcTy] || 0;
          if (sb && sb < 64) { loadImm(SH, 64 - sb); E("sll   " + T0 + ", " + T0 + ", " + SH); E("sra   " + T0 + ", " + T0 + ", " + SH); }
          storeVal(T0, ins.dst); break;
        }
        case "trunc": {
          loadOp(T0, ins.a); norm(ins.ty, T0); storeVal(T0, ins.dst); break;
        }
        case "call": {
          if (ins.callee.startsWith("llvm.")) {
            const nm = ins.callee;
            const a0 = ins.args[0] ? ins.args[0].v : "0";
            const a1 = ins.args[1] ? ins.args[1].v : "0";
            if (nm.startsWith("llvm.abs")) {
              loadOp(T0, a0); E("slt   r1, " + T0 + ", r0"); E("neg   " + T1 + ", " + T0);
              E("csel  " + T2 + ", " + T1 + ", " + T0 + ", c1"); storeVal(T2, ins.dst);
            } else if (nm.includes("max") || nm.includes("min")) {
              const signed = nm.includes("smax") || nm.includes("smin");
              const isMax = nm.includes("max");
              const cmp = signed ? "slt" : "sltu";
              loadOp(T0, a0); loadOp(T1, a1);
              if (isMax) { E(cmp + "   r1, " + T0 + ", " + T1); E("csel  " + T2 + ", " + T1 + ", " + T0 + ", c1"); }
              else { E(cmp + "   r1, " + T1 + ", " + T0); E("csel  " + T2 + ", " + T0 + ", " + T1 + ", c1"); }
              storeVal(T2, ins.dst);
            } else if (nm.startsWith("llvm.fabs")) {
              loadFP("f1", T0, a0); E("fsgnjx.d " + F(T2) + ", " + F(T0) + ", " + F(T0)); storeVal(T2, ins.dst);
            } else if (nm.startsWith("llvm.fma") || nm.startsWith("llvm.fmuladd")) {
              const a2 = ins.args[2] ? ins.args[2].v : "0";
              loadFP("f1", T0, a0); loadFP("f2", T1, a1); loadFP("f3", T2, a2);
              E("fmul.d f63, " + F(T0) + ", " + F(T1)); E("fadd.d " + F(T2) + ", f63, " + F(T2)); storeVal(T2, ins.dst);
            } else if (nm.startsWith("llvm.sqrt")) {
              loadFP("f1", T0, a0); E("fsqrt.d " + F(T2) + ", " + F(T0)); storeVal(T2, ins.dst);
            } else if (nm.startsWith("llvm.ctlz")) { loadOp(T0, a0); E("clz   " + T2 + ", " + T0); storeVal(T2, ins.dst); }
            else if (nm.startsWith("llvm.cttz")) { loadOp(T0, a0); E("ctz   " + T2 + ", " + T0); storeVal(T2, ins.dst); }
            else if (nm.startsWith("llvm.ctpop")) { loadOp(T0, a0); E("cpop  " + T2 + ", " + T0); storeVal(T2, ins.dst); }
            else if (nm.startsWith("llvm.bswap")) { loadOp(T0, a0); E("rev8  " + T2 + ", " + T0); storeVal(T2, ins.dst); }
            else if (nm.startsWith("llvm.memcpy") || nm.startsWith("llvm.memset")) {
              // 走库函数：memcpy/memset 由桩提供
              const fn = nm.startsWith("llvm.memcpy") ? "memcpy" : "memset";
              const aa = ins.args.map(x => x.v);
              loadOp(ARG[0], aa[0]); loadOp(ARG[1], aa[1]); loadOp(ARG[2], aa[2] || "0");
              E("bl    " + fn);
            }
            break;
          }
          if (ins.callee.startsWith("%")) {
            // 间接调用：函数指针先装进 r2，再 jalr（RM 的间接跳转带链接，rd=ra 即 bl 的间接形式）
            loadOp("r2", ins.callee);
            ins.args.forEach((a, i) => { if (i < 8) loadOp(ARG[i], a.v); });
            E("jalr  ra, r2, 0");
          } else {
            ins.args.forEach((a, i) => { if (i < 8) loadOp(ARG[i], a.v); });
            E("bl    " + ins.callee);
          }
          if (ins.dst) storeVal(RET, ins.dst);
          break;
        }
        case "ret": { if (ins.val) loadOp(RET, ins.val); E("b     " + L("epi")); break; }
        case "br": emitEdge(bb.label, ins.target); E("b     " + L(ins.target)); break;
        case "brcond": {
          loadOp(T0, ins.cond);
          E("bnez  " + T0 + ", " + L("e" + bb.label + "_" + ins.t));
          emitEdge(bb.label, ins.f); E("b     " + L(ins.f));
          out.push(L("e" + bb.label + "_" + ins.t) + ":");
          emitEdge(bb.label, ins.t); E("b     " + L(ins.t)); break;
        }
        case "switch": {
          loadOp(T0, ins.val);
          const seen = [];
          ins.cases.forEach((c, i) => {
            const cl = L("sw" + bb.label + "_" + i);
            loadImm(T1, Number(c.val));
            E("beq   " + T0 + ", " + T1 + ", " + cl);
          });
          emitEdge(bb.label, ins.def);   // default 边也要搬运 phi
          E("b     " + L(ins.def));
          ins.cases.forEach((c, i) => {
            out.push(L("sw" + bb.label + "_" + i) + ":");
            emitEdge(bb.label, c.label);
            E("b     " + L(c.label));
          });
          break;
        }
        case "unreachable": break;
        default: break;
      }
    }
  }
  out.push(L("epi") + ":");
  if (hasCall) memLoad(RA, frame - 8);
  if (frame <= 1023) E("addi  sp, sp, " + frame); else { loadImm(T2, frame); E("add  sp, sp, " + T2); }
  E("ret");
  return out.join("\n") + "\n";
}


// ---------------- 数据段 ----------------
function splitTop(s) {
  const out = []; let depth = 0, cur = "";
  for (const ch of s) {
    if (ch === "[" || ch === "{" || ch === "(") depth++;
    if (ch === "]" || ch === "}" || ch === ")") depth--;
    if (ch === "," && depth === 0) { out.push(cur.trim()); cur = ""; } else cur += ch;
  }
  if (cur.trim()) out.push(cur.trim());
  return out;
}
function elemTypeOf(ty) {
  const m = String(ty).match(/^\[\s*\d+\s+x\s+(.+)\]$/);
  return m ? m[1].trim() : "i8";
}
function dirFor(ty) {
  const t = String(ty).trim();
  if (t === "ptr" || t === "i64" || t === "double") return ".quad";
  if (t === "i32" || t === "float") return ".word";
  if (t === "i16") return ".half";
  return ".byte";
}
function emitInitValue(tok, ty, out) {
  tok = String(tok).trim();
  if (!tok) return;
  if (tok === "zeroinitializer" || tok === "undef" || tok === "poison") { out.push("  .zero " + (sizeofT(ty) || 8)); return; }
  if (tok.startsWith("[")) {
    const inner = tok.slice(1, tok.lastIndexOf("]"));
    const et = elemTypeOf(ty);
    for (const el of splitTop(inner)) emitInitValue(el, et, out);
    return;
  }
  if (tok.startsWith("{")) { out.push("  .zero " + (sizeofT(ty) || 8)); return; }
  if (tok.startsWith("ptr ") || tok.startsWith("@") || tok === "null") {
    let v = tok.replace(/^ptr\s+/, "").trim();
    if (v === "null" || v === "0") v = "0"; else if (v.startsWith("@")) v = v.slice(1);
    out.push("  .quad " + v);
    return;
  }
  const m = tok.match(/^(i\d+|double|float)\s+(.+)$/);
  if (m) { out.push("  " + dirFor(m[1]) + " " + m[2].trim()); return; }
  if (tok === "true") { out.push("  .byte 1"); return; }
  if (tok === "false") { out.push("  .byte 0"); return; }
  if (/^-?(?:\d+|0x[0-9a-fA-F]+)$/.test(tok)) { out.push("  " + dirFor(ty) + " " + tok); return; }
  out.push("  .zero " + (sizeofT(ty) || 8));
}
export function emitData(mod) {
  const l = [];
  l.push(".data");
  for (const g of mod.globals) {
    const name = g.name.slice(1);
    l.push(name + ":");
    if (g.isStr) { l.push("  .byte " + g.strBytes.join(", ")); continue; }
    const init = String(g.init === undefined ? "0" : g.init).trim();
    if (init.startsWith("[") || init.startsWith("{")) {
      const inner = init.slice(1, init.lastIndexOf("]") >= 0 ? init.lastIndexOf("]") : init.lastIndexOf("}"));
      const et = init.startsWith("[") ? elemTypeOf(g.ty) : g.ty;
      const els = splitTop(inner);
      if (els.length === 1 && /^(zeroinitializer|undef|poison)$/.test(els[0])) l.push("  .zero " + (g.size || 8));
      else for (const el of els) emitInitValue(el, et, l);
      continue;
    }
    if (init === "zeroinitializer" || init === "0") { l.push("  .zero " + Math.max(8, g.size || 8)); continue; }
    emitInitValue(init, g.ty, l);
  }
  return l.join("\n") + "\n";
}

// ---------------- 驱动 ----------------
export function compileModule(irText) {
  const mod = parseModule(irText);
  let out = emitData(mod);
  out += ".text\n";
  for (const f of mod.funcs) out += codegen(f, mod);
  return out;
}
if (process.argv[2]) {
  const ir = readFileSync(process.argv[2], "utf8");
  const asm = compileModule(ir);
  if (process.argv[3]) writeFileSync(process.argv[3], asm); else process.stdout.write(asm);
}
