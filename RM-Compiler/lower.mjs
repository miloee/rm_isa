#!/usr/bin/env node
// RM 编译器后端：LLVM IR -> RM 汇编 -> (可选) 汇编+执行
// 流水线：IR 解析 -> 条件执行 pass(diamond->select) -> 指令选择 -> 寄存器分配 -> 汇编
import { readFileSync, writeFileSync } from "node:fs";
import { parseIR } from "./ir.mjs";

// ---------------- 寄存器约定 ----------------
const ARG_REGS = ["r21","r22","r23","r24","r25","r26","r27","r28"];
const ALLOC_REGS = [];
for (let i = 29; i <= 43; i++) ALLOC_REGS.push("r" + i);
for (let i = 60; i <= 62; i++) ALLOC_REGS.push("r" + i);
const RET_REG = "r21", SP = "r18", RA = "r16", COND_TMP = "r1";

// ---------------- 条件执行 pass ----------------
// 把 diamond(cond br + 两臂各一条赋值 + phi 汇合) 改成 select
export function ifConvert(fn) {
  let changed = 0;
  const blocks = fn.blocks;
  const byLabel = new Map(blocks.map(b => [b.label, b]));
  for (const b of blocks) {
    for (let i = 0; i < b.instrs.length; i++) {
      const ins = b.instrs[i];
      if (ins.op !== "brcond") continue;
      const thenB = byLabel.get(ins.t), elseB = byLabel.get(ins.f);
      if (!thenB || !elseB) continue;
      // 两臂各恰好一条指令（赋值/算术），且都跳到同一个 merge
      const t = simpleArm(thenB, b.label), e = simpleArm(elseB, b.label);
      if (!t || !e) continue;
      const tTgt = thenB.instrs[0].op === "br" ? thenB.instrs[0].target : null;
      const eTgt = elseB.instrs[0].op === "br" ? elseB.instrs[0].target : null;
      if (!tTgt || tTgt !== eTgt) continue;
      const merge = byLabel.get(tTgt);
      if (!merge) continue;
      // merge 里必须有一条 phi 对应两个臂
      const phi = merge.phis.find(p => p.incoming.length === 2 &&
        p.incoming.some(x => x.block === thenB.label || x.block === b.label) &&
        p.incoming.every(x => x.block === thenB.label || x.block === elseB.label || x.block === b.label));
      if (!phi) continue;
      const tv = phi.incoming.find(x => x.block === thenB.label || (thenB.label === b.label && x.block === b.label));
      // 选择：cond ? thenVal : elseVal
      const thenVal = phi.incoming.find(x => x.block === thenB.label)?.value ?? phi.incoming[0].value;
      const elseVal = phi.incoming.find(x => x.block === elseB.label)?.value ?? phi.incoming[1].value;
      // 把 select 插到 b 块，替换 brcond -> br merge
      b.instrs[i] = { op: "select", c: ins.cond, ty: phi.ty, a: thenVal, b: elseVal, dstPhi: phi.dst || phi };
      // 记录 phi 的新来源
      changed++;
    }
  }
  return changed;
}
function simpleArm(bb, predLabel) {
  const real = bb.instrs.filter(x => x.op !== "br");
  if (real.length !== 1) return null;
  const ins = real[0];
  const allowed = ["add","sub","and","or","xor","shl","lshr","ashr","sdiv","udiv","srem","urem","load","gep","zext","sext","trunc","select"];
  if (!allowed.includes(ins.op)) return null;
  return ins;
}

