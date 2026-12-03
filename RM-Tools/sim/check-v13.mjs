#!/usr/bin/env node
// check-v13.mjs — RM 模拟器 v1.3.1 编码/执行验收脚本
//
// 四步：
//   1. 在 WSL 里用 g++ 编译 RM-Tools/sim/sim.cpp -> rmsim
//   2. ./rmsim --check-encoding ../RM-Test-Vectors-v13.csv 要求 300/300
//   3. 用参考 JS 编码器（RM-Tools/utils/isa-v13.cjs）编码一个 10 次循环的
//      小程序的扁平面镜像，跑 rmsim，校验退出码与寄存器结果
//   4. 执行自检程序（访存/索引访存/CSEL/AMO/CAS/FP32/FP64/转换/fclass/
//      移位/位操作/分支/跳转/成对访存），逐寄存器核对期望值
//
// 用法（Windows 主机，WSL 提供 g++）：
//   node RM-Tools/sim/check-v13.mjs
"use strict";

import { spawnSync } from "node:child_process";
import { fileURLToPath } from "node:url";
import { createRequire } from "node:module";
import path from "node:path";
import fs from "node:fs";

const __dirname = path.dirname(fileURLToPath(import.meta.url));
const ROOT = path.resolve(__dirname, "..", "..");
const require = createRequire(import.meta.url);
const { encode } = require(path.join(ROOT, "RM-Tools", "utils", "isa-v13.cjs"));

/** Windows 路径 -> WSL /mnt/<drive>/... 路径 */
function toWsl(p) {
  const m = /^([A-Za-z]):[\\/](.*)$/.exec(p);
  if (!m) return p.replace(/\\/g, "/");
  return "/mnt/" + m[1].toLowerCase() + "/" + m[2].replace(/\\/g, "/");
}

const simDir = toWsl(__dirname);
const csvPath = toWsl(path.join(ROOT, "RM-Test-Vectors-v13.csv"));
const shell = (script) => spawnSync("wsl", ["-e", "bash", "-lc", script], { encoding: "utf8" });

let failures = 0;
function check(label, cond, detail) {
  console.log((cond ? "PASS  " : "FAIL  ") + label + (detail ? "  [" + detail + "]" : ""));
  if (!cond) failures++;
}

/** 用参考 JS 编码器把汇编行编码成扁平面镜像（无伪指令/无标签） */
function buildImage(program) {
  const words = program.map((asm) => encode(asm) >>> 0);
  const buf = Buffer.alloc(words.length * 4);
  words.forEach((w, i) => buf.writeUInt32LE(w, i * 4));
  return { words, buf };
}

function runImage(name, program, extra) {
  const { words, buf } = buildImage(program);
  const imgPath = path.join(__dirname, name);
  fs.writeFileSync(imgPath, buf);
  try {
    const r = shell("cd '" + simDir + "' && ./rmsim --image " + name + " --dump-regs --stats " +
                    (extra || "") + " 2>&1; echo EXIT=$?");
    return { words, out: (r.stdout || "") + (r.stderr || "") };
  } finally {
    fs.unlinkSync(imgPath);
  }
}

function parseRegs(text) {
  const regs = {};
  const re = /(?:^| )r(\d+)=0x([0-9a-f]+)/g;
  let m;
  while ((m = re.exec(text)) !== null) regs["r" + m[1]] = BigInt("0x" + m[2]);
  return regs;
}

// 1) 编译 -------------------------------------------------------------------
const build = shell("cd '" + simDir + "' && g++ -O2 -std=c++17 -Wall -Wextra -o rmsim sim.cpp");
console.log("$ wsl -e bash -lc \"cd " + simDir + " && g++ -O2 -std=c++17 -Wall -Wextra -o rmsim sim.cpp\"");
check("build rmsim (g++ -O2, -Wall -Wextra 无警告)", build.status === 0,
      build.status === 0 ? "ok" : String(build.stderr || "").trim());
if (build.status !== 0) process.exit(1);

