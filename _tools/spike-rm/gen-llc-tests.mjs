#!/usr/bin/env node
// gen-llc-tests.mjs：把 RM-Compiler/tests/llc-*.ll 经 llc -> 汇编 -> 平面镜像，
// 生成“llc 端到端”差分测试镜像（rmsim vs spike-rm），输出到 tests/llc/。
//
// 与 RM-Compiler/tools/run-llc-*.mjs 的区别：driver 里显式初始化栈指针
// （li r18, 0x80000）。原 driver 未初始化 sp，rmsim 的越界检查会因地址回绕
// 放过 sd sp,-8 的写（UB，会破坏堆），spike-rm 则按非法访存处理 —— 属上游
// driver 缺陷，不是模拟器语义差异（这里用正确 driver 复现两条链路一致）。
import { execFileSync } from "node:child_process";
import { mkdirSync, readFileSync, writeFileSync } from "node:fs";
import { dirname, resolve } from "node:path";
import { fileURLToPath } from "node:url";
import { assemble } from "../../RM-Tools/asm.mjs";

const NL = String.fromCharCode(10);
const HERE = dirname(fileURLToPath(import.meta.url));
const WS = resolve(HERE, "../..");
const OUT = resolve(HERE, "tests/llc");
const LLC = process.env.RM_LLC || "/home/milo/rvv-alt/llvm-project/build-rm/bin/llc";
// Windows 路径 -> WSL 路径（llc 在 WSL 里跑，node 在 Windows 侧）
const toWsl = (p) => {
  const m = /^([A-Za-z]):[\\/](.*)$/.exec(p);
  if (!m) return p;
  return "/mnt/" + m[1].toLowerCase() + "/" + m[2].replace(/\\/g, "/");
};
const shq = (s) => "'" + String(s).replace(/'/g, "'\\''") + "'";
const TESTS_DIR = resolve(WS, "RM-Compiler/tests");

mkdirSync(OUT, { recursive: true });
const f64 = (x) => { const b = Buffer.alloc(8); b.writeDoubleBE(x); return "0x" + b.readBigUInt64BE().toString(16).padStart(16, "0"); };
const f32 = (x) => { const b = Buffer.alloc(4); b.writeFloatBE(x); return "0x" + b.readUInt32BE().toString(16); };
const li = (r, v) => "  li " + r + ", " + v;
const SP_INIT = "  li r18, 0x80000";  // 栈指针（程序地址空间中、code 之外）

const a = 1.5, b = 2.25;
const tests = [
  ["fpmix", "llc-fpmix.ll", [li("r21", f64(a)), li("r22", f64(b))]],
  ["fpcmp", "llc-fpcmp.ll", [li("r21", f64(a)), li("r22", f64(b))]],
  ["fpcvt", "llc-fpcvt.ll", [li("r21", "12345")]],
  ["fpsqrt", "llc-fpsqrt.ll", [li("r21", f64(b))]],
  ["fpmin", "llc-fpminmax.ll", [li("r21", f64(a)), li("r22", f64(b))]],
  ["fpabs", "llc-fpabs.ll", [li("r21", f64(-a))]],
  ["f32add", "llc-f32add.ll", [li("r21", f32(1.5)), li("r22", f32(2.25))]],
  ["f32mul", "llc-f32mul.ll", [li("r21", f32(1.5))]],
  ["fpmem", "llc-fpmem.ll", [li("r21", f64(a))]],
  ["fpcall", "llc-fpcall.ll", [li("r21", f64(a)), li("r22", f64(b))]],
  ["fmuladd", "llc-fmuladd.ll", [li("r21", f64(a)), li("r22", f64(b)), li("r23", f64(0.5))]],
  ["f16add", "llc-f16add.ll", [li("r21", "0x3E00"), li("r22", "0x4080")]],
  ["bf16add", "llc-bf16add.ll", [li("r21", "0x3FC0"), li("r22", "0x4010")]],
  ["f16ext", "llc-f16ext.ll", [li("r21", "0x3E00")]],
  ["f16round", "llc-f16round.ll", [li("r21", "0x3FC00000")]],
  ["add", "llc-add.ll", [li("r21", "3"), li("r22", "4")]],
];

let ok = 0, skipped = [];
for (const [name, ll, drv] of tests) {
  const sPath = resolve(OUT, name + ".s");
  try {
    const cmd = LLC + " -mtriple=rm -O0 " + shq(toWsl(resolve(TESTS_DIR, ll))) + " -o " +
                shq(toWsl(sPath));
    execFileSync("wsl", ["-e", "bash", "-lc", cmd], { stdio: ["ignore", "ignore", "pipe"] });
  } catch (e) {
    skipped.push(name + ": llc 失败");
    continue;
  }
  let asm = readFileSync(sPath, "utf8").split("\n").filter((l) => {
    const t = l.trim();
    if (t.startsWith(".") && !t.startsWith(".text") && !t.startsWith(".data")) return false;
    return true;
  }).join("\n");
  // 去掉 .globl/.type/.size 之外以 . 开头的指令会破坏汇编器；asm.mjs 忽略未知伪指令？不——
  // 用官方 runner 同样的过滤后再交给 asm.mjs。
  const prog = assemble(["_start:", SP_INIT, ...drv, "  bl f", "  ecall"].join(NL) + NL + asm +
                        NL + ".data" + NL + "_out: .zero 64" + NL + "_outlen: .zero 8");
  const size = Math.min(0x100000,
      Math.max(4096, Math.max(prog.textSize * 4, (prog.dataEnd || 0) + 8)));
  const mem = Buffer.alloc(size);
  mem.set(Buffer.from(prog.image.subarray(0, size)));
  for (let i = 0; i < prog.words.length; i++) mem.writeUInt32LE(Number(prog.words[i]) >>> 0, i * 4);
  writeFileSync(resolve(OUT, name + ".img"), mem);
  ok++;
}
console.log(JSON.stringify({ generated: ok, skipped, dir: OUT }, null, 1));
