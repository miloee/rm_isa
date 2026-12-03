#!/usr/bin/env node
// 编译 g(a)（icmp+br+常量）→ llc → 汇编 → 模拟器执行，验证 a<0 返回 -1、否则 1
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
writeFileSync(resolve(OUT, "g.ll"), "define i64 @g(i64 %a) {" + NL +
  "  %c = icmp slt i64 %a, 0" + NL +
  "  br i1 %c, label %neg, label %pos" + NL +
  "neg:" + NL + "  ret i64 -1" + NL +
  "pos:" + NL + "  ret i64 1" + NL + "}" + NL);
execFileSync("wsl", ["-e", "bash", "-lc",
  "cd $(dirname " + (process.env.RM_LLC || "/home/milo/rvv-alt/llvm-official/build-official/bin/llc") + ") && ./" + (process.env.RM_LLC ? "llc" : "llc") + " -mtriple=rm -O0 /mnt/d/dsh_workspace/RM-Compiler/build-llc/g.ll -o /mnt/d/dsh_workspace/RM-Compiler/build-llc/g.s"],
  { stdio: "inherit" });
let asm = readFileSync(resolve(OUT, "g.s"), "utf8").split(NL)
  .map(l => l.replace(/\s*#.*$/, ""))
  .filter(l => { const t = l.trim(); return !t.startsWith(".") || t.startsWith(".text") || t.startsWith(".data") || t.endsWith(":"); })
  .join(NL)
  .replace(/\.LBB/g, "LBB");

function run(arg) {
  const drv = ["_start:", "  li    r19, 0x80000", "  li    r21, " + arg, "  bl    g", "  sd    r21, 0(r19)", "  ecall"].join(NL);
  const prog = assemble(drv + NL + asm + NL + ".data" + NL + "_out: .zero 64" + NL + "_outlen: .zero 8");
  const mem = Buffer.alloc(0x100000);
  mem.set(Buffer.from(prog.image));
  for (let i = 0; i < prog.words.length; i++) mem.writeUInt32LE(Number(prog.words[i]) >>> 0, i * 4);
  writeFileSync(resolve(OUT, "gb.img"), mem);
  try {
    return execFileSync("wsl", ["-e", "bash", "-lc",
      "cd /mnt/d/dsh_workspace/RM-Tools/sim && ./rmsim --image /mnt/d/dsh_workspace/RM-Compiler/build-llc/gb.img --max-steps 10000 --dump-regs 2>&1"],
      { encoding: "utf8" });
  } catch (e) { return (e.stdout || "") + (e.stderr || ""); }
}
const outNeg = run("-5");
const outPos = run("5");
function r21(o) { const m = o.match(/r21=0x([0-9a-fA-F]+)/); return m ? BigInt("0x" + m[1]) : null; }
if (r21(outNeg) === null) console.log("RAW neg:", JSON.stringify(outNeg).slice(0, 300));
if (r21(outPos) === null) console.log("RAW pos:", JSON.stringify(outPos).slice(0, 300));
const n = r21(outNeg), p = r21(outPos);
const asI64 = (v) => (v >> 63n) ? v - (1n << 64n) : v;
console.log("g(-5) ->", n === null ? "null" : asI64(n).toString());
console.log("g(5)  ->", p === null ? "null" : asI64(p).toString());
const ok = n !== null && p !== null && asI64(n) === -1n && asI64(p) === 1n;
console.log(ok ? "RESULT: PASS" : "RESULT: FAIL");
process.exitCode = ok ? 0 : 1;
