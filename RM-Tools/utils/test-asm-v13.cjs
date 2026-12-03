#!/usr/bin/env node
// asm.mjs（RM v1.3 汇编器）验收测试
// 1) 逐行汇编 RM-Test-Vectors-v13.csv 的 assembly，与 encoding 逐字比对（300/300）；
// 2) 伪指令/别名：bgt/ble/bgtu/bleu、fne/fgt/fge、j/call/jr/ret、fld/fsw、fmv.*、li/la/nop；
// 3) 标签/符号分支、.LBB 局部标签、数据指令。
// 独立 oracle：utils/isa-v13.cjs 的参考编码器（与 asm.mjs 共用同一数据源，但测试侧直接构造期望字）。
"use strict";
const fs = require("fs");
const path = require("path");
const { pathToFileURL } = require("url");
const { encode: refEncode } = require("./isa-v13.cjs");

const ROOT = path.resolve(__dirname, "..", "..");
const ASM_URL = pathToFileURL(path.join(ROOT, "RM-Tools", "asm.mjs")).href;
const CSV = path.join(ROOT, "RM-Test-Vectors-v13.csv");

const toHex = (w) => "0x" + BigInt.asUintN(32, BigInt(w)).toString(16).padStart(8, "0");
const ref = (asm) => toHex(refEncode(asm));
const refW = (asm) => BigInt(refEncode(asm) >>> 0);

function wordsHex(prog) { return prog.words.map(toHex); }

