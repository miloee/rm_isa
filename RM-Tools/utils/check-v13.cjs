const fs = require("fs");
const { decode, encode, toAsm } = require("./isa-v13.cjs");
const ROOT = "D:/dsh_workspace";
const L = fs.readFileSync(ROOT + "/RM-Test-Vectors-v13.csv", "utf8").trim().split("\n").slice(1);
let ok = 0, bad = [], clsHist = {}, mnSet = new Set();
for (const line of L) {
  const m = line.match(/^([^,]+),(\d+),(0x[0-9a-f]+),(.*)$/);
  const mn = m[1], clsClaim = +m[2], word = parseInt(m[3], 16), asm = m[4].replace(/^"|"$/g, "");
  clsHist[clsClaim] = (clsHist[clsClaim] || 0) + 1;
  mnSet.add(mn);
  const dec = decode(word), back = toAsm(dec);
  const cls = (word & 0xe) >> 1;
  const issues = [];
  if ((word & 1) !== 0) issues.push("bit0 must be 0");
  if (cls !== clsClaim) issues.push("class " + cls + " != claimed " + clsClaim);
  if (dec.m !== mn) issues.push("mnemonic " + dec.m + " != " + mn);
  if (encode(back) !== word) issues.push("encode(decode) mismatch " + back);
  if (issues.length) bad.push(mn + " " + m[3] + ": " + issues.join("; "));
  else ok++;
}
console.log("total:", L.length, "ok:", ok, "bad:", bad.length);
console.log("class histogram:", JSON.stringify(clsHist));
console.log("unique mnemonics:", mnSet.size);
for (const b of bad.slice(0, 20)) console.log("BAD:", b);
