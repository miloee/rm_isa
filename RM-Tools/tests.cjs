// RM 标量原型回归测试（8 项）：node tests.cjs
const { assemble, run } = require("./iss.cjs");
const R = [
  ["factorial(10)", "lu12i r22, 0\naddi  r20, r22, 10\naddi  r21, r22, 1\nloop:\nbeqz  r20, done\nmul   r21, r21, r20\naddi  r20, r20, -1\nb     loop\ndone:\nsd    r21, 0(r22)\necall", [[0, 3628800n]]],
  ["csel/cmov min/max/abs", "lu12i r22, 0\naddi  r20, r22, 7\naddi  r21, r22, 3\nslt   c0, r20, r21\ncsel  r23, r20, r21, c0\nsd    r23, 8(r22)\nslt   c1, r21, r20\nmv    r24, r21\ncmov  r24, r20, c1\nsd    r24, 16(r22)\naddi  r25, r22, -5\nslt   c2, r25, r22\nneg   r26, r25\ncsel  r27, r26, r25, c2\nsd    r27, 24(r22)\necall", [[8,3n],[16,7n],[24,5n]]],
  ["call/return bl/jr", "lu12i r22, 0\naddi  r20, r22, 5\nbl    add10\nb     after\nadd10:\naddi  r20, r20, 10\njr    r16, 0\nafter:\nsd    r20, 32(r22)\necall", [[32,15n]]],
  ["strlen lbu/beqz", "lu12i r22, 0\naddi  r11, r22, 0x100\nmovz  r5, 0x68, lsl0\nsb    r5, 0(r11)\nmovz  r5, 0x65, lsl0\nsb    r5, 1(r11)\nmovz  r5, 0x6c, lsl0\nsb    r5, 2(r11)\nmovz  r5, 0x6c, lsl0\nsb    r5, 3(r11)\nmovz  r5, 0x6f, lsl0\nsb    r5, 4(r11)\nlu12i r12, 0\nloop2:\nadd   r14, r11, r12\nlbu   r15, 0(r14)\nbeqz  r15, end2\naddi  r12, r12, 1\nb     loop2\nend2:\nsd    r12, 40(r22)\necall", [[40,5n]]],
  ["原子加 amoadd.d", "lu12i r22, 0\naddi  r20, r22, 0\naddi  r21, r22, 5\namoadd.d r23, r21, (r20)\nsd    r23, 8(r22)\nld    r24, 0(r22)\nsd    r24, 16(r22)\necall", [[8,0n],[16,5n]]],
  ["CAS 加锁 cas.d", "lu12i r22, 0\naddi  r20, r22, 0x40\nlu12i r28, 0\nsd    r28, 0(r20)\nlu12i r25, 0\naddi  r26, r22, 1\ncas.d r25, r26, (r20)\nsd    r25, 8(r22)\nld    r27, 0(r20)\nsd    r27, 16(r22)\necall", [[8,0n],[16,1n]]],
  ["成对保存 stp/ldp", "lu12i r22, 0\naddi  r20, r22, 0x200\naddi  r24, r22, 0x11\naddi  r25, r22, 0x22\nstp   r24, -16(r20)\nlu12i r26, 0\nlu12i r27, 0\nldp   r26, -16(r20)\nsd    r26, 0(r22)\nsd    r27, 8(r22)\necall", [[0,0x11n],[8,0x22n]]],
];
let pass = 0, total = 0;
for (const [name, src, checks] of R) {
  total++;
  const { words } = assemble(src);
  const res = run(words);
  let ok = true;
  for (const [off, exp] of checks) if (res.dv.getBigUint64(off, true) !== exp) ok = false;
  if (ok) { pass++; console.log("PASS " + name + " (" + words.length + " 条指令, " + res.steps + " 步)"); }
  else console.log("FAIL " + name);
}
// 浮点标量
{
  total++;
  const src = "lu12i r22, 0\naddi  r9, r22, 3\nfcvt.d.w f1, r9\naddi  r9, r22, 2\nfcvt.d.w f2, r9\nfadd.d f3, f1, f2\nfmul.d f4, f1, f2\nfcvt.w.d r21, f3\nsd    r21, 0(r22)\nfcvt.w.d r21, f4\nsd    r21, 8(r22)\nfeq.d r23, f1, f2\nsd    r23, 16(r22)\nfeq.d r23, f1, f1\nsd    r23, 24(r22)\nflt.d r23, f1, f2\nsd    r23, 32(r22)\nflt.d r23, f2, f1\nsd    r23, 40(r22)\nfmv.x.d r24, f3\nsd    r24, 48(r22)\necall";
  const res = run(assemble(src).words, 10000);
  const dv = res.dv;
  const ok = dv.getBigUint64(0,true)===5n && dv.getBigUint64(8,true)===6n && dv.getBigUint64(16,true)===0n &&
             dv.getBigUint64(24,true)===1n && dv.getBigUint64(32,true)===0n && dv.getBigUint64(40,true)===1n &&
             dv.getBigUint64(48,true)===0x4014000000000000n;
  if (ok) { pass++; console.log("PASS 浮点 fadd/fmul/fcvt/比较/fmv (" + res.steps + " 步)"); }
  else console.log("FAIL 浮点 fadd/fmul/fcvt/比较/fmv");
}

// 两寄存器分支（回归 B2 译码）
{
  total++;
  const src = "lu12i r22, 0\naddi  r20, r22, 0\naddi  r21, r22, 10\nloop:\naddi  r20, r20, 1\nbne   r20, r21, loop\nsd    r20, 0(r22)\necall";
  const res = run(assemble(src).words, 1000);
  if (res.dv.getBigUint64(0,true) === 10n) { pass++; console.log("PASS 两寄存器分支 bne 循环 (" + res.steps + " 步)"); }
  else console.log("FAIL 两寄存器分支 bne 循环");
}

// cseli 与专用返回
{
  total++;
  const src = "lu12i r22, 0\naddi  r20, r22, 7\naddi  r21, r22, 3\nslt   c1, r21, r20\ncseli r25, r20, 5, c1\nsd    r25, 16(r22)\nslt   c0, r20, r21\ncseli r26, r20, 5, c0\nsd    r26, 24(r22)\nbl    subr\nsd    r27, 32(r22)\necall\nsubr:\naddi  r27, r22, 42\nret";
  const res = run(assemble(src).words, 1000);
  const dv = res.dv;
  const ok = dv.getBigUint64(16,true)===7n && dv.getBigUint64(24,true)===5n && dv.getBigUint64(32,true)===42n;
  if (ok) { pass++; console.log("PASS cseli/ret (" + res.steps + " 步)"); }
  else console.log("FAIL cseli/ret");
}
console.log("结果: " + pass + "/" + total + " 通过");
process.exit(pass === total ? 0 : 1);
