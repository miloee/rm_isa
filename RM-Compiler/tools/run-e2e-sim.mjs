#!/usr/bin/env node
// rmcc 端到端自测（v1.3 编码 + C++ 模拟器）：tests/demo.ll + tests/ifconv.ll
// 与 tests/run.mjs 等价，但执行器换成 RM-Tools/sim/rmsim（v1.3）；JS iss.cjs 只支持旧编码。
import { readFileSync, writeFileSync, mkdirSync } from "node:fs";
import { execFileSync } from "node:child_process";
import { fileURLToPath } from "node:url";
import { dirname, resolve } from "node:path";
import { assemble } from "../asm-shim.mjs";

const NL = String.fromCharCode(10);
const HERE = dirname(fileURLToPath(import.meta.url));
const ROOT = resolve(HERE, "..");
const OUT = resolve(ROOT, "build", "e2e");   // build/ 已被 .gitignore 忽略
mkdirSync(OUT, { recursive: true });
const compile = (ll, s) => execFileSync(process.execPath, [resolve(ROOT, "rmcc.mjs"), ll, s], { stdio: "inherit" });
compile(resolve(ROOT, "tests/demo.ll"), resolve(OUT, "demo.s"));
compile(resolve(ROOT, "tests/ifconv.ll"), resolve(OUT, "ifconv.s"));
const demo = readFileSync(resolve(OUT, "demo.s"), "utf8");

// 驱动：算 4 个函数结果 -> printf("%d %d %d %d")，输出走 _out
const drv = [
  "_start:",
  "  li    r18, 0xF0000",
  "  li    r21, -42",
  "  bl    abs2",
  "  sd    r21, 0(sp)",
  "  li    r21, 0x1000",
  "  li    r22, 5",
  "  bl    sum",
  "  sd    r21, 8(sp)",
  "  li    r21, 10",
  "  bl    fib",
  "  sd    r21, 16(sp)",
  "  li    r21, 0x2000",
  "  li    r22, 4",
  "  bl    vsum",
  "  sd    r21, 24(sp)",
  "  la    r21, fmt",
  "  ld    r22, 0(sp)",
  "  ld    r23, 8(sp)",
  "  ld    r24, 16(sp)",
  "  ld    r25, 24(sp)",
  "  bl    printf",
  "  ecall",
].join(NL);
const data = [
  ".data",
  "_out:    .zero 9000",
  "_outlen: .zero 8",
  'fmt:     .asciz "%d %d %d %d\\n"',
].join(NL);
const prog = assemble(drv + NL + readFileSync(resolve(OUT, "demo.s"), "utf8") + NL +
  readFileSync(resolve(ROOT, "lib/printf.s"), "utf8") + NL + data);
// 初始化数组：0x1000 = long[5] = 1..5；0x2000 = int[4] = 10,20,30,40
const dv = new DataView(prog.image.buffer);
[1n, 2n, 3n, 4n, 5n].forEach((v, i) => dv.setBigUint64(0x1000 + i * 8, v, true));
[10, 20, 30, 40].forEach((v, i) => dv.setUint32(0x2000 + i * 4, v, true));
const imgPath = resolve(OUT, "e2e.img");
const mem = Buffer.alloc(0x100000);
mem.set(Buffer.from(prog.image));
for (let i = 0; i < prog.words.length; i++) mem.writeUInt32LE(Number(prog.words[i]) >>> 0, i * 4);
writeFileSync(imgPath, mem);

const outAddr = (prog.symbols["_out"] >>> 0).toString(16);
let out = "";
try {
  out = execFileSync("wsl", ["-e", "bash", "-lc",
    "cd /mnt/d/dsh_workspace/RM-Tools/sim && ./rmsim --image /mnt/d/dsh_workspace/RM-Compiler/build/e2e/e2e.img --out-addr " +
    outAddr + " --max-steps 200000 2>&1"], { encoding: "utf8", stdio: ["ignore", "pipe", "pipe"] });
} catch (e) { out = e.stdout || ""; }
const got = out.trim().split(/\s+/).filter(Boolean);
const e2eOK = got.join(" ") === "42 15 55 100";
console.log((e2eOK ? "PASS" : "FAIL") + " 端到端 (abs2/sum/fib/vsum) -> " + (got.join(", ") || "(空)"));

const ic = readFileSync(resolve(OUT, "ifconv.s"), "utf8");
const cselN = (ic.match(/\bcsel\b/g) || []).length;
const brN = (ic.match(/\b(bnez|beq|bne|blt|bge|bltu|bgeu)\b/g) || []).length;
const ifOK = cselN >= 3 && brN === 0;
console.log((ifOK ? "PASS" : "FAIL") + " 条件执行 pass: csel=" + cselN + ", 分支=" + brN);
console.log(e2eOK && ifOK ? "全部通过" : "有失败");
if (!(e2eOK && ifOK)) process.exitCode = 1;
