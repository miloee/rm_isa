#!/usr/bin/env node
// 函数调用端到端：caller(x) = callee(x) + 1，callee(x) = x * 2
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
writeFileSync(resolve(OUT, "call.ll"), "define i64 @callee(i64 %x) {" + NL +
  "  %r = mul i64 %x, 2" + NL + "  ret i64 %r" + NL + "}" + NL + NL +
  "define i64 @caller(i64 %x) {" + NL +
  "  %r = call i64 @callee(i64 %x)" + NL +
  "  %s = add i64 %r, 1" + NL +
  "  ret i64 %s" + NL + "}" + NL);
execFileSync("wsl", ["-e", "bash", "-lc",
  "cd $(dirname " + (process.env.RM_LLC || "/home/milo/rvv-alt/llvm-official/build-official/bin/llc") + ") && ./" + (process.env.RM_LLC ? "llc" : "llc") + " -mtriple=rm -O0 /mnt/d/dsh_workspace/RM-Compiler/build-llc/call.ll -o /mnt/d/dsh_workspace/RM-Compiler/build-llc/call.s"],
  { stdio: "inherit" });
const asm = readFileSync(resolve(OUT, "call.s"), "utf8").split(NL)
  .map(l => l.replace(/\s*#.*$/, ""))
  .filter(l => { const t = l.trim(); return t && (!t.startsWith(".") || t.startsWith(".text") || t.startsWith(".data") || t.endsWith(":")); })
  .join(NL)
  .replace(/\.LBB/g, "LBB");
const drv = ["_start:", "  li    r18, 0xF0000", "  li    r21, 21", "  bl    caller", "  li    r19, 0x80000", "  sd    r21, 0(r19)", "  ecall"].join(NL);
const prog = assemble(drv + NL + asm + NL + ".data" + NL + "_out: .zero 64" + NL + "_outlen: .zero 8");
const mem = Buffer.alloc(0x100000);
mem.set(Buffer.from(prog.image));
for (let i = 0; i < prog.words.length; i++) mem.writeUInt32LE(Number(prog.words[i]) >>> 0, i * 4);
writeFileSync(resolve(OUT, "call.img"), mem);
let out = "";
try {
  out = execFileSync("wsl", ["-e", "bash", "-lc",
    "cd /mnt/d/dsh_workspace/RM-Tools/sim && ./rmsim --image /mnt/d/dsh_workspace/RM-Compiler/build-llc/call.img --max-steps 10000 --dump-regs 2>&1"], { encoding: "utf8" });
} catch (e) { out = (e.stdout || "") + (e.stderr || ""); }
console.log(out.trimEnd().split(NL).slice(-1)[0]);
const m = out.match(/r21=0x([0-9a-fA-F]+)/);
const ok = m && BigInt("0x" + m[1]) === 43n;
console.log(ok ? "RESULT: PASS (caller(21) = 43)" : "RESULT: FAIL");
process.exitCode = ok ? 0 : 1;
