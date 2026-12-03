#!/usr/bin/env node
// 把 RM 汇编文件汇编成 C++ 模拟器可加载的扁平面镜像 + 符号表。
// 用法: node asm-to-image.mjs in.s out.bin out.json
import { readFileSync, writeFileSync } from "node:fs";
import { assemble, MEM_SIZE } from "../asm.mjs";

const [inPath, binPath, jsonPath] = process.argv.slice(2);
if (!inPath || !binPath || !jsonPath) {
  console.error("usage: node asm-to-image.mjs in.s out.bin out.json");
  process.exit(1);
}
const src = readFileSync(inPath, "utf8");
const { words, image, symbols } = assemble(src);
// image 里只有 .data/.rodata（位于 DATA_BASE），text 在 words 里；合并成完整内存镜像。
const mem = new Uint8Array(MEM_SIZE);
mem.set(image);
for (let i = 0; i < words.length; i++) {
  const w = Number(words[i]) >>> 0;
  mem[i * 4 + 0] = w & 0xff;
  mem[i * 4 + 1] = (w >>> 8) & 0xff;
  mem[i * 4 + 2] = (w >>> 16) & 0xff;
  mem[i * 4 + 3] = (w >>> 24) & 0xff;
}
writeFileSync(binPath, Buffer.from(mem));
writeFileSync(jsonPath, JSON.stringify({ words: words.length, symbols }, null, 2));
console.log("image bytes:", mem.length, "text words:", words.length, "symbols:", Object.keys(symbols).length);
