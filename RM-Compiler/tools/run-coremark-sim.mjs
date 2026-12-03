#!/usr/bin/env node
// 用 C++ 模拟器（RM-Tools/sim/rmsim）跑 CoreMark：
// build-coremark/*.ll -> rmcc -> coremark.s + lib/printf.s + 驱动 -> 扁平面镜像 -> rmsim。
import { readFileSync, writeFileSync, readdirSync } from "node:fs";
import { execFileSync } from "node:child_process";
import { fileURLToPath } from "node:url";
import { dirname, resolve } from "node:path";
import { assemble } from "../asm-shim.mjs";
import { mergeIR } from "./merge-ir.mjs";

const NL = String.fromCharCode(10);
const HERE = dirname(fileURLToPath(import.meta.url));
const ROOT = resolve(HERE, "..");
const MAX = Number(process.argv[2] || 2000000000);
const DIR = resolve(ROOT, "build-coremark");

// *.ll 存在时先重编译，保证跑的是当前 rmcc 的产物
const lls = readdirSync(DIR).filter(f => f.endsWith(".ll") && f !== "merged.ll").sort().map(f => resolve(DIR, f));
if (lls.length) {
  mergeIR(lls, resolve(DIR, "merged.ll"));
  execFileSync(process.execPath, [resolve(ROOT, "rmcc.mjs"), resolve(DIR, "merged.ll"), resolve(DIR, "coremark.s")], { stdio: "inherit" });
}

const body = readFileSync(resolve(DIR, "coremark.s"), "utf8") + NL + readFileSync(resolve(ROOT, "lib/printf.s"), "utf8");
const drv = ["_start:", "  li    r18, 0xF0000", "  bl    main", "  sd    r21, 0(r0)", "  ecall"].join(NL);
const src = drv + NL + body;
const prog = assemble(src);
const mem = Buffer.alloc(0x100000);
mem.set(Buffer.from(prog.image));
for (let i = 0; i < prog.words.length; i++) mem.writeUInt32LE(Number(prog.words[i]) >>> 0, i * 4);
const imgPath = resolve(DIR, "coremark.img");
writeFileSync(imgPath, mem);
writeFileSync(resolve(DIR, "coremark.json"), JSON.stringify({ words: prog.words.length, symbols: prog.symbols }));

const outAddr = (prog.symbols["_out"] >>> 0).toString(16);
const imgWsl = "/mnt/d/dsh_workspace/RM-Compiler/build-coremark/coremark.img";
const t0 = Date.now();
let out = "", err = "";
try {
  out = execFileSync("wsl", ["-e", "bash", "-lc",
    "cd /mnt/d/dsh_workspace/RM-Tools/sim && ./rmsim --image " + imgWsl +
    " --out-addr " + outAddr + " --max-steps " + MAX + " --stats 2>&1"], { encoding: "utf8", stdio: ["ignore", "pipe", "pipe"] });
} catch (e) {
  // rmsim 的正常退出码是程序返回值（基准的 main 可能是 void），不能当失败
  out = e.stdout || "";
  err = e.stderr || "";
}
console.log(out.trimEnd());
if (err.trim()) console.log("[sim] " + err.trim());
console.log("\n[总耗时 ms] " + (Date.now() - t0));
