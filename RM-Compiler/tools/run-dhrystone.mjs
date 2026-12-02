// 编译并运行 dhrystone：先跑 tools/build.sh 生成 build/merged.ll，再编译成 RM 汇编并在模拟器里跑。
import { readFileSync } from "node:fs";
import { createRequire } from "node:module";
import { execFileSync } from "node:child_process";
import { fileURLToPath } from "node:url";
import { dirname, resolve } from "node:path";
import { assemble } from "../asm-shim.mjs";
import { mergeIR } from "./merge-ir.mjs";
import { readdirSync } from "node:fs";

const NL = String.fromCharCode(10);
const HERE = dirname(fileURLToPath(import.meta.url));   // RM-Compiler/tools
const ROOT = resolve(HERE, "..");                        // RM-Compiler
const TOOLS = resolve(ROOT, "..", "RM-Tools");           // RM-Tools
const MAX = Number(process.argv[2] || 20000000);

const lls = readdirSync(resolve(ROOT, "build")).filter(f => f.endsWith(".ll") && f !== "merged.ll").sort().map(f => resolve(ROOT, "build", f));
mergeIR(lls, resolve(ROOT, "build/merged.ll"));
execFileSync(process.execPath, [resolve(ROOT, "rmcc.mjs"), resolve(ROOT, "build/merged.ll"), resolve(ROOT, "build/dhry.s")]);

const body = readFileSync(resolve(ROOT, "build/dhry.s"), "utf8") + NL + readFileSync(resolve(ROOT, "lib/printf.s"), "utf8");
const drv = ["_start:", "  li    r18, 0xF0000", "  bl    main", "  sd    r21, 0(r0)", "  ecall"].join(NL);
const prog = assemble(drv + NL + body);

const req = createRequire(resolve(TOOLS, "iss.cjs"));
const { run } = req("./iss.cjs");

const t0 = Date.now();
const res = run(prog.words, MAX, false, {}, null, prog.image);
const oa = prog.symbols["_out"];
let out = "";
for (let i = 0; i < 9000; i++) { const b = res.mem[oa + i]; if (!b) break; out += String.fromCharCode(b); }

console.log("steps:", res.steps, "| 耗时(ms):", Date.now() - t0, "| 输出长度:", out.length);
console.log(out);
