#!/usr/bin/env node
// dhrystone 2.0 入口（兼容旧的命令名）。
// 编码切到 v1.3 后，JS 的 RM-Tools/iss.cjs 只能当旧编码 oracle（见 RM-Tools/sim/README.md），
// 所以基准执行统一走 C++ 模拟器 runner；这里直接委托，保持 `node tools/run-dhrystone.mjs` 可用。
import "./run-dhrystone-sim.mjs";
