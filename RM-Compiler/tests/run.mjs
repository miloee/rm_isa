// RM 编译器回归测试：端到端执行 + 条件执行 pass
import { readFileSync } from "node:fs";
import { createRequire } from "node:module";
import { execFileSync } from "node:child_process";
import { assemble } from "../asm-shim.mjs";
const NL = String.fromCharCode(10);
const req = createRequire("D:/dsh_workspace/RM-Tools/iss.cjs");
const { run } = req("./iss.cjs");
const NODE = process.execPath;
const compile = (ll, s) => execFileSync(NODE, ["D:/dsh_workspace/RM-Compiler/rmcc.mjs", ll, s]);
compile("D:/dsh_workspace/RM-Compiler/tests/demo.ll", "D:/dsh_workspace/RM-Compiler/tests/demo.s");
compile("D:/dsh_workspace/RM-Compiler/tests/ifconv.ll", "D:/dsh_workspace/RM-Compiler/tests/ifconv.s");
const demo = readFileSync("D:/dsh_workspace/RM-Compiler/tests/demo.s", "utf8");
const drv = [
  "_start:",
  "  li    r18, 0x7F00",
  "  li    r21, -42",
  "  bl    abs2",
  "  sd    r21, 0(r0)",
  "  li    r21, 0x1000",
  "  li    r22, 5",
  "  bl    sum",
  "  sd    r21, 8(r0)",
  "  li    r21, 10",
  "  bl    fib",
  "  sd    r21, 16(r0)",
  "  li    r21, 0x2000",
  "  li    r22, 4",
  "  bl    vsum",
  "  sd    r21, 24(r0)",
  "  ecall",
].join(NL);
const prog = assemble(drv + NL + demo);
const view = new DataView(prog.image.buffer);
[1n,2n,3n,4n,5n].forEach((v,i)=>view.setBigUint64(0x1000 + i*8, v, true));
[10,20,30,40].forEach((v,i)=>view.setUint32(0x2000 + i*4, v, true));
const res = run(prog.words, 200000, false, {}, null, prog.image);
const got = [0,8,16,24].map(o => res.dv.getBigUint64(o, true).toString());
const e2eOK = got[0]==="42" && got[1]==="15" && got[2]==="55" && got[3]==="100";
console.log((e2eOK?"PASS":"FAIL") + " 端到端 (abs2/sum/fib/vsum) -> " + got.join(", "));
const ic = readFileSync("D:/dsh_workspace/RM-Compiler/tests/ifconv.s", "utf8");
const cselN = (ic.match(/csel/g)||[]).length;
const brN = (ic.match(/\b(bnez|beq|bne|blt|bge|bltu|bgeu)\b/g)||[]).length;
const ifOK = cselN >= 3 && brN === 0;
console.log((ifOK?"PASS":"FAIL") + " 条件执行 pass: csel=" + cselN + ", 分支=" + brN);
console.log(e2eOK && ifOK ? "全部通过" : "有失败");
process.exit(e2eOK && ifOK ? 0 : 1);