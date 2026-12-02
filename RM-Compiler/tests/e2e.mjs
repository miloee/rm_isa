// RM 编译器端到端测试：C -> clang IR -> rmcc 汇编 -> 模拟器执行
import { readFileSync } from "node:fs";
import { createRequire } from "node:module";
const req = createRequire("D:/dsh_workspace/RM-Tools/iss.cjs");
const { assemble, run } = req("./iss.cjs");
const demo = readFileSync("D:/dsh_workspace/RM-Compiler/tests/demo.s", "utf8");
const driverLines = [
  "_start:",
  "  lu12i r18, 7",
  "  addi  r21, r0, -42",
  "  bl    abs2",
  "  sd    r21, 0(r0)",
  "  lu12i r21, 1",
  "  addi  r22, r0, 5",
  "  bl    sum",
  "  sd    r21, 8(r0)",
  "  addi  r21, r0, 10",
  "  bl    fib",
  "  sd    r21, 16(r0)",
  "  lu12i r21, 2",
  "  addi  r22, r0, 4",
  "  bl    vsum",
  "  sd    r21, 24(r0)",
  "  ecall",
];
const src = driverLines.join("\n") + "\n" + demo;
const { words } = assemble(src);
const mem = {};
const a8 = [];
for (const v of [1n,2n,3n,4n,5n]) { const b = Buffer.alloc(8); b.writeBigUInt64LE(v); a8.push(...b); }
const a4 = [];
for (const v of [10,20,30,40]) { const b = Buffer.alloc(4); b.writeUInt32LE(v); a4.push(...b); }
mem[0x1000] = a8; mem[0x2000] = a4;
const res = run(words, 200000, false, {}, mem);
const got = [0,8,16,24].map(o => res.dv.getBigUint64(o, true).toString());
console.log("abs2(-42) =", got[0], "(期望 42)");
console.log("sum       =", got[1], "(期望 15)");
console.log("fib(10)   =", got[2], "(期望 55)");
console.log("vsum      =", got[3], "(期望 100)");
console.log("步数:", res.steps);
const ok = got[0]==="42" && got[1]==="15" && got[2]==="55" && got[3]==="100";
console.log(ok ? "PASS 编译器端到端" : "FAIL");
process.exit(ok ? 0 : 1);