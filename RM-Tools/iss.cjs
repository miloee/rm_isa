
// RM 最小汇编器 + 模拟器（原型）
const MASK = (1n << 64n) - 1n;
const sx = (v, bits) => { const s = 1n << BigInt(bits - 1); const m = (1n << BigInt(bits)) - 1n; v &= m; return (v & s) ? v - (1n << BigInt(bits)) : v; };
const u64 = (v) => v & MASK;

// 格式 -> (major, funct, 操作数) -> word
function encR(m, f, o) { return (BigInt(m) | (BigInt(f) << 7n) | (BigInt(o.rs2) << 14n) | (BigInt(o.rs1) << 20n) | (BigInt(o.rd) << 26n)); }
function encI(m, f, o) { return (BigInt(m) | (BigInt(f) << 7n) | (BigInt(o.imm & 0xfff) << 8n) | (BigInt(o.rs1) << 20n) | (BigInt(o.rd) << 26n)); }
function encU(m, o) { return (BigInt(m) | (BigInt(o.imm19 & 0x7ffff) << 7n) | (BigInt(o.rd) << 26n)); }
function encMZ(m, f, o) { return (BigInt(m) | (BigInt(f) << 7n) | (BigInt(o.sh) << 8n) | (BigInt(o.imm16) << 10n) | (BigInt(o.rd) << 26n)); }
function encB2(m, o) { return (BigInt(m) | (BigInt(o.off13 & 0x1fff) << 7n) | (BigInt(o.rs2) << 20n) | (BigInt(o.rs1) << 26n)); }
function encB1(m, o) { return (BigInt(m) | (BigInt(o.off19 & 0x7ffff) << 7n) | (BigInt(o.rs) << 26n)); }
function encJ(m, o) { return (BigInt(m) | (BigInt(o.off25 & 0x1ffffff) << 7n)); }

