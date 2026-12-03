#!/usr/bin/env node
// 从 RM-Test-Vectors.csv 生成 RMInstrInfo.td（TableGen 指令定义）。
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

const isReg = (t) => /^([rfc]\d+|sp|ra)$/.test(t);
// ADR-001：统一寄存器，FP 操作数也用 GPR 类（fN 由汇编器映射为 rN 别名）
const cls = (_t) => "GPR";
const NAME = (mn) => mn.toUpperCase().replace(/\./g, "_");
const SYS = ["ecall", "ebreak", "wfi", "fence", "fence.i", "pause", "rdcycle", "rdtime"];

function splitOps(asm) {
  const i = asm.indexOf(" ");
  if (i < 0) return [];
  const rest = asm.slice(i + 1).trim();
  if (!rest) return [];
  const out = []; let cur = "", d = 0;
  for (const ch of rest) {
    if (ch === "(") d++; if (ch === ")") d--;
    if (ch === "," && d === 0) { out.push(cur.trim()); cur = ""; } else cur += ch;
  }
  if (cur.trim()) out.push(cur.trim());
  return out;
}

const defs = [];
const skipped = [];
for (const r of rows) {
  const mn = r.mnemonic, fmt = r.format, major = r.major, funct = r.funct || "0x0";
  const ops = splitOps(r.assembly);
  const N = NAME(mn);
  const D = (s) => '"' + s + '"';
  try {
    if (SYS.includes(mn)) { defs.push('def ' + N + ' : RM_SYS<' + D(r.assembly.replace(/ /g, "")) + ', ' + funct + '>;'); continue; }
    if (fmt === "R") {
      if (mn === "csel") { defs.push('def CSEL : RM_CSEL<0, (outs GPR:$rd), (ins GPR:$rs1, GPR:$rs2, CReg:$cr), "csel $rd, $rs1, $rs2, $cr">;'); continue; }
      if (mn === "cmov") { defs.push('def CMOV : RM_CMOV<0, (outs GPR:$rd), (ins GPR:$rs1, CReg:$cr), "cmov $rd, $rs1, $cr">;'); continue; }
      if (mn === "sb" || mn === "sw" || mn === "sd") {
        // 存储：值是被存的输入操作数（rd 字段），不是目的寄存器
        defs.push('def ' + N + ' : RM_IStore<' + major + ', (ins simm12:$imm12, GPR:$rs1, GPR:$rd), "' + mn + ' $rd, 
        defs.push('def ' + N + ' : RM_AMO<' + major + ', ' + funct + ', (outs ' + cls(ops[0]) + ':$rd), (ins ' + cls(ops[1]) + ':$rs2, GPR:$rs1), "' + mn + ' $rd, $rs2, (${rs1})">;');
        continue;
      }
      const regs = ops.filter(isReg);
      if (ops.length === 2 && regs.length === 2) {
        defs.push('def ' + N + ' : RM_R2<' + major + ', ' + funct + ', (outs ' + cls(ops[0]) + ':$rd), (ins ' + cls(ops[1]) + ':$rs1), "' + mn + ' $rd, $rs1">;');
        continue;
      }
      if (ops.length === 3 && regs.length === 3) {
        defs.push('def ' + N + ' : RM_R3<' + major + ', ' + funct + ', (outs ' + cls(ops[0]) + ':$rd), (ins ' + cls(ops[1]) + ':$rs1, ' + cls(ops[2]) + ':$rs2), "' + mn + ' $rd, $rs1, $rs2">;');
        continue;
      }
      if (ops.length === 3 && regs.length === 2) {
        defs.push('def ' + N + ' : RM_SHIFTI<' + major + ', ' + funct + ', (outs GPR:$rd), (ins GPR:$rs1, simm12:$shamt), "' + mn + ' $rd, $rs1, $shamt">;');
        continue;
      }
      skipped.push(mn); continue;
    }
    if (fmt === "I") {
      if (mn === "cseli") { defs.push('def CSELI : RM_CSELI<(outs GPR:$rd), (ins GPR:$rs1, imm8:$imm8, CReg:$cr), "cseli $rd, $rs1, $imm8, $cr">;'); continue; }
      if (ops.length === 1 && isReg(ops[0])) {
        defs.push('def ' + N + ' : RM_I1<' + major + ', (outs ' + cls(ops[0]) + ':$rd), (ins), "' + mn + ' $rd">;');
        continue;
      }
      if (ops.some(o => o.includes("("))) {
        defs.push('def ' + N + ' : RM_I<' + major + ', (outs ' + cls(ops[0]) + ':$rd), (ins simm12:$imm12, GPR:$rs1), "' + mn + ' $rd, $' + '{imm12}($' + '{rs1})">;');
        continue;
      }
      if (ops.length === 3 && isReg(ops[1])) {
        defs.push('def ' + N + ' : RM_I<' + major + ', (outs GPR:$rd), (ins GPR:$rs1, simm12:$imm12), "' + mn + ' $rd, $rs1, $imm12">;');
        continue;
      }
      if (ops.length === 3) {
        defs.push('def ' + N + ' : RM_I<' + major + ', (outs GPR:$rd), (ins simm12:$imm12, GPR:$rs1), "' + mn + ' $rd, $imm12, $rs1">;');
        continue;
      }
      skipped.push(mn); continue;
    }
    if (fmt === "U") { defs.push('def ' + N + ' : RM_U<' + major + ', (outs GPR:$rd), (ins uimm19:$imm19), "' + mn + ' $rd, $imm19">;'); continue; }
    if (fmt === "B2") {
      if (mn === "jirl") { defs.push('def JIRL : RM_JIRL<(outs GPR:$rd), (ins GPR:$rs1, off13br:$off13), "jirl $rd, $rs1, $off13">;'); continue; }
      defs.push('def ' + N + ' : RM_B2<' + major + ', (outs), (ins GPR:$rs1, GPR:$rs2, off13br:$off13), "' + mn + ' $rs1, $rs2, $off13">;');
      continue;
    }
    if (fmt === "B1") {
      if (mn === "ret") { defs.push('def RET : RM_RET;'); continue; }
      if (mn === "jr") { defs.push('def JRD : RM_B1<' + major + ', (outs), (ins GPR:$rs, off19br:$off19), "jr $rs, $off19">;'); continue; }
      defs.push('def ' + N + ' : RM_B1<' + major + ', (outs), (ins GPR:$rs, off19br:$off19), "' + mn + ' $rs, $off19">;');
      continue;
    }
    if (fmt === "J") { defs.push('def ' + N + ' : RM_J<' + major + ', (outs), (ins off25br:$off25), "' + mn + ' $off25">;'); continue; }
    if (fmt === "P") { defs.push('def ' + N + ' : RM_P<' + major + ', (outs GPR:$rd), (ins off13p:$imm13, GPR:$rs1), "' + mn + ' $rd, $' + '{imm13}($' + '{rs1})">;'); continue; }
    if (fmt === "BT") { defs.push('def ' + N + ' : RM_BT<' + major + ', (outs), (ins GPR:$rs, simm12:$bitpos, off13br:$off13), "' + mn + ' $rs, $bitpos, $off13">;'); continue; }
    if (fmt === "MZ") { defs.push('def ' + N + ' : RM_MZ<' + major + ', (outs GPR:$rd), (ins uimm19:$imm16, simm12:$sh), "' + mn + ' $rd, $imm16, $sh">;'); continue; }
    skipped.push(mn);
  } catch (e) { skipped.push(mn); }
}

const header = [
"//===- RMInstrInfo.td - RM Instruction Definitions --------*- tablegen -*-===//",
"// 自动生成：不要手改；改生成器 RM-mc/utils/gen-rm-instrs.mjs",
"",
"include \"RMInstrFormats.td\"",
"",
"def simm12 : Operand<i32> { let ParserMatchClass = ImmAsmOperand; let DecoderMethod = \"DecodeSImm<12>\"; }",
"def uimm19 : Operand<i32> { let ParserMatchClass = ImmAsmOperand; let DecoderMethod = \"DecodeUImm<19>\"; }",
"def imm8   : Operand<i32> { let ParserMatchClass = ImmAsmOperand; let DecoderMethod = \"DecodeUImm<8>\"; }",
"def off13br : Operand<i32> { let ParserMatchClass = ImmAsmOperand; let EncoderMethod = \"getImmScale4\"; let DecoderMethod = \"DecodeSImmScaled<13,2>\"; }",
"def off19br : Operand<i32> { let ParserMatchClass = ImmAsmOperand; let EncoderMethod = \"getImmScale4\"; let DecoderMethod = \"DecodeSImmScaled<19,2>\"; }",
"def off25br : Operand<i32> { let ParserMatchClass = ImmAsmOperand; let EncoderMethod = \"getImmScale4\"; let DecoderMethod = \"DecodeSImmScaled<25,2>\"; }",
"def off13p  : Operand<i32> { let ParserMatchClass = ImmAsmOperand; let EncoderMethod = \"getImmScale8\"; }",
"",
"class RM_SYS<string asmstr, bits<7> funct> : InstRM<0x04, (outs), (ins), asmstr> {",
"  let Inst{13-7} = funct;",
"}",
"class RM_RET : InstRM<0x72, (outs), (ins), \"ret\"> {",
"  let isReturn = 1;",
"  let isTerminator = 1;",
"  let isBarrier = 1;",
"  let Inst{31-26} = 16;",
"}",
"",
];
writeFileSync(outPath, header.concat(defs).join("\n") + "\n", "utf8");
console.log("generated:", outPath, "defs:", defs.length, "skipped:", skipped.length);
if (skipped.length) console.log("skipped:", skipped.join(","));
 + '{imm12}(
        defs.push('def ' + N + ' : RM_AMO<' + major + ', ' + funct + ', (outs ' + cls(ops[0]) + ':$rd), (ins ' + cls(ops[1]) + ':$rs2, GPR:$rs1), "' + mn + ' $rd, $rs2, (${rs1})">;');
        continue;
      }
      const regs = ops.filter(isReg);
      if (ops.length === 2 && regs.length === 2) {
        defs.push('def ' + N + ' : RM_R2<' + major + ', ' + funct + ', (outs ' + cls(ops[0]) + ':$rd), (ins ' + cls(ops[1]) + ':$rs1), "' + mn + ' $rd, $rs1">;');
        continue;
      }
      if (ops.length === 3 && regs.length === 3) {
        defs.push('def ' + N + ' : RM_R3<' + major + ', ' + funct + ', (outs ' + cls(ops[0]) + ':$rd), (ins ' + cls(ops[1]) + ':$rs1, ' + cls(ops[2]) + ':$rs2), "' + mn + ' $rd, $rs1, $rs2">;');
        continue;
      }
      if (ops.length === 3 && regs.length === 2) {
        defs.push('def ' + N + ' : RM_SHIFTI<' + major + ', ' + funct + ', (outs GPR:$rd), (ins GPR:$rs1, simm12:$shamt), "' + mn + ' $rd, $rs1, $shamt">;');
        continue;
      }
      skipped.push(mn); continue;
    }
    if (fmt === "I") {
      if (mn === "cseli") { defs.push('def CSELI : RM_CSELI<(outs GPR:$rd), (ins GPR:$rs1, imm8:$imm8, CReg:$cr), "cseli $rd, $rs1, $imm8, $cr">;'); continue; }
      if (ops.length === 1 && isReg(ops[0])) {
        defs.push('def ' + N + ' : RM_I1<' + major + ', (outs ' + cls(ops[0]) + ':$rd), (ins), "' + mn + ' $rd">;');
        continue;
      }
      if (ops.some(o => o.includes("("))) {
        defs.push('def ' + N + ' : RM_I<' + major + ', (outs ' + cls(ops[0]) + ':$rd), (ins simm12:$imm12, GPR:$rs1), "' + mn + ' $rd, $' + '{imm12}($' + '{rs1})">;');
        continue;
      }
      if (ops.length === 3 && isReg(ops[1])) {
        defs.push('def ' + N + ' : RM_I<' + major + ', (outs GPR:$rd), (ins GPR:$rs1, simm12:$imm12), "' + mn + ' $rd, $rs1, $imm12">;');
        continue;
      }
      if (ops.length === 3) {
        defs.push('def ' + N + ' : RM_I<' + major + ', (outs GPR:$rd), (ins simm12:$imm12, GPR:$rs1), "' + mn + ' $rd, $imm12, $rs1">;');
        continue;
      }
      skipped.push(mn); continue;
    }
    if (fmt === "U") { defs.push('def ' + N + ' : RM_U<' + major + ', (outs GPR:$rd), (ins uimm19:$imm19), "' + mn + ' $rd, $imm19">;'); continue; }
    if (fmt === "B2") {
      if (mn === "jirl") { defs.push('def JIRL : RM_JIRL<(outs GPR:$rd), (ins GPR:$rs1, off13br:$off13), "jirl $rd, $rs1, $off13">;'); continue; }
      defs.push('def ' + N + ' : RM_B2<' + major + ', (outs), (ins GPR:$rs1, GPR:$rs2, off13br:$off13), "' + mn + ' $rs1, $rs2, $off13">;');
      continue;
    }
    if (fmt === "B1") {
      if (mn === "ret") { defs.push('def RET : RM_RET;'); continue; }
      if (mn === "jr") { defs.push('def JRD : RM_B1<' + major + ', (outs), (ins GPR:$rs, off19br:$off19), "jr $rs, $off19">;'); continue; }
      defs.push('def ' + N + ' : RM_B1<' + major + ', (outs), (ins GPR:$rs, off19br:$off19), "' + mn + ' $rs, $off19">;');
      continue;
    }
    if (fmt === "J") { defs.push('def ' + N + ' : RM_J<' + major + ', (outs), (ins off25br:$off25), "' + mn + ' $off25">;'); continue; }
    if (fmt === "P") { defs.push('def ' + N + ' : RM_P<' + major + ', (outs GPR:$rd), (ins off13p:$imm13, GPR:$rs1), "' + mn + ' $rd, $' + '{imm13}($' + '{rs1})">;'); continue; }
    if (fmt === "BT") { defs.push('def ' + N + ' : RM_BT<' + major + ', (outs), (ins GPR:$rs, simm12:$bitpos, off13br:$off13), "' + mn + ' $rs, $bitpos, $off13">;'); continue; }
    if (fmt === "MZ") { defs.push('def ' + N + ' : RM_MZ<' + major + ', (outs GPR:$rd), (ins uimm19:$imm16, simm12:$sh), "' + mn + ' $rd, $imm16, $sh">;'); continue; }
    skipped.push(mn);
  } catch (e) { skipped.push(mn); }
}