(async () => {
  const { assemble } = await import(ASM_URL);
  let failures = 0;
  const fail = (title, detail) => { failures++; console.log("FAIL " + title + " :: " + detail); };

  // ---------- 1) 300 条编码向量 ----------
  const lines = fs.readFileSync(CSV, "utf8").trim().split(/\r?\n/).slice(1);
  let pass = 0;
  for (const line of lines) {
    const m = line.match(/^([^,]+),(\d+),(0x[0-9a-fA-F]+),(.*)$/);
    if (!m) { fail("CSV 解析", line); continue; }
    const mn = m[1], enc = m[3].toLowerCase(), src = m[4].replace(/^"|"$/g, "");
    let prog;
    try { prog = assemble(src); }
    catch (e) { fail(mn, src + " -> " + e.message); continue; }
    if (prog.words.length !== 1) { fail(mn, src + " 展开成 " + prog.words.length + " 条指令"); continue; }
    const got = toHex(prog.words[0]);
    if (got !== enc) fail(mn, src + " 得到 " + got + "，期望 " + enc);
    else pass++;
  }
  console.log("== 编码向量 ==");
  console.log(pass + "/" + lines.length + " pass" + (pass === lines.length ? "" : "  <-- MISMATCH"));

  // ---------- 2) 伪指令 / 别名 ----------
  const pseudo = [];
  const addP = (title, src, expectedWords) => pseudo.push({ title, src, expectedWords });
  // 分支交换
  addP("bgt -> blt(交换)", "bgt r8, r9, +16", [refW("blt r9, r8, +16")]);
  addP("ble -> bge(交换)", "ble r8, r9, +16", [refW("bge r9, r8, +16")]);
  addP("bgtu -> bltu(交换)", "bgtu r8, r9, +16", [refW("bltu r9, r8, +16")]);
  addP("bleu -> bgeu(交换)", "bleu r8, r9, +16", [refW("bgeu r9, r8, +16")]);
  // FP 比较取反/交换
  addP("fgt.s -> flt.s(交换)", "fgt.s r8, f9, f10", [refW("flt.s r8, r10, r9")]);
  addP("fge.d -> fle.d(交换)", "fge.d r8, f9, f10", [refW("fle.d r8, r10, r9")]);
  addP("fne.d -> feq.d + xori", "fne.d r8, f9, f10", [refW("feq.d r8, r9, r10"), refW("xori r8, r8, 1")]);
  addP("fne.h -> feq.h + xori", "fne.h r4, f5, f6", [refW("feq.h r4, r5, r6"), refW("xori r4, r4, 1")]);
  // 跳转伪指令
  addP("j off -> jal r0", "j +16", [refW("jal r0, +16")]);
  addP("call off -> jal ra", "call +16", [refW("jal r16, +16")]);
  addP("b off -> jal r0", "b +8", [refW("jal r0, +8")]);
  addP("bl off -> jal ra", "bl +8", [refW("jal r16, +8")]);
  addP("jr rs -> jalr r0,rs,0", "jr r9", [refW("jalr r0, r9, 0")]);
  addP("ret -> jalr r0,ra,0", "ret", [refW("jalr r0, r16, 0")]);
  addP("nop -> addi r0,r0,0", "nop", [refW("addi r0, r0, 0")]);
  // FP 访存别名 -> 整数访存
  addP("fld -> ld", "fld f1, 8(r2)", [refW("ld r1, 8(r2)")]);
  addP("fsd -> sd", "fsd f1, 8(r2)", [refW("sd r1, 8(r2)")]);
  addP("flw -> lw", "flw f3, -16(r4)", [refW("lw r3, -16(r4)")]);
  addP("fsw -> sw", "fsw f3, -16(r4)", [refW("sw r3, -16(r4)")]);
  addP("flh -> lh", "flh f5, 4(r6)", [refW("lh r5, 4(r6)")]);
  addP("fsh -> sh", "fsh f5, 4(r6)", [refW("sh r5, 4(r6)")]);
  addP("flb8 -> lb", "flb8 f7, 1(r8)", [refW("lb r7, 1(r8)")]);
  addP("fsb8 -> sb", "fsb8 f7, 1(r8)", [refW("sb r7, 1(r8)")]);
  // fmv.* -> mv（统一寄存器文件，位模式搬运即 move）
  addP("fmv.x.d -> mv", "fmv.x.d r1, f2", [refW("mv r1, r2")]);
  addP("fmv.d.x -> mv", "fmv.d.x f1, r2", [refW("mv r1, r2")]);
  addP("fmv.x.w -> mv", "fmv.x.w r3, f4", [refW("mv r3, r4")]);
  addP("fmv.w.x -> mv", "fmv.w.x f3, r4", [refW("mv r3, r4")]);
  // li 物化
  addP("li 小立即数", "li r8, 5", [refW("lu12i r8, 0"), refW("addi r8, r8, 5")]);
  addP("li 负小立即数", "li r8, -1024", [refW("lu12i r8, 0"), refW("addi r8, r8, -1024")]);
  addP("li 两段", "li r8, 0x10000", [refW("lu12i r8, 16")]);
  addP("li 两段(0x1005)", "li r8, 0x1005", [refW("lu12i r8, 1"), refW("addi r8, r8, 5")]);
  // 寄存器别名
  addP("ABI 寄存器 a0/ra", "add a0, a1, ra", [refW("add r21, r22, r16")]);

  console.log("== 伪指令/别名 ==");
  let ppass = 0;
  for (const t of pseudo) {
    let prog;
    try { prog = assemble(t.src); }
    catch (e) { fail(t.title, t.src + " -> " + e.message); continue; }
    const got = wordsHex(prog);
    const exp = t.expectedWords.map(toHex);
    if (got.length === exp.length && got.every((g, i) => g === exp[i])) ppass++;
    else fail(t.title, t.src + " 得到 [" + got.join(", ") + "]，期望 [" + exp.join(", ") + "]");
  }
  console.log(ppass + "/" + pseudo.length + " pass");

  // ---------- 3) 标签 / 符号分支 / .LBB / 数据 ----------
  console.log("== 标签/符号 ==");
  const labelTests = [];
  // 前向标签：beq 在 0，target 在 8 => +8
  labelTests.push({
    title: "前向标签分支",
    src: [".text", "_start:", "  beq r8, r9, target", "  addi r0, r0, 0", "target:", "  addi r8, r8, 1"].join("\n"),
    check: (p) => toHex(p.words[0]) === ref("beq r8, r9, +8"),
  });
  // 后向标签分支
  labelTests.push({
    title: "后向标签分支",
    src: [".text", "loop:", "  addi r8, r8, 1", "  bne r8, r9, loop"].join("\n"),
    check: (p) => toHex(p.words[1]) === ref("bne r8, r9, -4"),
  });
  // .LBB 局部标签 + jal 符号
  labelTests.push({
    title: ".LBB 局部标签 + jal",
    src: [".text", "f:", "  bne r8, r9, .LBB0_1", "  jal r0, .LBB0_1", ".LBB0_1:", "  ret"].join("\n"),
    check: (p) => toHex(p.words[0]) === ref("bne r8, r9, +8") && toHex(p.words[1]) === ref("jal r0, +4") &&
      toHex(p.words[2]) === ref("jalr r0, r16, 0"),
  });
  // 符号 + 常量偏移
  labelTests.push({
    title: "符号+常量偏移",
    src: [".text", "_start:", "  beq r8, r9, target+4", "  addi r0, r0, 0", "target:", "  nop", "  nop"].join("\n"),
    check: (p) => toHex(p.words[0]) === ref("beq r8, r9, +12"),
  });
  // la 符号 -> DATA_BASE；.word/.quad/.asciz 数据镜像
  labelTests.push({
    title: "la 符号 + 数据镜像",
    src: [".text", "_start:", "  la r8, msg", "  ecall", ".data", "msg:", "  .word 0x11223344", "  .asciz \"hi\"", "q:", "  .quad 0"].join("\n"),
    check: (p, asmMod) => {
      const dataBase = 0x10000;
      const okLa = toHex(p.words[0]) === ref("lu12i r8, 16") && toHex(p.words[1]) === ref("ecall");
      const okSym = p.symbols.msg === dataBase && p.symbols.q === dataBase + 4 + 3;
      const okData = p.image[dataBase] === 0x44 && p.image[dataBase + 1] === 0x33 &&
        p.image[dataBase + 2] === 0x22 && p.image[dataBase + 3] === 0x11 &&
        p.image[dataBase + 4] === "h".charCodeAt(0) && p.image[dataBase + 5] === "i".charCodeAt(0) &&
        p.image[dataBase + 6] === 0;
      return okLa && okSym && okData;
    },
  });
  // 数字偏移与标签偏移等价
  labelTests.push({
    title: "数字偏移 == 标签偏移",
    src: [".text", "_start:", "  beq r8, r9, +8", "  addi r0, r0, 0", "target:", "  ret"].join("\n"),
    check: (p) => toHex(p.words[0]) === toHex(assemble(".text\nx:\n  beq r8, r9, target\ny:\n  addi r0,r0,0\ntarget:\n  ret\n").words[0]),
  });

  let lpass = 0;
  for (const t of labelTests) {
    try {
      const prog = assemble(t.src);
      if (t.check(prog)) lpass++;
      else fail(t.title, "编码/符号/数据不符: words=[" + wordsHex(prog).join(", ") + "] symbols=" + JSON.stringify(prog.symbols));
    } catch (e) { fail(t.title, e.message); }
  }
  console.log(lpass + "/" + labelTests.length + " pass");

  const total = lines.length + pseudo.length + labelTests.length;
  const okTotal = pass + ppass + lpass;
  console.log("== 汇总 ==");
  console.log("编码 " + pass + "/" + lines.length + "，伪指令 " + ppass + "/" + pseudo.length +
    "，标签/数据 " + lpass + "/" + labelTests.length + "，合计 " + okTotal + "/" + total + " pass");
  if (failures) { console.log("失败项: " + failures); process.exitCode = 1; }
})().catch((e) => { console.error(e); process.exitCode = 1; });
