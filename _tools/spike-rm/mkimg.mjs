#!/usr/bin/env node
// mkimg.mjs：把 RM 汇编源（v1.3.1，RM-Tools/asm.mjs）汇编成 1MB 平面镜像（rmsim --image 格式）。
//
//   node _tools/spike-rm/mkimg.mjs prog.s out.img
//
// 输出镜像布局与 RM-Compiler/tools/run-llc-*.mjs 一致：
//   text 从 0 开始（words[i] 写到 i*4），数据段来自 assemble().image。
import { readFileSync, writeFileSync } from "node:fs";
import { dirname, resolve } from "node:path";
import { fileURLToPath } from "node:url";
import { assemble } from "../../RM-Tools/asm.mjs";

const HERE = dirname(fileURLToPath(import.meta.url));
const [srcPath, imgPath] = process.argv.slice(2);
if (!srcPath || !imgPath) {
  console.error("usage: node mkimg.mjs prog.s out.img");
  process.exit(2);
}
const src = readFileSync(resolve(process.cwd(), srcPath), "utf8");
const prog = assemble(src);
const mem = Buffer.alloc(0x100000);
mem.set(Buffer.from(prog.image));
for (let i = 0; i < prog.words.length; i++) mem.writeUInt32LE(Number(prog.words[i]) >>> 0, i * 4);
writeFileSync(resolve(process.cwd(), imgPath), mem);
console.log(
  JSON.stringify({
    textSize: prog.textSize,
    dataEnd: prog.dataEnd,
    symbols: prog.symbols,
    img: imgPath,
  })
);