const header = [
"//===- RMInstrInfo.td - RM Instruction Definitions --------*- tablegen -*-===//",
"// 自动生成：不要手改；改生成器 RM-mc/utils/gen-rm-instrs.mjs",
"",
"include \"RMInstrFormats.td\"",
"",
"def simm12 : Operand<i32> { let ParserMatchClass = ImmAsmOperand; let DecoderMethod = \"DecodeSImm<12>\"; }",
"def uimm19 : Operand<i32> { let ParserMatchClass = ImmAsmOperand; let DecoderMethod = \"DecodeUImm<19>\"; }",
"def imm8   : Operand<i32> { let ParserMatchClass = ImmAsmOperand; let DecoderMethod = \"DecodeUImm<8>\"; }",
"def off13br : Operand<i32> { let ParserMatchClass = ImmAsmOperand; let EncoderMethod = \"getImmScale4\"; let DecoderMethod = \"DecodeSImmScaled<13,2>\"; }",
"def off19br : Operand<i32> { let ParserMatchClass = ImmAsmOperand; let EncoderMethod = \"getImmScale4\"; let DecoderMethod = \"DecodeSImmScaled<19,2>\"; }",
"def off25br : Operand<i32> { let ParserMatchClass = ImmAsmOperand; let EncoderMethod = \"getImmScale4\"; let DecoderMethod = \"DecodeSImmScaled<25,2>\"; }",
"def off13p  : Operand<i32> { let ParserMatchClass = ImmAsmOperand; let EncoderMethod = \"getImmScale8\"; }",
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
if (skipped.length) console.log("skipped:", skipped.join(","));
 + '{rs1})">;');
        continue;
      }
      if (ops.some(o => o.includes("("))) {
        defs.push('def ' + N + ' : RM_AMO<' + major + ', ' + funct + ', (outs ' + cls(ops[0]) + ':$rd), (ins ' + cls(ops[1]) + ':$rs2, GPR:$rs1), "' + mn + ' $rd, $rs2, (${rs1})">;');
        continue;
      }
      const regs = ops.filter(isReg);
      if (ops.length === 2 && regs.length === 2) {
        defs.push('def ' + N + ' : RM_R2<' + major + ', ' + funct + ', (outs ' + cls(ops[0]) + ':$rd), (ins ' + cls(ops[1]) + ':$rs1), "' + mn + ' $rd, $rs1">;');
        continue;
      }
      if (ops.length === 3 && regs.length === 3) {
        defs.push('def ' + N + ' : RM_R3<' + major + ', ' + funct + ', (outs ' + cls(ops[0]) + ':$rd), (ins ' + cls(ops[1]) + ':$rs1, ' + cls(ops[2]) + ':$rs2), "' + mn + ' $rd, $rs1, $rs2">;');
        continue;
      }
      if (ops.length === 3 && regs.length === 2) {
        defs.push('def ' + N + ' : RM_SHIFTI<' + major + ', ' + funct + ', (outs GPR:$rd), (ins GPR:$rs1, simm12:$shamt), "' + mn + ' $rd, $rs1, $shamt">;');
        continue;
      }
      skipped.push(mn); continue;
    }
    if (fmt === "I") {
      if (mn === "cseli") { defs.push('def CSELI : RM_CSELI<(outs GPR:$rd), (ins GPR:$rs1, imm8:$imm8, CReg:$cr), "cseli $rd, $rs1, $imm8, $cr">;'); continue; }
      if (ops.length === 1 && isReg(ops[0])) {
        defs.push('def ' + N + ' : RM_I1<' + major + ', (outs ' + cls(ops[0]) + ':$rd), (ins), "' + mn + ' $rd">;');
        continue;
      }
      if (ops.some(o => o.includes("("))) {
        defs.push('def ' + N + ' : RM_I<' + major + ', (outs ' + cls(ops[0]) + ':$rd), (ins simm12:$imm12, GPR:$rs1), "' + mn + ' $rd, $' + '{imm12}($' + '{rs1})">;');
        continue;
      }
      if (ops.length === 3 && isReg(ops[1])) {
        defs.push('def ' + N + ' : RM_I<' + major + ', (outs GPR:$rd), (ins GPR:$rs1, simm12:$imm12), "' + mn + ' $rd, $rs1, $imm12">;');
        continue;
      }
      if (ops.length === 3) {
        defs.push('def ' + N + ' : RM_I<' + major + ', (outs GPR:$rd), (ins simm12:$imm12, GPR:$rs1), "' + mn + ' $rd, $imm12, $rs1">;');
        continue;
      }
      skipped.push(mn); continue;
    }
    if (fmt === "U") { defs.push('def ' + N + ' : RM_U<' + major + ', (outs GPR:$rd), (ins uimm19:$imm19), "' + mn + ' $rd, $imm19">;'); continue; }
    if (fmt === "B2") {
      if (mn === "jirl") { defs.push('def JIRL : RM_JIRL<(outs GPR:$rd), (ins GPR:$rs1, off13br:$off13), "jirl $rd, $rs1, $off13">;'); continue; }
      defs.push('def ' + N + ' : RM_B2<' + major + ', (outs), (ins GPR:$rs1, GPR:$rs2, off13br:$off13), "' + mn + ' $rs1, $rs2, $off13">;');
      continue;
    }
    if (fmt === "B1") {
      if (mn === "ret") { defs.push('def RET : RM_RET;'); continue; }
      if (mn === "jr") { defs.push('def JRD : RM_B1<' + major + ', (outs), (ins GPR:$rs, off19br:$off19), "jr $rs, $off19">;'); continue; }
      defs.push('def ' + N + ' : RM_B1<' + major + ', (outs), (ins GPR:$rs, off19br:$off19), "' + mn + ' $rs, $off19">;');
      continue;
    }
    if (fmt === "J") { defs.push('def ' + N + ' : RM_J<' + major + ', (outs), (ins off25br:$off25), "' + mn + ' $off25">;'); continue; }
    if (fmt === "P") { defs.push('def ' + N + ' : RM_P<' + major + ', (outs GPR:$rd), (ins off13p:$imm13, GPR:$rs1), "' + mn + ' $rd, $' + '{imm13}($' + '{rs1})">;'); continue; }
    if (fmt === "BT") { defs.push('def ' + N + ' : RM_BT<' + major + ', (outs), (ins GPR:$rs, simm12:$bitpos, off13br:$off13), "' + mn + ' $rs, $bitpos, $off13">;'); continue; }
    if (fmt === "MZ") { defs.push('def ' + N + ' : RM_MZ<' + major + ', (outs GPR:$rd), (ins uimm19:$imm16, simm12:$sh), "' + mn + ' $rd, $imm16, $sh">;'); continue; }
    skipped.push(mn);
  } catch (e) { skipped.push(mn); }
}

