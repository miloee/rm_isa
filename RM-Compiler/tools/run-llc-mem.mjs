#!/usr/bin/env node
// 访存端到端：memtest(p, v) = store v; load 回来；模拟器执行验证。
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
writeFileSync(resolve(OUT, "mem.ll"), "define i64 @memtest(ptr %p, i64 %v) {" + NL +
  "  store i64 %v, ptr %p" + NL +
  "  %r = load i64, ptr %p" + NL +
  "  ret i64 %r" + NL + "}" + NL);
execFileSync("wsl", ["-e", "bash", "-lc",
  "cd $(dirname " + (process.env.RM_LLC || "/home/milo/rvv-alt/llvm-official/build-official/bin/llc") + ") && ./" + (process.env.RM_LLC ? "llc" : "llc") + " -mtriple=rm -O0 /mnt/d/dsh_workspace/RM-Compiler/build-llc/mem.ll -o /mnt/d/dsh_workspace/RM-Compiler/build-llc/mem.s"],
  { stdio: "inherit" });
const asm = readFileSync(resolve(OUT, "mem.s"), "utf8").split(NL)
  .map(l => l.replace(/\s*#.*$/, ""))
  .filter(l => { const t = l.trim(); return t && (!t.startsWith(".") || t.startsWith(".text") || t.startsWith(".data") || t.endsWith(":")); })
  .join(NL)
  .replace(/\.LBB/g, "LBB");
const drv = ["_start:", "  li    r19, 0x80000", "  li    r21, 0x80000", "  li    r22, 42", "  bl    memtest", "  sd    r21, 0(r19)", "  ecall"].join(NL);
const prog = assemble(drv + NL + asm + NL + ".data" + NL + "_out: .zero 64" + NL + "_outlen: .zero 8");
const mem = Buffer.alloc(0x100000);
mem.set(Buffer.from(prog.image));
for (let i = 0; i < prog.words.length; i++) mem.writeUInt32LE(Number(prog.words[i]) >>> 0, i * 4);
writeFileSync(resolve(OUT, "mem.img"), mem);
let out = "";
try {
  out = execFileSync("wsl", ["-e", "bash", "-lc",
    "cd /mnt/d/dsh_workspace/RM-Tools/sim && ./rmsim --image /mnt/d/dsh_workspace/RM-Compiler/build-llc/mem.img --max-steps 10000 --dump-regs 2>&1"], { encoding: "utf8" });
} catch (e) { out = (e.stdout || "") + (e.stderr || ""); }
console.log(out.trimEnd());
const m = out.match(/r21=0x([0-9a-fA-F]+)/);
const ok = m && BigInt("0x" + m[1]) === 42n;
console.log(ok ? "RESULT: PASS (load/store 往返 = 42)" : "RESULT: FAIL");
process.exitCode = ok ? 0 : 1;
