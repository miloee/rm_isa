const w = require('wavedrom');
const src = {reg: [
  {bits: 4, name: 'f4'},
  {bits: 2, name: 'funct2'},
  {bits: 4, name: 'rd'},
  {bits: 4, name: 'rs2'},
  {bits: 2, name: '11'}
], config: {bits: 16}};
const out = w.renderAny(0, src);
console.log(typeof out, out.length);
console.log(String(out).slice(0, 120));
