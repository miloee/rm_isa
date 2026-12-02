// 合并多个 .ll（没有 llvm-link 时用）：把每个模块的 private/internal 符号加模块后缀，
// 避免 @.str 这类同名私有符号在拼接后互相覆盖。
import { readFileSync, writeFileSync } from "node:fs";

export function mergeIR(files, outPath) {
  const parts = [];
  const defReGlobal = /^@([\w.$]+)\s*=\s*(?:private|internal)\b/m;
  const defReFunc = /^define\s+(?:internal|private)\s+[^@]*@([\w.$]+)/m;
  const rename = (text, tag) => {
    const names = new Set();
    let m;
    const reG = /^@([\w.$]+)\s*=\s*(?:private|internal)\b/gm;
    while ((m = reG.exec(text))) names.add(m[1]);
    const reF = /^define\s+(?:internal|private)\s+[^@]*@([\w.$]+)/gm;
    while ((m = reF.exec(text))) names.add(m[1]);
    let out = text;
    for (const nm of names) {
      const esc = nm.replace(/[.*+?^${}()|[\]\\]/g, "\\$&");
      out = out.replace(new RegExp("@" + esc + "(?![\\w.$])", "g"), "@" + nm + "__m" + tag);
    }
    return out;
  };
  files.forEach((f, i) => {
    let txt = readFileSync(f, "utf8");
    txt = rename(txt, i);
    parts.push(txt);
  });
  writeFileSync(outPath, parts.join("\n"));
  return outPath;
}

// 仅作为命令行工具运行时才走 CLI 分支（被 import 时 process.argv 不是本文件）
if (process.argv[1] && process.argv[1].replace(/\\/g, "/").endsWith("tools/merge-ir.mjs") && process.argv[2]) {
  const out = process.argv[2];
  mergeIR(process.argv.slice(3), out);
  console.log("IR 合并完成: " + out);
}
