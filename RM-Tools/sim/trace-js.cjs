const { readFileSync } = require("node:fs");
const { run } = require("./iss-trace.cjs");
const img = readFileSync(process.argv[2]);
const words = []; for (let i = 0; i + 4 <= img.length; i += 4) words.push(img.readUInt32LE(i));
globalThis.__TF = Number(process.argv[3]); globalThis.__TT = Number(process.argv[4]);
run(words, Number(process.argv[4]) + 1, true, {}, null, img);
