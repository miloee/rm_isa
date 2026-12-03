#!/usr/bin/env node
// llc-global：全局变量 store/load 端到端（llc -filetype=obj -> ld.lld -> spike-rm）
import { readFileSync, writeFileSync, mkdirSync } from "node:fs";
import { execFileSync } from "node:child_process";
import { fileURLToPath } from "node:url";
import { dirname, resolve } from "node:path";
const HERE = dirname(fileURLToPath(import.meta.url));
const ROOT = resolve(HERE, "..");
const OUT = resolve(ROOT, "build-llc");
mkdirSync(OUT, { recursive: true });
const LLVM_BIN = process.env.RM_LLVM_BIN || "/home/milo/rvv-alt/llvm-official/build-official/bin";
const SPIKE = process.env.RM_SPIKE || "/home/milo/rvv-alt/riscv-isa-sim/riscv-isa-sim/build/rm-spike";
const startup = ["  .text", "  .globl _start", "_start:", "  li sp, 0x80000", "  li r21, 42", "  bl st", "  bl ld", "  ecall"].join("\n") + "\n";
writeFileSync(resolve(OUT, "global-startup.s"), startup, "utf8");
execFileSync("wsl", ["-e", "bash", "-lc",
  "set -e; cd " + LLVM_BIN + "/..; " +
  "./bin/llvm-mc -triple=rm -filetype=obj /mnt/d/dsh_workspace/RM-Compiler/build-llc/global-startup.s -o /tmp/rg-start.o; " +
  "./bin/llc -mtriple=rm -O0 -filetype=obj /mnt/d/dsh_workspace/RM-Compiler/tests/llc-global-rw.ll -o /tmp/rg.o; " +
  "./bin/ld.lld -m elf64rm -e _start -o /tmp/rg.elf /tmp/rg-start.o /tmp/rg.o"],
  { stdio: "inherit" });
let out = "";
try {
  out = execFileSync("wsl", ["-e", "bash", "-lc",
    SPIKE + " /tmp/rg.elf --dump-regs --out-addr 0x121c4 2>&1"], { encoding: "utf8" });
} catch (e) { out = (e.stdout || "") + (e.stderr || ""); }
const m = out.match(/r21=0x([0-9a-fA-F]+)/);
const v = m ? parseInt(m[1], 16) : null;
console.log(out.trim());
console.log(v === 42 ? "RESULT: PASS (global store/load roundtrip = 42)" : "RESULT: FAIL r21=" + (m ? "0x" + m[1] : "?"));
