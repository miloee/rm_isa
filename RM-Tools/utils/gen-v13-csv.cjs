const fs = require("fs");
const { encode, decode, toAsm } = require("./isa-v13.cjs");
const ROOT = "D:/dsh_workspace";
const rows = fs.readFileSync(ROOT + "/RM-Test-Vectors.csv", "utf8").trim().split("\n").slice(1)
  .map(l => l.match(/^([^,]+),([^,]+),([^,]+),([^,]*),"(.*)",(.+)$/)).filter(Boolean)
  .map(m => ({ mn: m[1], asm: m[5], old: m[6] }));

const DROP = [
  /^(flb8|flh|flw|fld|fsb8|fsh|fsw|fsd)$/,
  /^fmv\./,
  /^(movz|movk)$/,
  /^(bgt|ble|bgtu|bleu)$/,
  /^(ret|jr|b)$/,
  /^(fli|frcsr|fscsr|frrm|frflags)$/,
  /^(famoadd|famoswap)\./,
  /^(fadd|fsub|fmul|fdiv|fmin|fmax|fsgnj|fsgnjn|fsgnjx|fsqrt)\.(e4m3|e5m2|ue5m3)$/,
  /^f(ne|gt|ge)\./,
  /^(feq|flt|fle)\.(e4m3|e5m2|ue5m3)$/,
  /^fcvt\.(e4m3|e5m2|ue5m3)\.(w|wu|l|lu)$/,
  /^fcvt\.(w|wu|l|lu)\.(e4m3|e5m2|ue5m3)$/,
];
function rename(mn, asm) {
  if (mn === "bl") return { mn: "jal", asm: asm.replace(/^bl\s+/, "jal r16, ") };
  if (mn === "jirl") return { mn: "jalr", asm: asm.replace(/^jirl\s+/, "jalr ") };
  const fm = /^(fma|fms|fnma|fnms)\.(s|d|h|bf)$/.exec(mn);
  if (fm) { const nm = { fma: "fmadd", fms: "fmsub", fnma: "fnmadd", fnms: "fnmsub" }[fm[1]]; return { mn: nm + "." + fm[2], asm: asm.replace(mn, nm + "." + fm[2]) }; }
  if (mn === "fclass.bf16") return { mn: "fclass.bf", asm: asm.replace("fclass.bf16", "fclass.bf") };
  return { mn, asm };
}
const out = ["mnemonic,class,encoding,assembly"], failures = [];
let kept = 0, dropped = 0;
for (const r of rows) {
  if (DROP.some(re => re.test(r.mn))) { dropped++; continue; }
  const { mn, asm } = rename(r.mn, r.asm);
  try {
    const w = encode(asm);
    const back = toAsm(decode(w));
    if (encode(back) !== w) throw new Error("roundtrip mismatch -> " + back);
    const cls = (w & 0xe) >> 1;
    out.push([mn, cls, "0x" + w.toString(16).padStart(8, "0"), '"' + asm + '"'].join(","));
    kept++;
  } catch (e) { failures.push(mn + " | " + asm + " | " + e.message); }
}
fs.writeFileSync(ROOT + "/RM-Test-Vectors-v13.csv", out.join("\n") + "\n", "utf8");
console.log("old=", rows.length, "kept=", kept, "dropped=", dropped, "failed=", failures.length);
for (const f of failures.slice(0, 40)) console.log("FAIL:", f);
