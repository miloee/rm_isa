// 编译并运行 Linpack：先跑 tools/build-linpack.sh 生成 build-linpack/*.ll
import { readFileSync, readdirSync } from "node:fs";
import { createRequire } from "node:module";
import { execFileSync } from "node:child_process";
import { fileURLToPath } from "node:url";
import { dirname, resolve } from "node:path";
import { assemble } from "../asm-shim.mjs";
import { mergeIR } from "./merge-ir.mjs";

const NL = String.fromCharCode(10);
const HERE = dirname(fileURLToPath(import.meta.url));
const ROOT = resolve(HERE, "..");
const TOOLS = resolve(ROOT, "..", "RM-Tools");
const DIR = resolve(ROOT, "build-linpack");
const MAX = Number(process.argv[2] || 400000000);

const lls = readdirSync(DIR).filter(f => f.endsWith(".ll") && f !== "merged.ll").sort().map(f => resolve(DIR, f));
mergeIR(lls, resolve(DIR, "merged.ll"));
execFileSync(process.execPath, [resolve(ROOT, "rmcc.mjs"), resolve(DIR, "merged.ll"), resolve(DIR, "linpack.s")], { stdio: "inherit" });

const body = readFileSync(resolve(DIR, "linpack.s"), "utf8");
const drv = ["_start:", "  li    r18, 0xF0000", "  bl    main", "  sd    r21, 0(r0)", "  ecall"].join(NL);
const prog = assemble(drv + NL + body);
const req = createRequire(resolve(TOOLS, "iss.cjs"));
const { run } = req("./iss.cjs");
const t0 = Date.now();
const res = run(prog.words, MAX, false, {}, null, prog.image);
const oa = prog.symbols["_out"];
let out = "";
for (let i = 0; i < 8192; i++) { const b = res.mem[oa + i]; if (!b) break; out += String.fromCharCode(b); }
console.log("steps:", res.steps, "| 耗时(ms):", Date.now() - t0, "| 输出长度:", out.length);
console.log(out);
