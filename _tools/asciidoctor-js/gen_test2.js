const w = require('wavedrom');
const src = {reg: [{bits: 4, name: 'f4'}, {bits: 2, name: 'funct2'}, {bits: 4, name: 'rd'}, {bits: 4, name: 'rs2'}, {bits: 2, name: '11'}]};
console.log(Object.keys(w.onml));
try { const s = w.renderWaveForm(0, src, 'svg'); console.log(typeof s, String(s).slice(0,120)); } catch(e) { console.log('err', e.message); }
