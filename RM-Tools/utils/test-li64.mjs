import { assemble } from "../asm.mjs";
import { writeFileSync } from "node:fs";
import { execFileSync } from "node:child_process";
const vals = ["0x3FF8000000000000","0xffffffffffffffff","0x123456789abcdef0","-1","0x100000000","0x8000000000000000","0x0","0xdeadbeefcafebabe"];
for (const v of vals) {
  const prog = assemble("_start:\n  li r21, " + v + "\n  ecall\n");
  const mem = Buffer.alloc(0x100000);
  mem.set(Buffer.from(prog.image));
  for (let i = 0; i < prog.words.length; i++) mem.writeUInt32LE(Number(prog.words[i]) >>> 0, i * 4);
  writeFileSync("D:/dsh_workspace/RM-Compiler/build-llc/li.img", mem);
  let out = "";
  try { out = execFileSync("wsl", ["-e","bash","-lc","cd /mnt/d/dsh_workspace/RM-Tools/sim && ./rmsim --image /mnt/d/dsh_workspace/RM-Compiler/build-llc/li.img --max-steps 100 --dump-regs 2>&1"], {encoding:"utf8"}); } catch(e){ out=(e.stdout||"")+(e.stderr||""); }
  const m = out.match(/r21[^0-9a-fA-Fx]*0x([0-9a-fA-F]+)/);
  const got = m ? BigInt("0x"+m[1]) : null;
  const exp = BigInt(v) & 0xffffffffffffffffn;
  console.log((got === exp ? "OK  " : "BAD ") + v.padEnd(22) + (got===null?"?":"0x"+got.toString(16)));
}
