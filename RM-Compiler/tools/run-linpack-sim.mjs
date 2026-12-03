#!/usr/bin/env node
// 用 C++ 模拟器跑 Linpack。
import { readFileSync, writeFileSync } from "node:fs";
import { execFileSync } from "node:child_process";
import { fileURLToPath } from "node:url";
import { dirname, resolve } from "node:path";
import { assemble } from "../asm-shim.mjs";

const NL = String.fromCharCode(10);
const HERE = dirname(fileURLToPath(import.meta.url));
const ROOT = resolve(HERE, "..");
const MAX = Number(process.argv[2] || 400000000);
const body = readFileSync(resolve(ROOT, "build-linpack/linpack.s"), "utf8");
const drv = ["_start:", "  li    r18, 0xF0000", "  bl    main", "  sd    r21, 0(r0)", "  ecall"].join(NL);
const prog = assemble(drv + NL + body);
const mem = Buffer.alloc(0x100000);
mem.set(Buffer.from(prog.image));
for (let i = 0; i < prog.words.length; i++) mem.writeUInt32LE(Number(prog.words[i]) >>> 0, i * 4);
writeFileSync(resolve(ROOT, "build-linpack/linpack.img"), mem);
writeFileSync(resolve(ROOT, "build-linpack/linpack.json"), JSON.stringify({ words: prog.words.length, symbols: prog.symbols }));
const outAddr = (prog.symbols["_out"] >>> 0).toString(16);
const imgWsl = "/mnt/d/dsh_workspace/RM-Compiler/build-linpack/linpack.img";
const t0 = Date.now();
let out = "", err = "";
try {
  out = execFileSync("wsl", ["-e", "bash", "-lc",
    "cd /mnt/d/dsh_workspace/RM-Tools/sim && ./rmsim --image " + imgWsl +
    " --out-addr " + outAddr + " --max-steps " + MAX + " --stats"],
    { encoding: "utf8", stdio: ["ignore", "pipe", "pipe"] });
  err = "";
} catch (e) { out = e.stdout || ""; err = e.stderr || ""; }
console.log(out.trimEnd());
if (err.trim()) console.log("[sim] " + err.trim());
console.log("\n[总耗时 ms] " + (Date.now() - t0));