const header = [
"//===- RMInstrInfo.td - RM Instruction Definitions --------*- tablegen -*-===//",
"// 自动生成：不要手改；改生成器 RM-mc/utils/gen-rm-instrs.mjs",
"",
"include \"RMInstrFormats.td\"",
"",
"def simm12 : Operand<i32> { let ParserMatchClass = ImmAsmOperand; let DecoderMethod = \"DecodeSImm<12>\"; }",
"def uimm19 : Operand<i32> { let ParserMatchClass = ImmAsmOperand; let DecoderMethod = \"DecodeUImm<19>\"; }",
"def imm8   : Operand<i32> { let ParserMatchClass = ImmAsmOperand; let DecoderMethod = \"DecodeUImm<8>\"; }",
"def off13br : Operand<i32> { let ParserMatchClass = ImmAsmOperand; let EncoderMethod = \"getImmScale4\"; let DecoderMethod = \"DecodeSImmScaled<13,2>\"; }",
"def off19br : Operand<i32> { let ParserMatchClass = ImmAsmOperand; let EncoderMethod = \"getImmScale4\"; let DecoderMethod = \"DecodeSImmScaled<19,2>\"; }",
"def off25br : Operand<i32> { let ParserMatchClass = ImmAsmOperand; let EncoderMethod = \"getImmScale4\"; let DecoderMethod = \"DecodeSImmScaled<25,2>\"; }",
"def off13p  : Operand<i32> { let ParserMatchClass = ImmAsmOperand; let EncoderMethod = \"getImmScale8\"; }",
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
if (skipped.length) console.log("skipped:", skipped.join(","));