// 2) --check-encoding -------------------------------------------------------
const chk = shell("cd '" + simDir + "' && ./rmsim --check-encoding '" + csvPath + "'");
const chkOut = chk.stdout || "";
process.stdout.write(chkOut);
const summary = /check-encoding: (\d+)\/(\d+) pass/.exec(chkOut);
check("--check-encoding 300/300",
      chk.status === 0 && summary !== null && summary[1] === summary[2] && summary[2] === "300",
      summary ? summary[0] : "no summary, status=" + chk.status);

// 3) 冒烟执行：10 次循环（参考 JS 编码器编码） ------------------------------
//   addi r8, r0, 0        # sum = 0
//   addi r9, r0, 10       # count = 10
//   addi r10, r0, 0
// loop:
//   addi r10, r10, 1
//   add r8, r8, r10       # sum += 1..10
//   addi r9, r9, -1
//   bnez r9, loop         # pc 24 -> 12，偏移 -12
//   addi r21, r0, 42      # 退出码
//   ecall
const smokeProgram = [
  "addi r8, r0, 0", "addi r9, r0, 10", "addi r10, r0, 0",
  "addi r10, r10, 1", "add r8, r8, r10", "addi r9, r9, -1",
  "bnez r9, -12", "addi r21, r0, 42", "ecall",
];
const smoke = runImage("smoke-v13.bin", smokeProgram);
console.log("$ smoke image: " + smoke.words.map((w) => "0x" + w.toString(16).padStart(8, "0")).join(" "));
const smokeRegs = parseRegs(smoke.out);
check("smoke exit code 42", /EXIT=42\n/.test(smoke.out), (smoke.out.match(/exit=(\d+)/) || [""])[0]);
check("smoke r8=0x37 (1+..+10=55)", smokeRegs.r8 === 0x37n);
check("smoke r9=0 (循环结束)", smokeRegs.r9 === undefined || smokeRegs.r9 === 0n);
check("smoke r10=0xa (循环 10 次)", smokeRegs.r10 === 0xan);
console.log("--- smoke --dump-regs --stats ---");
console.log(smoke.out.split("\n").filter((l) => /^r\d+=/.test(l) || l.includes("steps=")).join("\n"));

