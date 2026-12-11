import fs from 'node:fs';
import path from 'node:path';

const DIR = path.dirname(new URL(import.meta.url).pathname.replace(/^\/([A-Za-z]:)/, '$1'));
const PARTS = ['00-front','10-model','20-format','30-move','31-mma','32-valu-a','33-valu-b','34-red','35-perm','36-pred','37-sys','40-plan'];

const CLS = { MOVE:0x78, MMA:0x79, VALU:0x7A, VRED:0x7B, VPERM:0x7C, VPRED:0x7D, VSYS:0x7E };

// 字段从高到低：名称、位宽
const FIELDS = [
  ['vimm', 8], ['vshp', 6], ['vfmt', 6], ['vs', 6], ['vm', 6],
  ['vb', 6], ['va', 6], ['vd', 6], ['vop', 7], ['vcls', 7],
];

const E = (m, c, op, o = {}) => ({
  m, c, op,
  vd: o.vd ?? 'vd', va: o.va ?? 'va', vb: o.vb ?? 'vb',
  vm: o.vm ?? 'vm', vs: o.vs ?? '0',
  fmt: o.fmt ?? 'dt', shp: o.shp ?? '0', imm: o.imm ?? '0',
  syn: o.syn ?? '', note: o.note ?? '',
});

const ENC = [
  // MOVE
  E('vld','MOVE',0x00,{syn:'vld <vd>, <va>{, <vm>}'}),
  E('vst','MOVE',0x01,{syn:'vst <vd>, <va>{, <vm>}'}),
  E('vfill','MOVE',0x02,{va:'0',syn:'vfill <vd>, #<imm8>{, <vm>}',imm:'imm8'}),
  E('vfillr','MOVE',0x03,{vs:'rs',syn:'vfillr <vd>, <rs>{, <vm>}'}),
  E('vzero','MOVE',0x04,{va:'0',vb:'0',syn:'vzero <vd>{, <vm>}'}),
  E('vgather','MOVE',0x05,{vs:'vs',syn:'vgather <vd>, <va>, <vs>{, <vm>}'}),
  E('vscatter','MOVE',0x06,{vs:'vs',syn:'vscatter <vd>, <va>, <vs>{, <vm>}'}),
  // MMA
  E('vmma','MMA',0x00,{shp:'M|N',fmt:'dt|acc',syn:'vmma <vd>, <va>, <vb>{, <vm>}'}),
  E('vmma.acc','MMA',0x01,{shp:'M|N',fmt:'dt|acc',syn:'vmma.acc <vd>, <va>, <vb>{, <vm>}'}),
  E('vmma.bt','MMA',0x02,{shp:'M|N',fmt:'dt|acc',syn:'vmma.bt <vd>, <va>, <vb>{, <vm>}'}),
  E('vmma.acc.bt','MMA',0x03,{shp:'M|N',fmt:'dt|acc',syn:'vmma.acc.bt <vd>, <va>, <vb>{, <vm>}'}),
  E('vmva','MMA',0x04,{shp:'M',fmt:'dt|acc',syn:'vmva <vd>, <va>, <vb>{, <vm>}'}),
  E('vmva.acc','MMA',0x05,{shp:'M',fmt:'dt|acc',syn:'vmva.acc <vd>, <va>, <vb>{, <vm>}'}),
  // VALU
  E('vadd','VALU',0x00,{syn:'vadd <vd>, <va>, <vb>{, <vm>}'}),
  E('vsub','VALU',0x01,{syn:'vsub <vd>, <va>, <vb>{, <vm>}'}),
  E('vmul','VALU',0x02,{syn:'vmul <vd>, <va>, <vb>{, <vm>}'}),
  E('vdiv','VALU',0x03,{syn:'vdiv <vd>, <va>, <vb>{, <vm>}'}),
  E('vmin','VALU',0x04,{syn:'vmin <vd>, <va>, <vb>{, <vm>}'}),
  E('vmax','VALU',0x05,{syn:'vmax <vd>, <va>, <vb>{, <vm>}'}),
  E('vabs','VALU',0x06,{vb:'0',syn:'vabs <vd>, <va>{, <vm>}'}),
  E('vneg','VALU',0x07,{vb:'0',syn:'vneg <vd>, <va>{, <vm>}'}),
  E('vnot','VALU',0x08,{vb:'0',syn:'vnot <vd>, <va>{, <vm>}'}),
  E('vand','VALU',0x09,{syn:'vand <vd>, <va>, <vb>{, <vm>}'}),
  E('vor','VALU',0x0A,{syn:'vor <vd>, <va>, <vb>{, <vm>}'}),
  E('vxor','VALU',0x0B,{syn:'vxor <vd>, <va>, <vb>{, <vm>}'}),
  E('vshl','VALU',0x0C,{vs:'rs',imm:'imm',syn:'vshl <vd>, <va>, #<imm>|<rs>{, <vm>}'}),
  E('vshr','VALU',0x0D,{vs:'rs',imm:'imm',syn:'vshr <vd>, <va>, #<imm>|<rs>{, <vm>}'}),
  E('vsra','VALU',0x0E,{vs:'rs',imm:'imm',syn:'vsra <vd>, <va>, #<imm>|<rs>{, <vm>}'}),
  E('vfma','VALU',0x0F,{syn:'vfma <vd>, <va>, <vb>{, <vm>}'}),
  E('vfms','VALU',0x10,{syn:'vfms <vd>, <va>, <vb>{, <vm>}'}),
  E('vsqrt','VALU',0x11,{vb:'0',syn:'vsqrt <vd>, <va>{, <vm>}'}),
  E('vrcp','VALU',0x12,{vb:'0',syn:'vrcp <vd>, <va>{, <vm>}'}),
  E('vexp2','VALU',0x13,{vb:'0',syn:'vexp2 <vd>, <va>{, <vm>}'}),
  E('vlog2','VALU',0x14,{vb:'0',syn:'vlog2 <vd>, <va>{, <vm>}'}),
  E('vtanh','VALU',0x15,{vb:'0',syn:'vtanh <vd>, <va>{, <vm>}'}),
  E('vcvt','VALU',0x16,{vb:'0',shp:'sdt',syn:'vcvt <vd>, <va>{, <vm>}'}),
  E('vsel','VALU',0x17,{syn:'vsel <vd>, <va>, <vb>, <vm>'}),
  // VRED
  E('vredsum','VRED',0x00,{vb:'0',shp:'C',syn:'vredsum <vd>, <va>{, <vm>}'}),
  E('vredmax','VRED',0x01,{vb:'0',shp:'C',syn:'vredmax <vd>, <va>{, <vm>}'}),
  E('vredmin','VRED',0x02,{vb:'0',shp:'C',syn:'vredmin <vd>, <va>{, <vm>}'}),
  E('vredand','VRED',0x03,{vb:'0',shp:'C',syn:'vredand <vd>, <va>{, <vm>}'}),
  E('vredor','VRED',0x04,{vb:'0',shp:'C',syn:'vredor <vd>, <va>{, <vm>}'}),
  E('vredxor','VRED',0x05,{vb:'0',shp:'C',syn:'vredxor <vd>, <va>{, <vm>}'}),
  E('vscan','VRED',0x06,{vb:'0',shp:'C',syn:'vscan <vd>, <va>{, <vm>}'}),
  E('vdot','VRED',0x07,{shp:'C',fmt:'dt|acc',syn:'vdot <vd>, <va>, <vb>{, <vm>}'}),
  // VPERM
  E('vshfl','VPERM',0x00,{syn:'vshfl <vd>, <va>, <vb>{, <vm>}'}),
  E('vtrans','VPERM',0x01,{vb:'0',shp:'R',syn:'vtrans <vd>, <va>{, <vm>}'}),
  E('vslideup','VPERM',0x02,{vb:'0',imm:'imm',syn:'vslideup <vd>, <va>, #<imm>{, <vm>}'}),
  E('vslidedown','VPERM',0x03,{vb:'0',imm:'imm',syn:'vslidedown <vd>, <va>, #<imm>{, <vm>}'}),
  E('vbrd','VPERM',0x04,{vb:'0',imm:'idx',syn:'vbrd <vd>, <va>, #<idx>{, <vm>}'}),
  E('vrev','VPERM',0x05,{vb:'0',syn:'vrev <vd>, <va>{, <vm>}'}),
  // VPRED
  E('vpclt','VPRED',0x00,{vm:'0',syn:'vpclt <vd>, <va>, <vb>'}),
  E('vpcle','VPRED',0x01,{vm:'0',syn:'vpcle <vd>, <va>, <vb>'}),
  E('vpcgt','VPRED',0x02,{vm:'0',syn:'vpcgt <vd>, <va>, <vb>'}),
  E('vpcge','VPRED',0x03,{vm:'0',syn:'vpcge <vd>, <va>, <vb>'}),
  E('vpceq','VPRED',0x04,{vm:'0',syn:'vpceq <vd>, <va>, <vb>'}),
  E('vpcne','VPRED',0x05,{vm:'0',syn:'vpcne <vd>, <va>, <vb>'}),
  E('vpand','VPRED',0x06,{va:'0',vb:'0',vs:'vs',syn:'vpand <vd>, <vm>, <vs>'}),
  E('vpor','VPRED',0x07,{va:'0',vb:'0',vs:'vs',syn:'vpor <vd>, <vm>, <vs>'}),
  E('vpxor','VPRED',0x08,{va:'0',vb:'0',vs:'vs',syn:'vpxor <vd>, <vm>, <vs>'}),
  E('vpnot','VPRED',0x09,{va:'0',vb:'0',vs:'0',syn:'vpnot <vd>, <vm>'}),
  E('vp2r','VPRED',0x0A,{vd:'rd',va:'0',vb:'0',vs:'vs',vm:'0',fmt:'0',imm:'chunk',syn:'vp2r <rd>, <vs>, #<chunk>'}),
  E('vr2p','VPRED',0x0B,{va:'0',vb:'0',vs:'rs',vm:'0',fmt:'0',imm:'chunk',syn:'vr2p <vd>, <rs>, #<chunk>'}),
  // VSYS
  E('vsetd','VSYS',0x00,{va:'ra',vb:'rb',vm:'0',fmt:'0',syn:'vsetd <vd>, <ra>, <rb>'}),
  E('vsync','VSYS',0x01,{vd:'0',va:'0',vb:'0',vm:'0',fmt:'0',syn:'vsync'}),
  E('vfence','VSYS',0x02,{vd:'0',va:'0',vb:'0',vm:'0',fmt:'0',syn:'vfence'}),
  E('vcsrr','VSYS',0x03,{vd:'rd',va:'0',vb:'0',vm:'0',fmt:'0',imm:'csr',syn:'vcsrr <rd>, #<csr>'}),
  E('vcsrw','VSYS',0x04,{vd:'rs',va:'0',vb:'0',vm:'0',fmt:'0',imm:'csr',syn:'vcsrw <rs>, #<csr>'}),
];

