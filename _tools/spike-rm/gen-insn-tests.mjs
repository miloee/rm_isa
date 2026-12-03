#!/usr/bin/env node
// gen-insn-tests.mjs：从 RM-Test-Vectors-v13.csv 自动生成“逐指令差分测试”平面镜像。
//
// 每条向量生成一个程序：
//   <prelude: 64 个 li，给所有寄存器确定位型>   (让 FP/int 都能拿到非平凡值)
//   <把该指令用到的“访存基址寄存器”改成合法地址>
//   <被测指令（CSV 里的汇编原文）>
//   ecall
// 然后在 rmsim（oracle）与 spike-rm 上分别执行并逐寄存器对比（diff-test.sh）。
//
// 跳过 class 5/6（分支/跳转改变控制流，单独用手写 t_ctrl.s 覆盖）。
import { mkdirSync, readFileSync, writeFileSync } from "node:fs";
import { dirname, resolve } from "node:path";
import { fileURLToPath } from "node:url";
import { assemble } from "../../RM-Tools/asm.mjs";

const HERE = dirname(fileURLToPath(import.meta.url));
const CSV = resolve(HERE, "../../RM-Test-Vectors-v13.csv");
const OUT = resolve(HERE, "tests/insn");

// 寄存器初值：周期使用 1.5d / 1.5f / 2.25f / 2.0d 的位型（FP 与整数都能用）
const PATTERNS = ["0x3FF8000000000000", "0x3FC00000", "0x40100000", "0x4000000000000000"];
const MEM_BASE = "0x10000";  // 访存基址（程序地址空间内、code 之外）

// ABI 名 -> 统一寄存器号（与 RM-Tools/asm.mjs / ADR-001 一致）
const ABI = { ra: 16, fp: 17, sp: 18, gp: 19, tp: 20 };
for (let i = 0; i < 8; i++) ABI["a" + i] = 21 + i;
for (let i = 0; i < 15; i++) ABI["t" + i] = 29 + i;
for (let i = 0; i < 16; i++) ABI["s" + i] = 44 + i;
ABI.t15 = 60; ABI.t16 = 61; ABI.t17 = 62;

// 索引访存（class 0 group 3）：两个源操作数都是地址
const INDEX_MEM = new Set(["lbx", "lbux", "lhx", "lhux", "lwx", "lwux", "ldx",
                           "sbx", "shx", "swx", "sdx"]);

function splitTop(s, sep) {
  const out = [];
  let cur = "", q = false;
  for (const ch of s) {
    if (ch === '"') { q = !q; continue; }
    if (ch === sep && !q) { out.push(cur); cur = ""; continue; }
    cur += ch;
  }
  out.push(cur);
  return out;
}

function regNum(name) {
  if (ABI[name] !== undefined) return ABI[name];
  const m = /^[rf](\d+)$/.exec(name);
  return m ? Number(m[1]) : -1;
}

function overrideRegs(asm) {
  // 返回需要改写成合法地址的寄存器名集合
  const regs = new Set();
  const re = /\(([A-Za-z_][A-Za-z0-9_]*)\)/g;
  let m;
  while ((m = re.exec(asm))) regs.add(m[1]);
  const parts = asm.trim().split(/\s+/);
  const mn = parts[0].toLowerCase();
  if (INDEX_MEM.has(mn)) {
    const ops = asm.slice(asm.indexOf(mn) + mn.length).split(",").map((x) => x.trim());
    // 汇编顺序：数据寄存器, 地址1, 地址2
    if (ops[1]) regs.add(ops[1]);
    if (ops[2]) regs.add(ops[2]);
  }
  return regs;
}

const rows = readFileSync(CSV, "utf8")
  .split(/\r?\n/)
  .filter((l) => l.trim() && !l.startsWith("mnemonic"))
  .map((l) => {
    const f = splitTop(l, ",");
    return { mn: f[0].trim(), cls: Number(f[1]), enc: f[2].trim(), asm: f[3].trim() };
  });

mkdirSync(OUT, { recursive: true });
let idx = 0;
const skipped = [];
for (const row of rows) {
  if (row.cls === 5 || row.cls === 6) continue;  // 分支/跳转：控制流，另行覆盖
  const lines = [".text", "_start:"];
  for (let n = 0; n < 64; n++) lines.push("  li r" + n + ", " + PATTERNS[n % PATTERNS.length]);
  for (const name of overrideRegs(row.asm)) {
    const rn = regNum(name);
    if (rn < 0 || rn === 0) continue;  // r0 作为基址会改掉 c0，跳过（向量里没有）
    lines.push("  li r" + rn + ", " + MEM_BASE);
  }
  lines.push("  " + row.asm);
  lines.push("  ecall");

  let prog;
  try {
    prog = assemble(lines.join("\n"));
  } catch (e) {
    skipped.push(row.mn + ": " + e.message);
    continue;
  }
  const size = prog.textSize * 4;
  const mem = Buffer.alloc(size);
  for (let i = 0; i < prog.words.length; i++) mem.writeUInt32LE(Number(prog.words[i]) >>> 0, i * 4);
  const name = String(idx).padStart(3, "0") + "_" + row.mn;
  writeFileSync(resolve(OUT, name + ".img"), mem);
  idx++;
}
console.log(JSON.stringify({ generated: idx, skipped, dir: OUT }, null, 1));
