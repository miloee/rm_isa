#!/usr/bin/env node
// llc f16/bf16 端到端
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
const li = (r, v) => ["  li " + r + ", " + v];
function run(name, ll, drv, expect) {
  try {
    execFileSync("wsl", ["-e", "bash", "-lc",
      "cd $(dirname " + (process.env.RM_LLC || "/home/milo/rvv-alt/llvm-official/build-official/bin/llc") + ") && ./" + (process.env.RM_LLC ? "llc" : "llc") + " -mtriple=rm -O0 /mnt/d/dsh_workspace/RM-Compiler/tests/" + ll + " -o /mnt/d/dsh_workspace/RM-Compiler/build-llc/" + name + ".s > /dev/null 2>&1"],
      { stdio: "pipe" });
  } catch (e) { console.log("ERR  " + name + " llc failed"); return false; }
  let asm = readFileSync(resolve(OUT, name + ".s"), "utf8").split("\n").filter(l => {
    const t = l.trim();
    if (t.startsWith(".") && !t.startsWith(".text") && !t.startsWith(".data")) return false;
    return true;
  }).join("\n");
  const prog = assemble(["_start:", "  li r18, 0x80000", ...drv, "  bl f", "  ecall"].join(NL) + NL + asm + NL + ".data" + NL + "_out: .zero 64" + NL + "_outlen: .zero 8");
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
  console.log((ok ? "PASS " : "FAIL ") + name.padEnd(10) + " r21=" + (m ? "0x" + m[1] : "?") + " expected=0x" + expect.toString(16));
  return ok;
}
const tests = [
  ["f16add", "llc-f16add.ll", [...li("r21", "0x3E00"), ...li("r22", "0x4080")], 0x4380n],
  ["bf16add", "llc-bf16add.ll", [...li("r21", "0x3FC0"), ...li("r22", "0x4010")], 0x4070n],
  ["f16ext", "llc-f16ext.ll", [...li("r21", "0x3E00")], 0x3FC00000n],
  ["f16round", "llc-f16round.ll", [...li("r21", "0x3FC00000")], 0x3E00n],
];
let pass = 0;
for (const [n, ll, drv, exp] of tests) if (run(n, ll, drv, exp)) pass++;
console.log("RESULT: " + pass + "/" + tests.length + " PASS");
