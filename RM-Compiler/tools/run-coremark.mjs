// 编译并运行 CoreMark：先跑 tools/build-coremark.sh 生成 build-coremark/merged.ll
import { readFileSync } from "node:fs";
import { createRequire } from "node:module";
import { execFileSync } from "node:child_process";
import { fileURLToPath } from "node:url";
import { dirname, resolve } from "node:path";
import { assemble } from "../asm-shim.mjs";

const NL = String.fromCharCode(10);
const HERE = dirname(fileURLToPath(import.meta.url));
const ROOT = resolve(HERE, "..");
const TOOLS = resolve(ROOT, "..", "RM-Tools");
const MAX = Number(process.argv[2] || 40000000);

import { mergeIR } from "./merge-ir.mjs";
import { readdirSync } from "node:fs";
const DIR = resolve(ROOT, "build-coremark");
const lls = readdirSync(DIR).filter(f => f.endsWith(".ll") && f !== "merged.ll").sort().map(f => resolve(DIR, f));
mergeIR(lls, resolve(DIR, "merged.ll"));
execFileSync(process.execPath, [
  resolve(ROOT, "rmcc.mjs"),
  resolve(DIR, "merged.ll"),
  resolve(DIR, "coremark.s"),
], { stdio: "inherit" });

const body = readFileSync(resolve(ROOT, "build-coremark/coremark.s"), "utf8");
const drv = ["_start:", "  li    r18, 0xF0000", "  bl    main", "  sd    r21, 0(r0)", "  ecall"].join(NL);
const prog = assemble(drv + NL + body);

const req = createRequire(resolve(TOOLS, "iss.cjs"));
const { run } = req("./iss.cjs");

const t0 = Date.now();
if (process.env.RM_PROFILE) globalThis.__PROFILE = true;
const res = run(prog.words, MAX, !!process.env.RM_TRACE, {}, null, prog.image);
if (res.hist) {
  const inv = Object.entries(prog.symbols).map(([n, a]) => [a, n]).sort((x, y) => x[0] - y[0]);
  const near = (pc) => { let n = "?"; for (const [a, s] of inv) { if (a <= pc) n = s; else break; } return n; };
  const top = [...res.hist.entries()].sort((x, y) => y[1] - x[1]).slice(0, 12);
  console.log("--- 热点 PC ---");
  for (const [pc, c] of top) console.log("pc=0x" + pc.toString(16), "count=" + c, "near=" + near(pc), "word=0x" + (prog.words[pc >> 2] || 0n).toString(16));
}
const oa = prog.symbols["_out"];
let out = "";
for (let i = 0; i < 8192; i++) { const b = res.mem[oa + i]; if (!b) break; out += String.fromCharCode(b); }

console.log("steps:", res.steps, "| 耗时(ms):", Date.now() - t0, "| 输出长度:", out.length);
console.log(out);