// ---------- 编码柱状图 ----------
const GW = (() => {
  const labels = ['vimm','vshp','vfmt','vs','vm','vb','va','vd','vop','vcls'];
  const w = labels.map(s => s.length);
  for (const e of ENC) {
    const vals = [e.imm, e.shp, e.fmt, e.vs, e.vm, e.vb, e.va, e.vd, '0x00', '0x78'];
    vals.forEach((v, i) => { w[i] = Math.max(w[i], String(v).length); });
  }
  return w.map(x => Math.max(7, x + 3));
})();

function barVals(vals) {
  const widths = GW;
  let hi = 63;
  const hiBits = [], loBits = [];
  for (let i = 0; i < FIELDS.length; i++) {
    hiBits.push(hi);
    hi -= FIELDS[i][1];
    loBits.push(hi + 1);
  }
  const ruler = hiBits.map((h, i) => {
    const w = widths[i];
    const l = String(loBits[i]);
    return String(h).padEnd(w - 1 - l.length) + l + ' ';
  }).join('');
  const border = '+' + widths.map(w => '-'.repeat(w)).join('+') + '+';
  const cells = vals.map((v, i) => {
    v = String(v);
    const w = widths[i];
    const pad = w - 1 - v.length;
    const left = Math.floor(pad / 2);
    return ' '.repeat(left) + v + ' '.repeat(pad - left) + ' ';
  }).join('|');
  return [' ' + ruler, border, '|' + cells + '|', border].join('\n');
}

