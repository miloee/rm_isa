const {encode,decode,toAsm}=require("./isa-v13.cjs");
const tests=["add r8, r9, r10","clz r8, r9","bclri r8, r9, 3","mv r8, r9","lbx r8, r9, r10","amoadd.d r8, r9, (r10)","cas.w r8, r9, (r10)","fadd.s f8, f9, f10","fmadd.d f8, f9, f10","feq.s r8, f9, f10","fcvt.s.d f8, f9","fcvt.w.s r8, f9","fcvt.s.e4m3 f8, f9","fclass.d r8, f9","rdcycle r8","ecall","lu12i r8, 0x12345","auipc r8, 0x10","jal r16, +0x20","jalr r16, r9, 8","beq r8, r9, +16","tbz r8, 5, +16","ldp r44, 0(sp)","stp r44, 0(sp)","csrrw r8, 0x100, r9","csrrwi r8, 0x100, 5","addi r8, r9, -8","slli r8, r9, 3","andi r8, r9, 127","csel r8, r9, r10, c1","cseli r8, r9, 5, c1","j +0x100"];
let bad=0;
for (const a of tests) {
  try {
    const w=encode(a); const back=toAsm(decode(w)); const ok=w===encode(back);
    if(!ok) bad++;
    console.log(ok?"OK ":"BAD", a.padEnd(24), "0x"+w.toString(16).padStart(8,"0"), "->", back);
  } catch(e) { bad++; console.log("ERR", a, e.message); }
}
console.log("bad=",bad);
