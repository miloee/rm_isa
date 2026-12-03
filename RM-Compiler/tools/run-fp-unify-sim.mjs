#!/usr/bin/env node
// fp-unify：统一寄存器模型的最小 FP 回归测试（clang -> rmcc -> 扁平面镜像 -> rmsim）
import { readFileSync, writeFileSync, mkdirSync } from "node:fs";
import { execFileSync } from "node:child_process";
import { fileURLToPath } from "node:url";
import { dirname, resolve } from "node:path";
import { assemble } from "../asm-shim.mjs";

const NL = String.fromCharCode(10);
const HERE = dirname(fileURLToPath(import.meta.url));
const ROOT = resolve(HERE, "..");
const OUT = resolve(ROOT, "build-fpunify");
mkdirSync(OUT, { recursive: true });
const clangScript = [
  "set -e",
  "/home/milo/rvv-alt/llvm-project/build/bin/clang --target=riscv64-unknown-elf -march=rv64imafd -mabi=lp64d -ffreestanding -fno-jump-tables -std=gnu89 -w -S -emit-llvm -O0 -isystem /mnt/d/dsh_workspace/benchmarks/stubs -I /mnt/d/dsh_workspace/RM-Compiler/lib -o /mnt/d/dsh_workspace/RM-Compiler/build-fpunify/fp.ll /mnt/d/dsh_workspace/RM-Compiler/tests/fp-unify.c",
].join(NL);
execFileSync("wsl", ["-e", "bash", "-lc", clangScript], { stdio: "inherit" });
execFileSync(process.execPath, [resolve(ROOT, "rmcc.mjs"), resolve(OUT, "fp.ll"), resolve(OUT, "fp.s")], { stdio: "inherit" });
const stubs = ["sqrt:", "  fsqrt.d f21, f21", "  ret", "", ".data", "_out:  .zero 9000", "_outlen: .zero 8", ""].join(NL);
const body = readFileSync(resolve(OUT, "fp.s"), "utf8") + NL + ".text" + NL + readFileSync(resolve(ROOT, "lib/printf.s"), "utf8") + NL + stubs;
const drv = ["_start:", "  li    r18, 0xF0000", "  bl    main", "  sd    r21, 0(r0)", "  ecall"].join(NL);
const prog = assemble(drv + NL + body);
const mem = Buffer.alloc(0x100000);
mem.set(Buffer.from(prog.image));
for (let i = 0; i < prog.words.length; i++) mem.writeUInt32LE(Number(prog.words[i]) >>> 0, i * 4);
writeFileSync(resolve(OUT, "fp.img"), mem);
const outAddr = (prog.symbols["_out"] >>> 0).toString(16);
console.log("[dbg] _out =", outAddr, "words =", prog.words.length);
let out = "";
try {
  out = execFileSync("wsl", ["-e", "bash", "-lc",
    "cd /mnt/d/dsh_workspace/RM-Tools/sim && ./rmsim --image /mnt/d/dsh_workspace/RM-Compiler/build-fpunify/fp.img --out-addr " + outAddr + " --max-steps 5000000 --stats"],
    { encoding: "utf8", stdio: ["ignore", "pipe", "pipe"] });
} catch (e) { out = (e.stdout || "") + (e.stderr || ""); }
console.log(out.trimEnd());
if (!out.includes("FP-UNIFY PASS")) { console.log("RESULT: FAIL"); process.exitCode = 1; } else console.log("RESULT: PASS");