function bar(e) {
  const opHex = '0x' + e.op.toString(16).toUpperCase().padStart(2, '0');
  const clsHex = '0x' + CLS[e.c].toString(16).toUpperCase();
  return barVals([e.imm, e.shp, e.fmt, e.vs, e.vm, e.vb, e.va, e.vd, opHex, clsHex]);
}

// ---------- 查表 ----------
const byName = new Map(ENC.map(e => [e.m.toLowerCase(), e]));
const seen = new Set();
for (const e of ENC) {
  const k = e.c + ':' + e.op;
  if (seen.has(k)) throw new Error('duplicate opcode ' + k + ' for ' + e.m);
  seen.add(k);
  if (byName.get(e.m.toLowerCase()) !== e) throw new Error('duplicate mnemonic ' + e.m);
}

function tableAll() {
  const rows = ENC.map(e =>
    '| ' + e.c + ' | 0x' + e.op.toString(16).toUpperCase().padStart(2,'0') +
    ' | ' + e.m + ' | \`' + e.syn.replace(/\|/g, '\\|') + '\`');
  return ['[%autowidth,options="header"]', '|===',
    '| 类 | vop | 助记符 | 汇编语法', '', ...rows, '|==='].join('\n');
}

// ---------- 示例编码 ----------
function encode(cls, op, f) {
  let w = 0n;
  const put = (v, lo, width) => { w |= (BigInt(v) & ((1n << BigInt(width)) - 1n)) << BigInt(lo); };
  put(CLS[cls], 0, 7);
  put(op, 7, 7);
  put(f.vd ?? 0, 14, 6);
  put(f.va ?? 0, 20, 6);
  put(f.vb ?? 0, 26, 6);
  put(f.vm ?? 0, 32, 6);
  put(f.vs ?? 0, 38, 6);
  put(f.fmt ?? 0, 44, 6);
  put(f.shp ?? 0, 50, 6);
  put(f.imm ?? 0, 56, 8);
  const w0 = Number(w & 0xFFFFFFFFn) >>> 0;
  const w1 = Number((w >> 32n) & 0xFFFFFFFFn) >>> 0;
  const h = (x) => '0x' + x.toString(16).toUpperCase().padStart(8, '0');
  return { w0: h(w0), w1: h(w1), full: w };
}

