import { readFileSync } from "node:fs";
import { createRequire } from "node:module";
import { assemble } from "../asm-shim.mjs";
const NL = String.fromCharCode(10);
const req = createRequire("D:/dsh_workspace/RM-Tools/iss.cjs");
const { run } = req("./iss.cjs");
const body = readFileSync("D:/dsh_workspace/RM-Compiler/build/prog.s", "utf8") + NL + readFileSync("D:/dsh_workspace/RM-Compiler/lib/printf.s", "utf8");
const drv = [
  "_start:",
  "  li    r18, 0x7E00",
  "  bl    gl",
  "  sd    r21, 0(r0)",
  "  bl    mlen",
  "  sd    r21, 8(r0)",
  "  li    r21, 1",
  "  bl    getc2",
  "  sd    r21, 16(r0)",
  "  li    r21, 1",
  "  bl    pick",
  "  sd    r21, 24(r0)",
  "  li    r21, 5",
  "  bl    pick",
  "  sd    r21, 32(r0)",
  "  li    r21, 0x3000",
  "  bl    use_struct",
  "  sd    r21, 40(r0)",
  "  la    r21, _fmt",
  "  li    r22, 123",
  "  bl    printf",
  "  ecall",
].join(NL);
const dataSec = ".data" + NL + "_fmt: .asciz \"val=%ld\"" + NL;
const prog = assemble(drv + NL + body + NL + dataSec);
const view = new DataView(prog.image.buffer);
view.setBigInt64(0x3000, 7n, true);
view.setInt32(0x3008, 3, true);
view.setInt32(0x300C, 4, true);
const res = run(prog.words, 200000, false, {}, null, prog.image);
const got = [0,8,16,24,32,40].map(o => res.dv.getBigUint64(o, true).toString());
const exp = ["42","5","101","20","99","14"];
let ok = true;
for (let i=0;i<exp.length;i++) if (got[i] !== exp[i]) { ok = false; console.log("  不符 项"+i+": 得到 "+got[i]+" 期望 "+exp[i]); }
// printf 输出
const outAddr = prog.symbols["_out"];
let out = ""; if (outAddr !== undefined) { for (let i=0;i<64;i++) { const b = res.mem[outAddr+i]; if (!b) break; out += String.fromCharCode(b); } }
const printfOK = out === "val=123";
console.log((ok?"PASS":"FAIL") + " 全局/字符串/结构体/switch -> " + got.join(", "));
console.log((printfOK?"PASS":"FAIL") + " printf 输出: \"" + out + "\" (期望 val=123)");
console.log("steps:", res.steps);
process.exit(ok && printfOK ? 0 : 1);