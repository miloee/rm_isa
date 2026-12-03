#!/usr/bin/env node
// llc-fpadd: llc 生成 RM 汇编，在 C++ 模拟器上执行 FP add，检查 r21 的 f64 位模式。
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
execFileSync("wsl", ["-e", "bash", "-lc",
  "cd $(dirname " + (process.env.RM_LLC || "/home/milo/rvv-alt/llvm-official/build-official/bin/llc") + ") && ./" + (process.env.RM_LLC ? "llc" : "llc") + " -mtriple=rm -O0 /mnt/d/dsh_workspace/RM-Compiler/tests/llc-fpadd.ll -o /mnt/d/dsh_workspace/RM-Compiler/build-llc/fp.s"],
  { stdio: "inherit" });
let asm = readFileSync(resolve(OUT, "fp.s"), "utf8").split("\n").filter(l => {
  const t = l.trim();
  if (t.startsWith(".") && !t.startsWith(".text") && !t.startsWith(".data")) return false;
  return true;
}).join("\n");
const drv = ["_start:", "  li    r21, 0x3FF80000", "  slli  r21, r21, 32", "  li    r22, 0x40020000", "  slli  r22, r22, 32", "  bl    f", "  ecall"].join(NL);
const prog = assemble(drv + NL + asm + NL + ".data" + NL + "_out: .zero 64" + NL + "_outlen: .zero 8");
const mem = Buffer.alloc(0x100000);
mem.set(Buffer.from(prog.image));
for (let i = 0; i < prog.words.length; i++) mem.writeUInt32LE(Number(prog.words[i]) >>> 0, i * 4);
writeFileSync(resolve(OUT, "fp.img"), mem);
let out = "";
try {
  out = execFileSync("wsl", ["-e", "bash", "-lc",
    "cd /mnt/d/dsh_workspace/RM-Tools/sim && ./rmsim --image /mnt/d/dsh_workspace/RM-Compiler/build-llc/fp.img --max-steps 10000 --dump-regs 2>&1"], { encoding: "utf8" });
} catch (e) { out = (e.stdout || "") + (e.stderr || ""); }
console.log(out.trimEnd());
const m = out.match(/r21[^0-9a-fA-Fx]*0x([0-9a-fA-F]+)/);
const v = m ? BigInt("0x" + m[1]) : null;
console.log(v === 0x400E000000000000n ? "RESULT: PASS (1.5+2.25 = 3.75, r21=0x400e000000000000)" : "RESULT: FAIL r21=" + (m ? "0x" + m[1] : "?"));