const EX = [
  ['vadd d3, d1, d2, p0', 'VALU', 0x00, { vd:3, va:1, vb:2, vm:0, fmt:0x5 }],
  ['vld d5, d4, p1', 'MOVE', 0x00, { vd:5, va:4, vm:1, fmt:0x8 }],
  ['vfill d6, #0', 'MOVE', 0x02, { vd:6, imm:0, fmt:0xC }],
  ['vmma d9, d7, d8, p2', 'MMA', 0x00, { vd:9, va:7, vb:8, vm:2, fmt:0x8, shp:0 }],
  ['vredsum d11, d10, p0', 'VRED', 0x00, { vd:11, va:10, vm:0, fmt:0xC, shp:0 }],
  ['vtrans d13, d12', 'VPERM', 0x01, { vd:13, va:12, fmt:0xC, shp:0 }],
  ['vpclt p3, d1, d2', 'VPRED', 0x00, { vd:3, va:1, vb:2, fmt:0x5 }],
  ['vsetd d20, r5, r6', 'VSYS', 0x00, { vd:20, va:5, vb:6 }],
  ['vsync', 'VSYS', 0x01, {}],
  ['vshl d2, d1, #4', 'VALU', 0x0C, { vd:2, va:1, imm:4, fmt:0x4 }],
];

function examples() {
  const rows = EX.map(([asm, c, op, f]) => {
    const r = encode(c, op, f);
    return '| \`' + asm + '\` | ' + r.w0 + ' | ' + r.w1;
  });
  return ['[%autowidth,options="header"]', '|===',
    '| 汇编 | word0（低地址） | word1', '', ...rows, '|==='].join('\n');
}

function stats() {
  const used = ENC.length;
  const free = 7 * 128 - used;
  const clsCount = Object.keys(CLS).length;
  return [
    '[%autowidth,options="header"]',
    '|===',
    '| 检查项 | 结果',
    '',
    '| 指令条数 | ' + used,
    '| 使用的类 | ' + clsCount + '（0x78–0x7E）',
    '| (类, vop) 唯一性 | ' + used + ' / ' + used + ' 无重复',
    '| 已用指令槽 | ' + used + ' / 1024（' + (used / 1024 * 100).toFixed(1) + '%）',
    '| 空闲指令槽 | ' + free,
    '| 字段位宽合计 | 64',
    '| 保留类 0x7F | 128 个 vop，2^57 编码',
    '|===',
  ].join('\n');
}

// ---------- 组装 ----------
let doc = '';
for (const name of PARTS) {
  const f = path.join(DIR, 'parts', name + '.adoc');
  doc += fs.readFileSync(f, 'utf8');
  if (!doc.endsWith('\n')) doc += '\n';
  doc += '\n';
}
doc = doc.replace(/BAR:([A-Za-z0-9.]+)/g, (m, key) => {
  if (key === 'layout') {
    return barVals(['vimm','vshp','vfmt','vs','vm','vb','va','vd','vop','vcls']);
  }
  const e = byName.get(key.toLowerCase());
  if (!e) throw new Error('unknown BAR placeholder: ' + key);
  return bar(e);
});
doc = doc.replace('TABLE:ALL', tableAll());
doc = doc.replace('EXAMPLES', examples());
doc = doc.replace('STATS', stats());
if (/BAR:|TABLE:ALL|EXAMPLES|STATS/.test(doc)) throw new Error('unreplaced placeholder');
const out = path.join(DIR, '..', '..', 'RMV-ISA-Manual.adoc');
fs.writeFileSync(out, doc);
console.log('wrote', out, doc.split('\n').length, 'lines,', doc.length, 'chars,', ENC.length, 'instructions');

// 未使用的 BAR 占位符检查
const used = new Set([...doc.matchAll(/BAR:([A-Za-z0-9.]+)/g)].map(m => m[1]));
