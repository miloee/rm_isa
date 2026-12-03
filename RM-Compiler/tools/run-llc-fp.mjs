#!/usr/bin/env node
// llc FP 端到端（M3）：算术/比较/转换/内存/调用/f32
import { readFileSync, writeFileSync, mkdirSync } from "node:fs";
import { execFileSync } from "node:child_process";
import { fileURLToPath } from "node:url";
import { dirname, resolve } from "node:path";
import { assemble } from "../asm-shim.mjs";
const NL = String.fromCharCode(10);
const HERE = dirname(fileURLToPath(import.meta.url));
const ROOT = resolve(HERE, "..");
const OUT = resolve(ROOT, "build-llc");
mkdirSync(OUT, { recursive: true });
const f64 = (x) => { const b = Buffer.alloc(8); b.writeDoubleBE(x); return "0x" + b.readBigUInt64BE().toString(16).padStart(16, "0"); };
const f32 = (x) => { const b = Buffer.alloc(4); b.writeFloatBE(x); return "0x" + b.readUInt32BE().toString(16); };
const li = (r, v) => ["  li " + r + ", " + v];
function run(name, ll, drvLines, expect) {
  execFileSync("wsl", ["-e", "bash", "-lc",
    "cd $(dirname " + (process.env.RM_LLC || "/home/milo/rvv-alt/llvm-official/build-official/bin/llc") + ") && ./" + (process.env.RM_LLC ? "llc" : "llc") + " -mtriple=rm -O0 /mnt/d/dsh_workspace/RM-Compiler/tests/" + ll + " -o /mnt/d/dsh_workspace/RM-Compiler/build-llc/" + name + ".s"],
    { stdio: "pipe" });
  let asm = readFileSync(resolve(OUT, name + ".s"), "utf8").split("\n").filter(l => {
    const t = l.trim();
    if (t.startsWith(".") && !t.startsWith(".text") && !t.startsWith(".data")) return false;
    return true;
  }).join("\n");
  const prog = assemble(["_start:", "  li r18, 0x80000", ...drvLines, "  bl f", "  ecall"].join(NL) + NL + asm + NL + ".data" + NL + "_out: .zero 64" + NL + "_outlen: .zero 8");
  const mem = Buffer.alloc(0x100000);
  mem.set(Buffer.from(prog.image));
  for (let i = 0; i < prog.words.length; i++) mem.writeUInt32LE(Number(prog.words[i]) >>> 0, i * 4);
  writeFileSync(resolve(OUT, name + ".img"), mem);
  let out = "";
  try {
    out = execFileSync("wsl", ["-e", "bash", "-lc",
      "cd /mnt/d/dsh_workspace/RM-Tools/sim && ./rmsim --image /mnt/d/dsh_workspace/RM-Compiler/build-llc/" + name + ".img --max-steps 100000 --dump-regs 2>&1"], { encoding: "utf8" });
  } catch (e) { out = (e.stdout || "") + (e.stderr || ""); }
  const m = out.match(/r21[^0-9a-fA-Fx]*0x([0-9a-fA-F]+)/);
  const got = m ? BigInt("0x" + m[1]) : null;
  const ok = got === expect;
  console.log((ok ? "PASS " : "FAIL ") + name.padEnd(9) + " r21=" + (m ? "0x" + m[1] : "?") + " expected=0x" + expect.toString(16));
  return ok;
}
const a = 1.5, b = 2.25;
const tests = [
  ["fpmix", "llc-fpmix.ll", [...li("r21", f64(a)), ...li("r22", f64(b))], BigInt(f64(a * b + a / b))],
  ["fpcmp", "llc-fpcmp.ll", [...li("r21", f64(a)), ...li("r22", f64(b))], 1n],
  ["fpcvt", "llc-fpcvt.ll", [...li("r21", "12345")], 12345n],
  ["fpsqrt", "llc-fpsqrt.ll", [...li("r21", f64(b))], BigInt(f64(Math.sqrt(b)))],
  ["fpmin", "llc-fpminmax.ll", [...li("r21", f64(a)), ...li("r22", f64(b))], BigInt(f64(Math.min(a, b)))],
  ["fpabs", "llc-fpabs.ll", [...li("r21", f64(-a))], BigInt(f64(Math.abs(-a)))],
  ["f32add", "llc-f32add.ll", [...li("r21", f32(1.5)), ...li("r22", f32(2.25))], BigInt("0x" + f32(3.75).slice(2))],
  ["f32mul", "llc-f32mul.ll", [...li("r21", f32(1.5))], BigInt("0x" + f32(0.75).slice(2))],
  ["fpmem", "llc-fpmem.ll", [...li("r21", f64(a))], BigInt(f64(a))],
  ["fpcall", "llc-fpcall.ll", [...li("r21", f64(a)), ...li("r22", f64(b))], BigInt(f64(a + b))],
  ["fmuladd", "llc-fmuladd.ll", [...li("r21", f64(a)), ...li("r22", f64(b)), ...li("r23", f64(0.5))], BigInt(f64(a * b + 0.5))],
];
let pass = 0;
for (const [n, ll, drv, exp] of tests) { try { if (run(n, ll, drv, exp)) pass++; } catch (e) { console.log("ERR  " + n + " " + e.message.slice(0, 200)); } }
console.log("RESULT: " + pass + "/" + tests.length + " PASS");
