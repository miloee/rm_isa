#!/usr/bin/env node
// 从 RM-Test-Vectors.csv 生成 RMInstrInfo.td（第一批子集：R2/R3/CSEL/CMOV/I/U/B2/B1/J/SYS/P）
import { readFileSync, writeFileSync } from "node:fs";

const csvPath = process.argv[2] || "D:/dsh_workspace/RM-Test-Vectors.csv";
const outPath = process.argv[3] || "D:/dsh_workspace/llvm-target/RM-mc/RMInstrInfo.td";

function parseCsvLine(l) {
  const out = []; let cur = "", q = false;
  for (let i = 0; i < l.length; i++) {
    const ch = l[i];
    if (q) { if (ch === '"') { if (l[i + 1] === '"') { cur += '"'; i++; } else q = false; } else cur += ch; }
    else { if (ch === '"') q = true; else if (ch === ",") { out.push(cur); cur = ""; } else cur += ch; }
  }
  out.push(cur); return out;
}
const lines = readFileSync(csvPath, "utf8").split("\n").filter(l => l.trim());
const hdr = parseCsvLine(lines[0]);
const rows = lines.slice(1).map(l => { const c = parseCsvLine(l); return Object.fromEntries(hdr.map((h, i) => [h, c[i] ?? ""])); });

const regClass = (tok) => tok.startsWith("f") ? "FPR" : tok.startsWith("c") ? "CReg" : "GPR";
const isReg = (tok) => /^[rfc]\d+$/.test(tok);
function splitOps(asm) {
  const i = asm.indexOf(" ");
  if (i < 0) return [];
  const rest = asm.slice(i + 1).trim();
  if (!rest) return [];
  const out = []; let cur = "", d = 0;
  for (const ch of rest) {
    if (ch === "(") d++;
    if (ch === ")") d--;
    if (ch === "," && d === 0) { out.push(cur.trim()); cur = ""; } else cur += ch;
  }
  if (cur.trim()) out.push(cur.trim());
  return out;
}
const SYS = ["ecall", "ebreak", "wfi", "fence", "fence.i", "pause", "rdcycle", "rdtime"];