function encBT(m, o) { return (BigInt(m) | (BigInt(o.off13 & 0x1fff) << 7n) | (BigInt(o.bit) << 20n) | (BigInt(o.rs) << 26n)); }
function encP(m, o) { return (BigInt(m) | (BigInt(o.imm13 & 0x1fff) << 7n) | (BigInt(o.base) << 20n) | (BigInt(o.rd) << 26n)); }
// 指令表：mnemonic -> {fmt, major, funct, ops:[...]}
const ISA = JSON.parse(require("fs").readFileSync(__dirname + "/isa_table.json", "utf8"));
const T = {
  add:{f:"R",m:0x00,fn:0x00}, sub:{f:"R",m:0x00,fn:0x01}, and:{f:"R",m:0x00,fn:0x02}, or:{f:"R",m:0x00,fn:0x03},
  xor:{f:"R",m:0x00,fn:0x04}, sll:{f:"R",m:0x00,fn:0x06}, srl:{f:"R",m:0x00,fn:0x07}, sra:{f:"R",m:0x00,fn:0x08},
  slt:{f:"R",m:0x00,fn:0x09}, sltu:{f:"R",m:0x00,fn:0x0A}, mul:{f:"R",m:0x00,fn:0x0B}, div:{f:"R",m:0x00,fn:0x0F},
  rem:{f:"R",m:0x00,fn:0x11},
  clz:{f:"R",m:0x01,fn:0x00}, ctz:{f:"R",m:0x01,fn:0x01}, cpop:{f:"R",m:0x01,fn:0x02},
  mv:{f:"R",m:0x02,fn:0x00}, neg:{f:"R",m:0x02,fn:0x01}, not:{f:"R",m:0x02,fn:0x02}, seqz:{f:"R",m:0x02,fn:0x05}, snez:{f:"R",m:0x02,fn:0x06},
  addi:{f:"I",m:0x2E}, andi:{f:"I",m:0x2F}, ori:{f:"I",m:0x30}, xori:{f:"I",m:0x31}, slti:{f:"I",m:0x32}, sltiu:{f:"I",m:0x33},
  lb:{f:"I",m:0x35}, lbu:{f:"I",m:0x36}, lh:{f:"I",m:0x37}, lhu:{f:"I",m:0x38}, lw:{f:"I",m:0x39}, lwu:{f:"I",m:0x3A}, ld:{f:"I",m:0x3B},
  sb:{f:"I",m:0x3C}, sh:{f:"I",m:0x3D}, sw:{f:"I",m:0x3E}, sd:{f:"I",m:0x3F},
  beq:{f:"B2",m:0x58}, bne:{f:"B2",m:0x59}, blt:{f:"B2",m:0x5A}, bge:{f:"B2",m:0x5B}, bltu:{f:"B2",m:0x5C}, bgeu:{f:"B2",m:0x5D},
  beqz:{f:"B1",m:0x62}, bnez:{f:"B1",m:0x63}, b:{f:"J",m:0x68}, bl:{f:"J",m:0x69}, jirl:{f:"B2",m:0x6A}, jr:{f:"B1",m:0x6B},
  lu12i:{f:"U",m:0x6E}, auipc:{f:"U",m:0x6F}, movz:{f:"MZ",m:0x70,fn:0}, movk:{f:"MZ",m:0x71,fn:0},
};
// 伪指令展开：csel rd,rs1,rs2,cN
const ABI = {ra:16, fp:17, sp:18, gp:19, tp:20};
for (let i=0;i<8;i++) ABI["a"+i] = 21+i;
for (let i=0;i<15;i++) ABI["t"+i] = 29+i;
for (let i=0;i<16;i++) ABI["s"+i] = 44+i;
ABI["t15"]=60; ABI["t16"]=61; ABI["t17"]=62;
function parseReg(s){ if (ABI[s] !== undefined) return ABI[s]; return parseInt(s.replace(/^[rcf]/,""),10); }
function assemble(src) {
  const lines = src.split("\n").map(l=>l.replace(/\/\/.*/,"").trim()).filter(l=>l);
  // 第一遍：标签地址
  const labels = {}; let pc = 0;
  for (const l of lines) {
    const lm = l.match(/^([A-Za-z_.][\w.$]*):(.*)$/);
    if (lm) { labels[lm[1]] = pc; if (!lm[2].trim()) continue; }
    pc += 4;
  }
  // 第二遍：编码
  const words = []; pc = 0; const out = [];
  for (let i=0;i<lines.length;i++) {
    const l = lines[i];
    const lm = l.match(/^([A-Za-z_.][\w.$]*):(.*)$/);
    const body = lm ? lm[2].trim() : l;
    if (!body) continue;
    const parts = body.split(/\s+/);
    const mn = parts[0];
    const ops = (body.slice(mn.length).trim()).split(",").map(s=>s.trim()).filter(s=>s!=="");
    let w;
    if (mn === "csel" || mn === "cmov") {
      const cr = parseInt(((mn==="cmov")?ops[2]:ops[3]).replace(/^c/,""),10);
      const inv = ops[4] === "inv" ? 1 : 0;
      const fn = (cr<<3)|(inv<<2)|(mn==="cmov"?1:0);
      w = encR(0x03, fn, {rd:parseReg(ops[0]), rs1:parseReg(ops[1]), rs2: mn==="cmov"?0:parseReg(ops[2])});
    } else if (mn.startsWith("csrr")) {
      w = encI(ISA[mn].major, 0, {rd:parseReg(ops[0]), rs1:parseReg(ops[2]), imm:parseInt(ops[1],0)});
    } else if (mn === "tbz" || mn === "tbnz") {
      const tgt = ops[2]; const off = ((labels[tgt]!==undefined?labels[tgt]:parseInt(tgt,0)) - pc) >> 2;
      w = encBT(ISA[mn].major, {rs:parseReg(ops[0]), bit:parseInt(ops[1],0), off13:off});
    } else if (mn.startsWith("famo")) {
      const [opn, wd] = mn.split(".");
      const op = (opn === "famoadd") ? 9 : 10;
      const wv = (wd === "d") ? 1 : 0;
      const addr = parseReg(ops[2].match(/\((r\d+)\)/)[1]);
      w = encR(0x07, (op<<1)|wv, {rd:parseReg(ops[0]), rs1:addr, rs2:parseReg(ops[1])});
    } else if (mn.startsWith("amo")) {
      const [opn, wd] = mn.split(".");
      const opmap = { amoadd:0, amoswap:1, amoand:2, amoor:3, amoxor:4, amomin:5, amomax:6, amominu:7, amomaxu:8 };
      const isFp = ops[0].startsWith("f");
      const op = isFp ? (opn === "amoadd" ? 9 : 10) : opmap[opn];
      const wv = isFp ? (wd === "d" ? 1 : 0) : (wd === "w" ? 1 : 0);
      const addr = parseReg(ops[2].match(/\((r\d+)\)/)[1]);
      w = encR(0x07, (op<<1)|wv, {rd:parseReg(ops[0]), rs1:addr, rs2:parseReg(ops[1])});
    } else if (mn.startsWith("cas.")) {
      const wd = mn.split(".")[1]; const wv = wd === "w" ? 1 : 0;
      const addr = parseReg(ops[2].match(/\((r\d+)\)/)[1]);
      w = encR(0x08, wv<<4, {rd:parseReg(ops[0]), rs1:addr, rs2:parseReg(ops[1])});
    } else if (mn === "ldp" || mn === "stp") {
      const m2 = ops[1].match(/^(-?\d+)\((\w+)\)$/);
      const imm = parseInt(m2[1],10), base = parseReg(m2[2]);
      w = encP(mn==="ldp"?0x09:0x0A, {rd:parseReg(ops[0]), base, imm13: imm >> 3});
    } else if (mn === "cseli") {
      const cr = parseInt(ops[3].replace(/^c/,""),10);
      const imm8 = parseInt(ops[2],0) & 0xff;
      w = encI(0x52, 0, {rd:parseReg(ops[0]), rs1:parseReg(ops[1]), imm:(cr<<8)|imm8});
    } else if (mn === "ret") {
      w = encB1(0x72, {rs:16, off19:0});
    } else if (mn === "ecall") { w = encR(0x04, 0, {rd:0,rs1:0,rs2:0}); }
    else if (mn === "fence") { w = encR(0x04, 3, {rd:0,rs1:0,rs2:0}); }
    else {
      let t = T[mn];
      if (!t && ISA[mn]) { const e = ISA[mn]; t = { f: e.fmt, m: e.major, fn: e.funct === null ? 0 : e.funct }; }
      if (!t) throw new Error("unknown mnemonic "+mn);
      if (t.f === "R") {
        const rdv = ops[0] ? parseReg(ops[0]) : 0, rs1v = ops[1] ? parseReg(ops[1]) : 0;
        let rs2v = 0;
        if (ops[2] !== undefined) rs2v = /^-?[0-9]/.test(ops[2]) ? parseInt(ops[2], 0) : parseReg(ops[2]);
        w = encR(t.m, t.fn, {rd: rdv, rs1: rs1v, rs2: rs2v});
      }
      else if (t.f === "I") {
        let rd, rs1, imm;
        if (ops.length === 2) {
          const m2 = ops[1].match(/^(-?(?:0x[0-9a-fA-F]+|\d+))\((\w+)\)$/);
          if (!m2) throw new Error("bad mem operand: " + body);
          rd = parseReg(ops[0]); rs1 = parseReg(m2[2]); imm = parseInt(m2[1], 0);
        } else if (ops.length === 1) {
          rd = parseReg(ops[0]); rs1 = 0; imm = 0;
        } else {
          rd = parseReg(ops[0]); rs1 = parseReg(ops[1]); imm = parseInt(ops[2].replace("#",""), 0);
        }
        w = encI(t.m, 0, {rd, rs1, imm});
      }
      else if (t.f === "U") w = encU(t.m, {rd:parseReg(ops[0]), imm19:parseInt(ops[1],0)});
      else if (t.f === "MZ") w = encMZ(t.m, t.fn, {rd:parseReg(ops[0]), imm16:parseInt(ops[1],0), sh:parseInt((ops[2]||"lsl0").replace(/\D/g,""),10)/16});
      else if (t.f === "B2") {
        const tgt = ops[2]; const off = ((labels[tgt]!==undefined?labels[tgt]:parseInt(tgt,0)) - pc) >> 2;
        w = encB2(t.m, {rs1:parseReg(ops[0]), rs2:parseReg(ops[1]), off13:off});
      }
      else if (t.f === "B1") {
        let off;
        if (mn === "jr") off = parseInt(ops[1],0) >> 2;
        else { const tgt = ops[1]; off = ((labels[tgt]!==undefined?labels[tgt]:parseInt(tgt,0)) - pc) >> 2; }
        w = encB1(t.m, {rs:parseReg(ops[0]), off19:off});
      }
      else if (t.f === "J") {
        const tgt = ops[0]; const off = ((labels[tgt]!==undefined?labels[tgt]:parseInt(tgt,0)) - pc) >> 2;
        w = encJ(t.m, {off25:off});
      }
    }
    out.push({pc, word:w, src:body});
    words.push(w); pc += 4;
  }
  return { words, labels, listing: out };
}
// ---------------- 模拟器 ----------------
function run(words, maxSteps=100000, trace=false, initRegs=null, initMem=null, initImage=null, watchAddrs=null) {
  const MEM_SIZE = 0x100000;
  const r = new Array(64).fill(0n), mem = new Uint8Array(MEM_SIZE);
  if (initRegs) for (let i=0;i<64;i++) if (initRegs[i] !== undefined) r[i] = BigInt(initRegs[i]);
  if (initMem) for (const [addr, bytes] of Object.entries(initMem)) for (let i=0;i<bytes.length;i++) mem[Number(addr)+i] = bytes[i];
  if (initImage) mem.set(initImage);
  // 统一寄存器文件：FP 是 r[] 的位视图（fN 是 rN 的别名）
  const fbuf = new DataView(new ArrayBuffer(8));
  const fget64 = (i) => { fbuf.setBigUint64(0, u64(r[i]), true); return fbuf.getFloat64(0, true); };
  const fset64 = (i, v) => { fbuf.setFloat64(0, v, true); r[i] = fbuf.getBigUint64(0, true); };
  const fget32 = (i) => { fbuf.setUint32(0, Number(u64(r[i]) & 0xffffffffn), true); return fbuf.getFloat32(0, true); };
  const fset32 = (i, v) => { fbuf.setFloat32(0, v, true); r[i] = BigInt(fbuf.getUint32(0, true)); };
  const csr = { 0x300: 0n, 0x305: 0n, 0x341: 0n, 0x342: 0n };  // mstatus, mtvec, mepc, mcause
  const dv = new DataView(mem.buffer);
  let pc = 0, steps = 0, halt = false;
  const g = (i) => r[i], s = (i,v) => { r[i] = u64(v); };
  const rd64 = (a) => dv.getBigUint64(a, true), wr64 = (a,v) => dv.setBigUint64(a, u64(v), true);
  const __hist = new Map();
  while (!halt && steps < maxSteps) {
    if (globalThis.__WATCHPC && [280,300,692,1528].includes(pc)) console.log("WATCH pc=0x"+pc.toString(16)+" r21=0x"+r[21].toString(16)+" r22=0x"+r[22].toString(16)+" sp=0x"+r[18].toString(16));
    if (globalThis.__PROFILE) { const k = pc; __hist.set(k, (__hist.get(k)||0)+1); }
    if (trace && [0x0,0x4,0x8,0xc,0x10,0x14].includes(pc)) console.log("KEY pc="+pc.toString(16)+" ra="+r[16]+" sp="+r[18]+" step="+steps);
    steps++;
    const w = Number(words[pc>>2]); if (w === undefined) throw new Error("pc out of range: "+pc);
    if (trace && (steps<40 || steps > maxSteps-60)) console.log('pc='+pc.toString(16), 'w=0x'+(w>>>0).toString(16), 'r10='+r[10], 'r21='+r[21], 'r29='+r[29], 'r30='+r[30], 'r31='+r[31]);
    const major = w & 0x7f, funct = (w>>>7)&0x7f, rs2=(w>>>14)&0x3f, rs1=(w>>>20)&0x3f, rd=(w>>>26)&0x3f;
    if (watchAddrs) { const cur = pc - 4; if (watchAddrs.includes(cur)) globalThis.__watch = (globalThis.__watch||[]).concat([cur]); }
    pc += 4;
    switch (major) {
      case 0x00: {
        const a=g(rs1), b=g(rs2); let v;
        const sa=sx(a,64), sb=sx(b,64);
        switch(funct){
          case 0x00: v=a+b; break;
          case 0x01: v=a-b; break;
          case 0x02: v=a&b; break;
          case 0x03: v=a|b; break;
          case 0x04: v=a^b; break;
          case 0x05: v=~(a|b); break;
          case 0x06: v=a<<(b&63n); break;
          case 0x07: v=a>>(b&63n); break;
          case 0x08: v=sa>>(b&63n); break;
          case 0x09: v=(sa<sb)?1n:0n; break;
          case 0x0A: v=(a<b)?1n:0n; break;
          case 0x0B: v=a*b; break;
          case 0x0C: v=((sa*sb)>>64n)&MASK; break;
          case 0x0D: v=((a*b)>>64n)&MASK; break;
          case 0x0E: v=((sa*b)>>64n)&MASK; break;
          case 0x0F: v = b===0n ? MASK : sx(sa/sb,64); break;
          case 0x10: v = b===0n ? MASK : (a/b); break;
          case 0x11: v = b===0n ? a : sx(sa%sb,64); break;
          case 0x12: v = b===0n ? a : (a%b); break;
          case 0x13: v=sx((a+b)&0xffffffffn,32); break;
          case 0x14: v=sx((a-b)&0xffffffffn,32); break;
          case 0x15: v=sx((a<<(b&31n))&0xffffffffn,32); break;
          case 0x16: v=sx((a&0xffffffffn)>>(b&31n),32); break;
          case 0x17: v=sx(sx(a,32)>>(b&31n),32); break;
          case 0x18: v=sx((a*b)&0xffffffffn,32); break;
          case 0x19: v = (b&0xffffffffn)===0n ? MASK : sx(sx(a,32)/sx(b,32),32); break;
          case 0x1A: v = (b&0xffffffffn)===0n ? MASK : ((a&0xffffffffn)/(b&0xffffffffn)); break;
          case 0x1B: v = (b&0xffffffffn)===0n ? sx(a,32) : sx(sx(a,32)%sx(b,32),32); break;
          case 0x1C: v = (b&0xffffffffn)===0n ? (a&0xffffffffn) : ((a&0xffffffffn)%(b&0xffffffffn)); break;
          case 0x1D: v=sx((a<<BigInt((w>>>14)&0x3f))&0xffffffffn,32); break;
          case 0x1E: v=(a&0xffffffffn)>>BigInt((w>>>14)&0x3f); break;
          case 0x1F: v=sx(sx(a,32)>>BigInt((w>>>14)&0x3f),32); break;
          default: throw new Error("ALU funct "+funct);
        }
        s(rd,v); break;
      }
      case 0x01: {
        const a=g(rs1), b=g(rs2), sa=sx(a,64), sb=sx(b,64); let v;
        const bswap = (x) => { let r=0n; for(let i=0;i<8;i++){ r=(r<<8n)|(x&0xffn); x>>=8n; } return r; };
        switch(funct){
          case 0x00: { let k=0n; for(let i=63n;i>=0n;i--){ if((a>>i)&1n) break; k++; } v=k; break; }
          case 0x01: { let k=0n; while(k<64n && !((a>>k)&1n)) k++; v=k; break; }
          case 0x02: { let k=0n,x=a; while(x){k+=x&1n;x>>=1n;} v=k; break; }
          case 0x03: v=bswap(a); break;
          case 0x04: { let x=a,r=0n; for(let i=0;i<4;i++){ r=(r<<16n)|(x&0xffffn); x>>=16n; } v=r; break; }
          case 0x05: { const s=b&63n; v=(a<<s)|(a>>(64n-s)); break; }
          case 0x06: { const s=b&63n; v=(a>>s)|(a<<(64n-s)); break; }
          case 0x07: v=a&~b; break;
          case 0x08: v=a|~b; break;
          case 0x09: v=~(a^b); break;
          case 0x0A: v=(sa<sb)?a:b; break;
          case 0x0B: v=(sa>sb)?a:b; break;
          case 0x0C: v=(a<b)?a:b; break;
          case 0x0D: v=(a>b)?a:b; break;
          case 0x0E: v=sx(a&0xffn,8); break;
          case 0x0F: v=sx(a&0xffffn,16); break;
          case 0x10: v=a&0xffn; break;
          case 0x11: v=a&0xffffn; break;
          case 0x12: { let x=a,r=0n; for(let i=0;i<8;i++){ r|= ((x&0xffn)?0xffn:0n)<<BigInt(8*i); x>>=8n; } v=r; break; }
          case 0x13: v=((a&0xffffn)<<16n)|(b&0xffffn); break;
          case 0x14: v=((a&0xffn)<<8n)|(b&0xffn); break;
          case 0x15: v=a|(1n<<(b&63n)); break;
          case 0x16: v=a&~(1n<<(b&63n)); break;
          case 0x17: v=a^(1n<<(b&63n)); break;
          case 0x18: v=(a>>(b&63n))&1n; break;
          case 0x19: v=a|(1n<<BigInt((w>>>14)&0x3f)); break;
          case 0x1A: v=a&~(1n<<BigInt((w>>>14)&0x3f)); break;
          case 0x1B: v=a^(1n<<BigInt((w>>>14)&0x3f)); break;
          case 0x1C: v=(a>>BigInt((w>>>14)&0x3f))&1n; break;
          default: throw new Error("BITM funct "+funct);
        }
        s(rd,v); break;
      }
      case 0x02: {
        const a=g(rs1);
        switch(funct){ case 0: s(rd,a); break; case 1: s(rd,-a); break; case 2: s(rd,~a); break;
          case 5: s(rd,a===0n?1n:0n); break; case 6: s(rd,a!==0n?1n:0n); break; default: throw new Error("UNARY "+funct); }
        break;
      }
      case 0x03: {
        const cr=(funct>>3)&0xf, inv=(funct>>2)&1, op=funct&3;
        const cond = ((g(cr)&1n)===1n) !== (inv===1);
        if (op===0) s(rd, cond?g(rs1):g(rs2));
        else if (op===1) { if (cond) s(rd,g(rs1)); }
        else throw new Error("CSEL op " + op + " 保留");
        break;
      }
      case 0x2E: case 0x2F: case 0x30: case 0x31: case 0x32: case 0x33: {
        const imm = sx(BigInt((w>>>8)&0xfff),12), a=g(rs1); let v;
        if(major===0x2E)v=a+imm; else if(major===0x2F)v=a&imm; else if(major===0x30)v=a|imm; else if(major===0x31)v=a^imm;
        else if(major===0x32)v=(sx(a,64)<imm)?1n:0n; else v=((a&MASK)<(imm&MASK))?1n:0n;
        s(rd,v); break;
      }
      case 0x52: {
        const imm12 = (w>>>8)&0xfff;
        const cr = (imm12>>8)&0xf, val = sx(BigInt(imm12 & 0xff), 8);
        s(rd, ((g(cr)&1n)===1n) ? g(rs1) : val);
        break;
      }
      case 0x34: { const imm=sx(BigInt((w>>>8)&0xfff),12); s(rd, sx((g(rs1)+imm)&0xffffffffn,32)); break; }
      case 0x35: case 0x36: case 0x37: case 0x38: case 0x39: case 0x3A: case 0x3B: {
        const addr = Number(g(rs1) + sx(BigInt((w>>>8)&0xfff),12));
        const sz = {0x35:1,0x36:1,0x37:2,0x38:2,0x39:4,0x3A:4,0x3B:8}[major];
        const signed = [0x35,0x37,0x39].includes(major);
        let v;
        if (sz===1) v = BigInt(dv.getUint8(addr)); else if (sz===2) v = BigInt(dv.getUint16(addr,true));
        else if (sz===4) v = BigInt(dv.getUint32(addr,true)); else v = dv.getBigUint64(addr,true);
        if (signed) v = sx(v, sz*8);
        s(rd, v); break;
      }
      case 0x3C: case 0x3D: case 0x3E: case 0x3F: {
        const addr = Number(g(rs1) + sx(BigInt((w>>>8)&0xfff),12)); const v = g(rd);
        if(major===0x3C) dv.setUint8(addr, Number(v&0xffn)); else if(major===0x3D) dv.setUint16(addr, Number(v&0xffffn), true);
        else if(major===0x3E) dv.setUint32(addr, Number(v&0xffffffffn), true); else dv.setBigUint64(addr, u64(v), true);
        break;
      }
      case 0x40: case 0x41: case 0x42: case 0x43: case 0x44: case 0x45: {
        const addr = (w>>>8)&0xfff;
        const immForm = major >= 0x43;
        const src = immForm ? BigInt(rs1) : g(rs1);
        const old = csr[addr] === undefined ? 0n : csr[addr];
        let nv;
        if (major===0x40 || major===0x43) nv = src;
        else if (major===0x41 || major===0x44) nv = old | src;
        else nv = old & ~src;
        csr[addr] = u64(nv);
        s(rd, old);
        break;
      }
      case 0x0B: case 0x0C: case 0x0D: case 0x0E: case 0x0F: case 0x10: case 0x11: {
        const rm = (funct>>4)&7, op = funct & 0xf;
        if (major !== 0x0B && major !== 0x0C) throw new Error("FP format 0x"+major.toString(16)+" not implemented in prototype");
        const is32 = major === 0x0B;
        const get = (i) => is32 ? fget32(i) : fget64(i);
        const a = get(rs1), b = get(rs2);
        let r;
        switch (op) {
          case 0: r = a + b; break;
          case 1: r = a - b; break;
          case 2: r = a * b; break;
          case 3: r = a / b; break;
          case 4: r = (Number.isNaN(a)||Number.isNaN(b)) ? NaN : Math.min(a,b); break;
          case 5: r = (Number.isNaN(a)||Number.isNaN(b)) ? NaN : Math.max(a,b); break;
          case 6: r = (Math.sign(a) < 0 ? -Math.abs(b) : Math.abs(b)); break;  // fsgnj
          case 7: r = (Math.sign(a) < 0 ? Math.abs(b) : -Math.abs(b)); break;  // fsgnjn
          case 8: r = ((Math.sign(a) < 0) !== (Math.sign(b) < 0)) ? -Math.abs(b) : Math.abs(b); break; // fsgnjx
          case 9: r = Math.sqrt(a); break;
          default: throw new Error("FP op "+op);
        }
        if (is32) fset32(rd, r); else fset64(rd, r);
        break;
      }
      case 0x16: {
        const fmt = (funct>>4)&7, op = funct & 0xf;
        if (fmt !== 5 && fmt !== 6) throw new Error("FP compare fmt "+fmt+" not implemented");
        const a = fmt === 5 ? fget32(rs1) : fget64(rs1);
        const b = fmt === 5 ? fget32(rs2) : fget64(rs2);
        let r = 0n;
        switch (op) {
          case 0: r = (a === b) ? 1n : 0n; break;
          case 1: r = (a < b) ? 1n : 0n; break;
          case 2: r = (a <= b) ? 1n : 0n; break;
          case 3: r = (!(a === b)) ? 1n : 0n; break;
          case 4: r = (a > b) ? 1n : 0n; break;
          case 5: r = (a >= b) ? 1n : 0n; break;
          default: throw new Error("FP cmp op "+op);
        }
        s(rd, r);
        break;
      }
      case 0x18: {
        const fmt = (funct>>4)&7, itype = (funct>>2)&3, dir = (funct>>1)&1;
        if (fmt !== 5 && fmt !== 6) throw new Error("FCVT fmt "+fmt+" not implemented");
        const is32 = fmt === 5;
        if (dir === 0) {
          let v = g(rs1);
          if (itype === 0) v = sx(v, 32); else if (itype === 1) v = v & 0xffffffffn;
          else if (itype === 2) v = sx(v, 64);
          const d = Number(v);
          if (is32) fset32(rd, d); else fset64(rd, d);
        } else {
          const a = is32 ? fget32(rs1) : fget64(rs1);
          let v = BigInt(Math.trunc(a));
          if (itype === 0) v = sx(v & 0xffffffffn, 32); else if (itype === 1) v = v & 0xffffffffn;
          s(rd, v);
        }
        break;
      }
      case 0x19: {
        const op = funct & 0x7f;
        if (op === 0 || op === 1) s(rd, u64(g(rs1)) & 0xffffffffn);   // 统一后就是取低 32 位（写零扩展）
        else if (op === 2 || op === 3) s(rd, g(rs1));                 // fmv.x.d / fmv.d.x 退化为 move
        else throw new Error("FMV op "+op);
        break;
      }
      case 0x07: {
        const aq=(funct>>6)&1, rl=(funct>>5)&1, op=(funct>>1)&0xf, wd=funct&1;
        const addr = Number(g(rs1));
        const old = wd ? BigInt(dv.getUint32(addr,true)) : dv.getBigUint64(addr,true);
        const data = g(rs2); let nv;
        switch(op){
          case 0: nv = old + data; break; case 1: nv = data; break; case 2: nv = old & data; break;
          case 3: nv = old | data; break; case 4: nv = old ^ data; break;
          case 5: nv = (sx(old, wd?32:64) < sx(data, wd?32:64)) ? old : data; break;
          case 6: nv = (sx(old, wd?32:64) > sx(data, wd?32:64)) ? old : data; break;
          case 7: nv = (old < data) ? old : data; break;
          case 8: nv = (old > data) ? old : data; break;
          default: throw new Error("AMO op "+op);
        }
        if (wd) dv.setUint32(addr, Number(u64(nv)&0xffffffffn), true); else dv.setBigUint64(addr, u64(nv), true);
        s(rd, wd ? sx(old,32) : old);
        break;
      }
      case 0x08: {
        const wd = (funct>>4)&1;
        const addr = Number(g(rs1));
        const old = wd ? BigInt(dv.getUint32(addr,true)) : dv.getBigUint64(addr,true);
        const expected = g(rd);
        if (old === expected) { if (wd) dv.setUint32(addr, Number(g(rs2)&0xffffffffn), true); else dv.setBigUint64(addr, u64(g(rs2)), true); }
        s(rd, wd ? sx(old,32) : old);
        break;
      }
      case 0x09: {
        const imm9 = sx(BigInt((w>>>7)&0x1fff),13)*8n;
        const addr = Number(g((w>>>20)&0x3f) + imm9);
        const d = (w>>>26)&0x3f;
        if (d % 2) throw new Error("ldp rd 必须为偶数");
        s(d, dv.getBigUint64(addr,true)); s(d+1, dv.getBigUint64(addr+8,true));
        break;
      }
      case 0x0A: {
        const immA = sx(BigInt((w>>>7)&0x1fff),13)*8n;
        const addr = Number(g((w>>>20)&0x3f) + immA);
        const d = (w>>>26)&0x3f;
        if (d % 2) throw new Error("stp rd 必须为偶数");
        dv.setBigUint64(addr, u64(g(d)), true); dv.setBigUint64(addr+8, u64(g(d+1)), true);
        break;
      }
      case 0x58: case 0x59: case 0x5A: case 0x5B: case 0x5C: case 0x5D: case 0x5E: case 0x5F: case 0x60: case 0x61: {
        const a=g((w>>>26)&0x3f), b=g((w>>>20)&0x3f); let take=false;
        const sa=sx(a,64), sb=sx(b,64);
        if(major===0x58)take=a===b; else if(major===0x59)take=a!==b; else if(major===0x5A)take=sa<sb; else if(major===0x5B)take=sa>=sb;
        else if(major===0x5C)take=a<b; else if(major===0x5D)take=a>=b; else if(major===0x5E)take=sa>sb; else if(major===0x5F)take=sa<=sb;
        else if(major===0x60)take=a>b; else take=a<=b;
        if (take) pc = (pc - 4) + Number(sx(BigInt((w>>>7)&0x1fff),13)*4n);
        break;
      }
      case 0x62: case 0x63: case 0x64: case 0x65: case 0x66: case 0x67: {
        const a=g((w>>>26)&0x3f), sa=sx(a,64); let take=false;
        if(major===0x62)take=a===0n; else if(major===0x63)take=a!==0n; else if(major===0x64)take=sa<0n;
        else if(major===0x65)take=sa>=0n; else if(major===0x66)take=sa<=0n; else take=sa>0n;
        if (take) pc = (pc - 4) + Number(sx(BigInt((w>>>7)&0x7ffff),19)*4n);
        break;
      }
      case 0x68: pc = (pc - 4) + Number(sx(BigInt((w>>>7)&0x1ffffff),25)*4n); break;
      case 0x69: s(16, BigInt(pc)); pc = (pc - 4) + Number(sx(BigInt((w>>>7)&0x1ffffff),25)*4n); break;
      case 0x6A: { const a=(w>>>26)&0x3f, b=(w>>>20)&0x3f; s(a, BigInt(pc)); pc = Number(g(b) + sx(BigInt((w>>>7)&0x1fff),13)*4n); break; }
      case 0x6B: { const b=(w>>>26)&0x3f; pc = Number(g(b) + sx(BigInt((w>>>7)&0x7ffff),19)*4n); break; }
      case 0x72: pc = Number(g(16)); break;
      case 0x6E: s(rd, sx(BigInt((w>>>7)&0x7ffff),19) << 12n); break;
      case 0x6F: s(rd, BigInt(pc) + (sx(BigInt((w>>>7)&0x7ffff),19) << 12n)); break;
      case 0x70: case 0x71: { const sh=(w>>>8)&3, imm=BigInt((w>>>10)&0xffff), v=imm<<(BigInt(sh)*16n); if(major===0x70) s(rd,v); else s(rd, (g(rd)&~(0xffffn<<(BigInt(sh)*16n))) | v); break; }
      case 0x04:
        if (funct===0) {
          if (true) { halt = true; break; }   // 原型约定：ecall = 退出（a0 为退出码）
          csr[0x341] = BigInt(pc - 4);         // mepc
          csr[0x342] = 11n;                    // mcause = ecall from M
          pc = Number(csr[0x305]);             // mtvec
          break;
        } else if (funct===9) {                // mret
          pc = Number(csr[0x341]); break;
        } else if (funct===0x0A) { halt = true; break; }   // 原型专用 exit
        else if (funct===3 || funct===4 || funct===5) break;  // fence/fence.i/pause
        else throw new Error("SYS "+funct);
      default: throw new Error("major 0x"+major.toString(16)+" unimplemented");
    }
    pc = Number(pc); if (pc < 0 || pc > MEM_SIZE - 4) throw new Error("pc overflow "+pc);
    if (pc % 4 !== 0) throw new Error("misaligned pc");
  }
  if (globalThis.__PROFILE) {
    const top = [...__hist.entries()].sort((a,b)=>b[1]-a[1]).slice(0,15);
    globalThis.__PROFILE_RESULT = top;
  }
  return { r, mem, dv, steps, hist: globalThis.__PROFILE ? __hist : null };
}
module.exports = { assemble, run, MASK };
