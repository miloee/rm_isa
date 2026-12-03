import { assemble } from "file:///D:/dsh_workspace/RM-Tools/asm.mjs";
import { writeFileSync } from "node:fs";
const body = [
"_start:",
"  movz r1, 65535, 1",
"  movz r0, 65535, 0",
"  or r0, r0, r1",
"  movz r1, 65535, 2",
"  or r0, r0, r1",
"  movz r1, 65535, 3",
"  or r0, r0, r1",
"  ecall"
].join("\n");
const prog = assemble(body);
const mem = Buffer.alloc(0x100000);
mem.set(Buffer.from(prog.image));
for (let i = 0; i < prog.words.length; i++) mem.writeUInt32LE(Number(prog.words[i]) >>> 0, i * 4);
writeFileSync("D:/dsh_workspace/RM-Compiler/build-llc/const.img", mem);
console.log("words", prog.words.map(w => "0x" + BigInt.asUintN(32, BigInt(w)).toString(16)).join(" "));
