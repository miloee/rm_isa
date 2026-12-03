const w = require('wavedrom');
const src = {reg: [{bits: 4, name: 'f4'}, {bits: 2, name: 'funct2'}, {bits: 4, name: 'rd'}, {bits: 4, name: 'rs2'}, {bits: 2, name: '11'}]};
const tree = w.renderAny(0, src);
const svg = w.onml.stringify(tree);
console.log(svg.slice(0, 160));