const defs = [];
const skipped = [];
for (const r of rows) {
  const mn = r.mnemonic, fmt = r.format, major = r.major, funct = r.funct;
  const ops = splitOps(r.assembly);
  const NAME = mn.toUpperCase().replace(/\./g, "_");
  try {
    if (SYS.includes(mn)) {
      defs.push('def ' + NAME + ' : RM_SYS<"' + r.assembly.replace(/ /g, "") + '", ' + funct + '>;');
      continue;
    }
    if (fmt === "R") {
      if (mn === "csel") {
        defs.push('def CSEL : RM_CSEL<0, (outs GPR:$rd), (ins GPR:$rs1, GPR:$rs2, CReg:$cr), "csel $rd, $rs1, $rs2, $cr">;');
        continue;
      }
      if (mn === "cmov") {
        defs.push('def CMOV : RM_CMOV<0, (outs GPR:$rd), (ins GPR:$rs1, CReg:$cr), "cmov $rd, $rs1, $cr">;');
        continue;
      }
      if (ops.some(o => o.includes("("))) { skipped.push(mn); continue; }
      const regs = ops.filter(isReg);
      if (ops.length === 2 && regs.length === 2) {
        defs.push('def ' + NAME + ' : RM_R2<' + major + ', ' + funct + ', (outs ' + regClass(ops[0]) + ':$rd), (ins ' + regClass(ops[1]) + ':$rs1), "' + mn + ' $rd, $rs1">;');
        continue;
      }
      if (ops.length === 3 && regs.length === 3) {
        defs.push('def ' + NAME + ' : RM_R3<' + major + ', ' + funct + ', (outs ' + regClass(ops[0]) + ':$rd), (ins ' + regClass(ops[1]) + ':$rs1, ' + regClass(ops[2]) + ':$rs2), "' + mn + ' $rd, $rs1, $rs2">;');
        continue;
      }
      skipped.push(mn); continue;
    }
    if (fmt === "I") {
      if (mn === "cseli") {
        defs.push('def CSELI : RM_CSELI<(outs GPR:$rd), (ins GPR:$rs1, imm8:$imm8, CReg:$cr), "cseli $rd, $rs1, $imm8, $cr">;');
        continue;
      }
      if (ops.some(o => o.includes("("))) {
        const m = ops[1].match(/^(-?\d+)\((\w+)\)$/);
        if (!m) { skipped.push(mn); continue; }
        const isStore = /^(sb|sh|sw|sd)$/.test(mn);
        if (isStore) {
          defs.push('def ' + NAME + ' : RM_I<' + major + ', (outs), (ins GPR:$rd, simm12:$imm12, GPR:$rs1), "' + mn + ' $rd, $imm12($rs1)">;');
        } else {
          defs.push('def ' + NAME + ' : RM_I<' + major + ', (outs GPR:$rd), (ins simm12:$imm12, GPR:$rs1), "' + mn + ' $rd, $imm12($rs1)">;');
        }
        continue;
      }
      if (ops.length === 3 && isReg(ops[1])) {
        defs.push('def ' + NAME + ' : RM_I<' + major + ', (outs GPR:$rd), (ins GPR:$rs1, simm12:$imm12), "' + mn + ' $rd, $rs1, $imm12">;');
        continue;
      }
      skipped.push(mn); continue;
    }
    if (fmt === "U") {
      defs.push('def ' + NAME + ' : RM_U<' + major + ', (outs GPR:$rd), (ins uimm19:$imm19), "' + mn + ' $rd, $imm19">;');
      continue;
    }
    if (fmt === "B2") {
      if (mn === "jirl") { skipped.push(mn); continue; }
      defs.push('def ' + NAME + ' : RM_B2<' + major + ', (outs), (ins GPR:$rs1, GPR:$rs2, off13br:$off13), "' + mn + ' $rs1, $rs2, $off13">;');
      continue;
    }
    if (fmt === "B1") {
      if (mn === "ret") { defs.push('def RET : RM_RET;'); continue; }
      if (mn === "jr") {
        defs.push('def JRD : RM_B1<' + major + ', (outs), (ins GPR:$rs, off19br:$off19), "jr $rs, $off19">;');
        continue;
      }
      defs.push('def ' + NAME + ' : RM_B1<' + major + ', (outs), (ins GPR:$rs, off19br:$off19), "' + mn + ' $rs, $off19">;');
      continue;
    }
    if (fmt === "J") {
      defs.push('def ' + NAME + ' : RM_J<' + major + ', (outs), (ins off25br:$off25), "' + mn + ' $off25">;');
      continue;
    }
    if (fmt === "P") {
      defs.push('def ' + NAME + ' : RM_P<' + major + ', (outs GPR:$rd), (ins off13p:$imm13, GPR:$rs1), "' + mn + ' $rd, $imm13($rs1)">;');
      continue;
    }
    skipped.push(mn);
  } catch (e) {
    skipped.push(mn);
  }
}

const header = [
  "//===- RMInstrInfo.td - RM Instruction Definitions --------*- tablegen -*-===//",
  "// 自动生成：不要手改；改生成器 RM-mc/utils/gen-rm-instrs.mjs",
  "",
  "include \"RMInstrFormats.td\"",
  "",
  "class RMImmAsmOperand : AsmOperandClass {",
  "  let Name = \"Imm\";",
  "  let RenderMethod = \"addImmOperands\";",
  "}",
  "def simm12 : Operand<i32> { let ParserMatchClass = RMImmAsmOperand; }",
  "def uimm19 : Operand<i32> { let ParserMatchClass = RMImmAsmOperand; }",
  "def imm8   : Operand<i32> { let ParserMatchClass = RMImmAsmOperand; }",
  "def off13br : Operand<i32> { let ParserMatchClass = RMImmAsmOperand; let EncoderMethod = \"getImmScale4\"; }",
  "def off19br : Operand<i32> { let ParserMatchClass = RMImmAsmOperand; let EncoderMethod = \"getImmScale4\"; }",
  "def off25br : Operand<i32> { let ParserMatchClass = RMImmAsmOperand; let EncoderMethod = \"getImmScale4\"; }",
  "def off13p  : Operand<i32> { let ParserMatchClass = RMImmAsmOperand; let EncoderMethod = \"getImmScale8\"; }",
  "",
  "class RM_SYS<string asmstr, bits<7> funct> : InstRM<0x04, (outs), (ins), asmstr> {",
  "  let Inst{13-7} = funct;",
  "}",
  "class RM_RET : InstRM<0x72, (outs), (ins), \"ret\"> {",
  "  let Inst{31-26} = 16;",
  "}",
  "",
];
writeFileSync(outPath, header.concat(defs).join("\n") + "\n", "utf8");
console.log("generated:", outPath, "defs:", defs.length, "skipped:", skipped.length);
console.log("skipped:", skipped.slice(0, 40).join(","));