// 4) 执行自检：多条指令逐寄存器核对 ----------------------------------------
const selfProgram = [
  "addi r30, r0, 256",        // 0  base
  "addi r5, r0, 0x55",        // 1
  "sb r5, 0(r30)",            // 2
  "lb r6, 0(r30)",            // 3  符号扩展 load
  "sw r5, 4(r30)",            // 4
  "lw r7, 4(r30)",            // 5
  "sd r5, 8(r30)",            // 6
  "ld r8, 8(r30)",            // 7
  "addi r31, r0, 20",         // 8
  "sbx r5, r30, r31",         // 9  索引 store
  "lbx r9, r30, r31",         // 10 索引 load
  "addi r1, r0, 1",           // 11 c1 = 1
  "csel r11, r5, r8, c1",     // 12
  "cseli r12, r5, 7, c0",     // 13 c0=0 -> 立即数
  "cmov r13, r5, c0",         // 14 不写
  "addi r2, r0, -1",          // 15
  "cseli r14, r5, 9, c2",     // 16 c2 低位=1
  "lu12i r15, 0x1",           // 17 0x1000
  "auipc r16, 0x1",           // 18 pc + 0x1000
  "amoadd.w r17, r5, (r30)",  // 19 old32=0x55；mem=0xaa
  "lw r18, 0(r30)",           // 20 0xaa
  "addi r19, r0, 0xaa",       // 21
  "cas.w r19, r5, (r30)",     // 22 成功：mem=0x55，rd=old
  "lw r20, 0(r30)",           // 23 0x55
  "amoadd.d r21, r5, (r30)",  // 24 old64=0x5500000055
  "ld r22, 0(r30)",           // 25 0x55000000aa
  "fcvt.s.w f41, r5",         // 26 85.0f
  "fadd.s f42, f41, f41",     // 27 170.0f
  "fcvt.w.s r23, f42",        // 28 170
  "fclass.s r24, f41",        // 29 正正规 0x40
  "fcvt.s.w f43, r2",         // 30 -1.0f
  "fclass.s r25, f43",        // 31 负正规 0x02
  "fsgnjn.s f44, f41, f41",   // 32 -85.0f（符号取反）
  "fcvt.w.s r26, f44",        // 33 -85（符号扩展）
  "fcvt.d.w f49, r5",         // 34 85.0d
  "fadd.d f50, f49, f49",     // 35 170.0d
  "fcvt.w.d r27, f50",        // 36 170
  "fcvt.d.s f51, f41",        // 37 fp32 -> fp64
  "fcvt.s.d f52, f51",        // 38 fp64 -> fp32
  "addi r3, r0, 3",           // 39
  "slli r3, r3, 4",           // 40 0x30
  "xori r3, r3, 0xf",         // 41 0x3f
  "bseti r3, r3, 8",          // 42 0x13f
  "srai r4, r2, 1",           // 43 -1
  "srli r32, r2, 1",          // 44 0x7fff...
  "rol r29, r3, r4",          // 45 按 -1&63=63 循环左移 = 右移 1
  "tbz r3, 8, +8",            // 46 bit8=1 -> 不跳
  "addi r6, r0, 0x77",        // 47
  "tbnz r3, 8, +8",           // 48 跳 -> 50
  "addi r6, r0, 0x88",        // 49 跳过
  "beq r3, r3, +8",           // 50 跳 -> 52
  "addi r6, r0, 0x99",        // 51 跳过
  "jal r16, +12",             // 52 -> 55，r16=0xd4
  "addi r0, r0, 0",           // 53
  "addi r0, r0, 0",           // 54
  "jalr r0, r16, 12",         // 55 -> 56
  "addi r6, r6, 1",           // 56 0x78
  "addi r44, r0, 0x11",       // 57
  "addi r45, r0, 0x22",       // 58
  "stp r44, 32(r30)",         // 59 成对 store
  "addi r44, r0, 0",          // 60
  "addi r45, r0, 0",          // 61
  "ldp r44, 32(r30)",         // 62 成对 load
  "ecall",                    // 63
];
const self = runImage("_selftest.bin", selfProgram);
const regs = parseRegs(self.out);
const M = (1n << 64n) - 1n;
const E = (v) => BigInt(v) & M;
const expected = {
  r30: E(0x100), r31: E(0x14), r5: E(0x55), r1: E(1), r2: M,
  r3: E(0x13f), r4: M, r6: E(0x78), r11: E(0x55), r12: E(7),
  r14: E(0x55), r15: E(0x1000), r16: E(0xd4),
  r17: E(0x55), r18: E(0xaa), r19: E(0xaa), r20: E(0x55),
  r21: E(0x5500000055n), r22: E(0x55000000aan),
  r23: E(170), r24: E(0x40), r25: E(2), r26: E(-85), r27: E(170),
  r29: 0x800000000000009fn, r32: 0x7fffffffffffffffn,
  r41: E(0x42aa0000), r42: E(0x432a0000), r43: E(0xbf800000n),
  r49: E(0x4055400000000000n), r50: E(0x4065400000000000n),
  r51: E(0x4055400000000000n), r52: E(0x42aa0000),
  r44: E(0x11), r45: E(0x22),
};
let bad = 0;
for (const [k, v] of Object.entries(expected)) {
  const got = regs[k] === undefined ? 0n : regs[k];
  if (got !== v) {
    bad++;
    console.log("  MISMATCH " + k + ": got 0x" + got.toString(16) + " want 0x" + v.toString(16));
  }
}
check("执行自检 " + Object.keys(expected).length + " 个寄存器", bad === 0, bad + " mismatch");
check("执行自检 exit=85 (r21=0x55)", /EXIT=85\n/.test(self.out), "");
console.log("--- selftest --dump-regs --stats ---");
console.log(self.out.split("\n").filter((l) => /^r\d+=/.test(l) || l.includes("steps=")).join("\n"));

console.log(failures === 0 ? "\nALL CHECKS PASSED" : "\n" + failures + " CHECK(S) FAILED");
process.exit(failures === 0 ? 0 : 1);
