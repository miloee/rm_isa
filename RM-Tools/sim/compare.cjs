// 对比 C++ 模拟器与 JS ISS 在 N 步后的寄存器状态，找出最早分歧点。
const { readFileSync } = require("node:fs");
const { spawnSync } = require("node:child_process");
const path = require("node:path");
const { run } = require("../iss.cjs");
const imgPath = process.argv[2];
const img = readFileSync(imgPath);
const words = []; for (let i = 0; i + 4 <= img.length; i += 4) words.push(img.readUInt32LE(i));
const wsl = path.resolve(imgPath).replace(/^([A-Za-z]):/, (m, d) => "/mnt/" + d.toLowerCase()).replace(/\\/g, "/");
function jsRegs(max) {
  const res = run(words, max, false, {}, null, img);
  const out = [];
  for (let i = 0; i < 64; i++) if (res.r[i] !== 0n) out.push("r" + i + "=0x" + res.r[i].toString(16));
  return { regs: out.join(" "), steps: res.steps, halted: res.steps < max };
}
function cppRegs(max) {
  const r = spawnSync("wsl", ["-e", "bash", "-lc",
    "cd /mnt/d/dsh_workspace/RM-Tools/sim && ./rmsim --image " + wsl + " --max-steps " + max + " --dump-regs"],
    { encoding: "utf8" });
  const line = (r.stderr || "").split("\n").find(l => l.startsWith("r"));
  return { regs: (line || "").replace(/ pc=0x[0-9a-f]+$/, ""), steps: null };
}
let lo = 1, hi = Number(process.argv[3] || 200000);
// 先看 hi 步是否一致
for (const n of [10, 15, 20, 25, 30, 35, 40, 45, 50, 55, 60, 65, 70, 75, 80, 85, 90, 95, 100]) {
  if (n > hi) break;
  const a = jsRegs(n), b = cppRegs(n);
  const same = a.regs === b.regs;
  console.log("N=" + n, same ? "SAME" : "DIFF", "js_steps=" + a.steps, a.halted ? "(halted)" : "");
  if (!same) { console.log("  js :", a.regs.slice(0, 300)); console.log("  c++:", b.regs.slice(0, 300)); break; }
}