// ---------------- 降级 IR -> MIR ----------------
export function lowerFunc(fn) {
  const mir = { name: fn.name, blocks: [], vregCount: 0, frame: 0, usesCall: false, params: fn.params.length };
  const vregOf = new Map();   // IR 名 -> vreg
  const vtype = new Map();    // vreg -> 类型
  const newV = (ty) => { const v = "v" + (mir.vregCount++); vtype.set(v, ty); return v; };
  const getV = (name) => {
    if (/^-?\d+$/.test(name)) return "#" + name;   // 立即数
    if (!vregOf.has(name)) vregOf.set(name, newV("?"));
    return vregOf.get(name);
  };
  const blocks = fn.blocks;
  const lab = (l) => ".L" + fn.name + "_" + l;
  const cur = { reg: new Map() };

  // 参数 -> vreg，并在入口复制到分配寄存器
  fn.params.forEach((p, i) => { const v = newV(p.type); vregOf.set(p.name, v); });

  for (const bb of blocks) {
    const b = { label: lab(bb.label), instrs: [] };
    mir.blocks.push(b);
    // phi：入口先不处理，待分配后由前驱边复制
    for (const ins of bb.instrs) {
      if (ins.op === "phi") { if (!vregOf.has(ins.dst)) vregOf.set(ins.dst, newV(ins.ty)); continue; }
      const dst = ins.dst;
      switch (ins.op) {
        case "add": case "sub": case "mul": case "and": case "or": case "xor": case "sdiv": case "udiv": case "srem": case "urem": case "sll": case "srl": case "sra": case "shl": case "lshr": case "ashr": {
          const opMap = { add:"add", sub:"sub", mul:"mul", and:"and", or:"or", xor:"xor",
            sdiv:"div", udiv:"divu", srem:"rem", urem:"remu", sll:"sll", shl:"sll", srl:"srl", lshr:"srl", sra:"sra", ashr:"sra" };
          b.instrs.push({ op: opMap[ins.op], dst: getV(dst), a: getV(ins.a), b: getV(ins.b), ty: ins.ty });
          break;
        }
        case "icmp": {
          const v = getV(dst);
          const neg = ["eq","ne"].includes(ins.cond);
          if (neg) { const x = newV("i1"); b.instrs.push({ op:"xor", dst:x, a:getV(ins.a), b:getV(ins.b), ty:ins.ty });
                     b.instrs.push(ins.cond==="eq" ? {op:"seqz",dst:v,a:x} : {op:"snez",dst:v,a:x}); }
          else {
            const cmp = { slt:"slt", sle:null, sgt:null, sge:null, ult:"sltu", ule:null, ugt:null, uge:null }[ins.cond];
            if (cmp) b.instrs.push({ op: cmp, dst: v, a: getV(ins.a), b: getV(ins.b), ty: ins.ty });
            else {
              // slt/sle/sgt/sge 交换与取反
              const swap = { sgt:1, sge:1, ugt:1, uge:1 }[ins.cond] ? 1 : 0;
              const base = ins.cond.startsWith("u") ? "sltu" : "slt";
              const a = swap ? getV(ins.b) : getV(ins.a), bb2 = swap ? getV(ins.a) : getV(ins.b);
              const t = newV("i1");
              b.instrs.push({ op: base, dst: t, a, b: bb2, ty: ins.ty });
              b.instrs.push({ op: "xori", dst: v, a: t, imm: 1, ty: "i1" });
            }
          }
          break;
        }
        case "select": {
          const c = getV(ins.c); const v = ins.dstPhi ? getV(ins.dstPhi.dst || ins.dstPhi) : getV(dst);
          // 条件搬到 r1，再 csel
          b.instrs.push({ op: "mv", dst: COND_TMP + "#c", a: c });
          b.instrs.push({ op: "csel", dst: v, a: getV(ins.a), b: getV(ins.b), cr: COND_TMP });
          break;
        }
        case "load": {
          b.instrs.push({ op: "load", dst: getV(dst), addr: getV(ins.addr), ty: ins.ty });
          break;
        }
        case "store": {
          b.instrs.push({ op: "store", val: getV(ins.val), addr: getV(ins.addr), ty: ins.ty });
          break;
        }
        case "gep": {
          const v = getV(dst); const idx = getV(ins.idx);
          if (ins.elemSize === 1) b.instrs.push({ op: "add", dst: v, a: getV(ins.base), b: idx, ty: "ptr" });
          else b.instrs.push({ op: "maddu", dst: v, a: idx, imm: ins.elemSize, base: getV(ins.base) });
          break;
        }
        case "zext": case "sext": case "trunc": {
          b.instrs.push({ op: "mv", dst: getV(dst), a: getV(ins.a) });
          break;
        }
        case "ret": {
          if (ins.val) b.instrs.push({ op: "mv", dst: RET_REG + "#ret", a: getV(ins.val) });
          b.instrs.push({ op: "jmp", target: ".L" + fn.name + "_epilogue" });
          break;
        }
        case "br": b.instrs.push({ op: "jmp", target: lab(ins.target) }); break;
        case "brcond": {
          const c = ins.cond;
          // 如果条件来自 icmp，前面已生成 slt/seqz 等，这里直接 bnez
          b.instrs.push({ op: "bnez", a: getV(c), target: lab(ins.t) });
          b.instrs.push({ op: "jmp", target: lab(ins.f) });
          break;
        }
        case "call": {
          mir.usesCall = true;
          b.instrs.push({ op: "call", callee: ins.callee, args: ins.args.map(a => ({ v: getV(a.val), ty: a.type })), dst: dst ? getV(dst) : null });
          break;
        }
        default: console.error("未实现 IR 指令:", ins.op);
      }
    }
  }
  return { mir, vregOf, vtype, lab };
}

export { ARG_REGS, ALLOC_REGS, RET_REG, SP, RA, COND_TMP };
