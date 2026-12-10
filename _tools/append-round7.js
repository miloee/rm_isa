const fs = require("fs");
const p = "/mnt/d/dsh_workspace/docs/RM-基准移植清单.md";
// text comes from a separate heredoc-like data file
const add = fs.readFileSync("/mnt/d/dsh_workspace/_tmp/round7-append.md", "utf8");
const cur = fs.readFileSync(p, "utf8");
fs.writeFileSync(p, cur.replace(/\s*$/, "") + "\n\n" + add);
console.log("appended", add.length, "chars");
