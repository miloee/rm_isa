#!/usr/bin/env node
// 逐条用 llvm-mc 汇编 RM-Test-Vectors.csv，与期望编码比对。
import { readFileSync, writeFileSync } from "node:fs";
import { execFileSync } from "node:child_process";

const LLVMMC = process.argv[2] || "/home/milo/rvv-alt/llvm-project/build-rm/bin/llvm-mc";
const CSV = process.argv[3] || "D:/dsh_workspace/RM-Test-Vectors.csv";

function parseCsvLine(l) {
  const out = []; let cur = "", q = false;
  for (let i = 0; i < l.length; i++) {
    const ch = l[i];
    if (q) { if (ch === '"') { if (l[i + 1] === '"') { cur += '"'; i++; } else q = false; } else cur += ch; }
    else { if (ch === '"') q = true; else if (ch === ",") { out.push(cur); cur = ""; } else cur += ch; }
  }
  out.push(cur); return out;
}
const lines = readFileSync(CSV, "utf8").split("\n").filter(l => l.trim());
const hdr = parseCsvLine(lines[0]);
const rows = lines.slice(1).map(l => {
  const c = parseCsvLine(l);
  const r = Object.fromEntries(hdr.map((h, i) => [h, c[i] ?? ""]));
  return { mnemonic: r.mnemonic, asm: r.assembly.replace(/\+(?=\d)/g, ""), enc: parseInt(r.encoding, 16) };
});

const srcPath = "D:/dsh_workspace/_tools/rm-one.s";
const srcWsl = "/mnt/d/dsh_workspace/_tools/rm-one.s";
let pass = 0, fail = 0, unsupported = 0;
const failures = [];
for (const r of rows) {
  writeFileSync(srcPath, "\t" + r.asm + "\n", "utf8");
  let out = "";
  try {
    out = execFileSync(LLVMMC, ["-triple=rm", "-show-encoding", srcWsl], { encoding: "utf8", stdio: ["ignore", "pipe", "pipe"] });
  } catch (e) {
    unsupported++;
    continue;
  }
  const m = out.match(/encoding: \[([^\]]+)\]/);
  if (!m) { unsupported++; continue; }
  const word = m[1].split(",").map(s => parseInt(s.trim(), 16)).reduce((acc, b, i) => acc + b * 2 ** (8 * i), 0) >>> 0;
  if (word === (r.enc >>> 0)) pass++;
  else { fail++; failures.push({ mnemonic: r.mnemonic, asm: r.asm, exp: "0x" + (r.enc >>> 0).toString(16), got: "0x" + word.toString(16) }); }
}
console.log("total:", rows.length, "pass:", pass, "mismatch:", fail, "unsupported/error:", unsupported);
if (failures.length) {
  console.log("-- mismatches --");
  for (const f of failures.slice(0, 25)) console.log(f.mnemonic.padEnd(12), f.asm.padEnd(26), "exp=" + f.exp, "got=" + f.got);
}
