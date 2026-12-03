#!/usr/bin/env node
// 用 C++ 模拟器（RM-Tools/sim/rmsim）跑 dhrystone：
// rmcc 生成的 dhry.s + printf.s + 驱动 -> 扁平面镜像 -> rmsim。
import { readFileSync, writeFileSync } from "node:fs";
import { execFileSync } from "node:child_process";
import { fileURLToPath } from "node:url";
import { dirname, resolve } from "node:path";
import { assemble } from "../asm-shim.mjs";

const NL = String.fromCharCode(10);
const HERE = dirname(fileURLToPath(import.meta.url));
const ROOT = resolve(HERE, "..");
const WS = resolve(ROOT, "..");
const MAX = Number(process.argv[2] || 2000000000);

const body = readFileSync(resolve(ROOT, "build/dhry.s"), "utf8") + NL + readFileSync(resolve(ROOT, "lib/printf.s"), "utf8");
const drv = ["_start:", "  li    r18, 0xF0000", "  bl    main", "  sd    r21, 0(r0)", "  ecall"].join(NL);
const src = drv + NL + body;
const prog = assemble(src);
const imgPath = resolve(ROOT, "build/dhry.img");
const jsonPath = resolve(ROOT, "build/dhry.json");
writeFileSync(imgPath, Buffer.from(prog.image.map((b, i) => b)));
const mem = Buffer.alloc(0x100000);
mem.set(Buffer.from(prog.image));
for (let i = 0; i < prog.words.length; i++) mem.writeUInt32LE(Number(prog.words[i]) >>> 0, i * 4);
writeFileSync(imgPath, mem);
writeFileSync(jsonPath, JSON.stringify({ words: prog.words.length, symbols: prog.symbols }));

const outAddr = (prog.symbols["_out"] >>> 0).toString(16);
const imgWsl = "/mnt/d/dsh_workspace/RM-Compiler/build/dhry.img";
const t0 = Date.now();
let out = "", err = "";
try {
  out = execFileSync("wsl", ["-e", "bash", "-lc",
    "cd /mnt/d/dsh_workspace/RM-Tools/sim && ./rmsim --image " + imgWsl +
    " --out-addr " + outAddr + " --max-steps " + MAX + " --stats"],
    { encoding: "utf8", stdio: ["ignore", "pipe", "pipe"] });
} catch (e) {
  out = e.stdout || "";
  err = e.stderr || "";
}
console.log(out.trimEnd());
if (err.trim()) console.log("[sim] " + err.trim());
console.log("\n[总耗时 ms] " + (Date.now() - t0));
