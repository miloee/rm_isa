# RM 工具链总览：状态与验收命令（2026-12-03 夜）

## 基线与决策

| 项 | 决策/现状 |
|---|---|
| ISA | RM 编码规范 **v1.3.1**（4 位 major：bit0 长度 + 3 位 class，payload 28 位，300 条指令） |
| LLVM | 正式基线目标 = **官方 release `llvmorg-23.1.7`**（迁移中；当前快照 23.0.0git 仅作过渡） |
| 模拟器 | 正式基线 = **Spike 框架**（模块化多文件，迁移中）；`RM-Tools/sim/rmsim` 降级为快速 oracle |
| 汇编器 | `RM-Tools/asm.mjs`（v1.3，支持任意 64 位 `li/la`、伪指令/别名） |
| C 编译器 | `RM-Compiler/rmcc.mjs` 已迁移 v1.3（三基准通过） |

## 阶段状态

| 阶段 | 状态 | 证据 |
|---|---|---|
| M1 MC | ✅ | llvm-mc 编码 **300/300**、反汇编往返 **300/300**、伪指令 31/31 |
| M2 CodeGen（整数） | ✅ | `run-llc-{add,branch,mem,loop,call}` **5/5**、`run-llc-global`（全局变量 store/load → lld → spike-rm）**PASS** |
| M3 浮点 lowering | ✅ 首轮 | `run-llc-fp` **11/11**、`run-llc-fp16` **4/4**（f32/f64/f16/bf16，统一寄存器；fmuladd=fmul+fadd） |
| rmcc + 基准 | ✅ | dhrystone（should-be 全对）、CoreMark（**Correct operation validated**，CRC 匹配）、Linpack（**info=0 norm=1.945618**） |
| M4 ELF + lld | ✅（基本链路） | `llc/llvm-mc -filetype=obj → ld.lld -m elf64rm → EM_RM ELF → spike-rm` 已跑通（exit/寄存器正确；全局地址 AUIPC+addi×3 重定位已工作） |
| 正式 LLVM 23.1.7 | 🔄 | 官方源码 tarball 已下载解压（/home/milo/rvv-alt/llvm-official），移植/构建中 |
| Spike(RM) 模拟器 | ✅ | 模块化 `rm/`（12 文件，复用 Spike sim_t/HTIF/ELF）；差分 **305/305 PASS**（284 逐指令 + 16 llc + 5 手写）；ELF 链路 A/B 通过；22.8 Msteps/s |
| M5 DWARF/差分/生产化 | ⏳ | 待 M4 |
| M6 Linux 用户态 | ⏳ | 待 M5 |

## 可复现验收命令

```powershell
# M1（快照树）
wsl -e bash -lc 'cd /home/milo/rvv-alt/llvm-project/build-rm && python3 /mnt/d/dsh_workspace/_tools/check-encodings-v13.py | tail -2 && python3 /mnt/d/dsh_workspace/_tools/check-roundtrip-v13.py | tail -2'
# M2
Set-Location D:\dsh_workspace\RM-Compiler; foreach ($t in 'add','branch','mem','loop','call') { node "tools/run-llc-$t.mjs" }
# M3
node tools/run-llc-fp.mjs; node tools/run-llc-fp16.mjs
# 官方 LLVM 构建完成后（同一套用例）
$env:RM_LLC='/home/milo/llvm-official/build-official/bin/llc'; node tools/run-llc-fp.mjs
# rmcc 基准
node RM-Compiler/tools/run-dhrystone-sim.mjs; node RM-Compiler/tools/run-coremark-sim.mjs; node RM-Compiler/tools/run-linpack-sim.mjs
# 汇编器自检
node RM-Tools/utils/test-asm-v13.cjs   # 338/338
```

## 并行工作流（subagents）

| 代理 | 任务 | 验收 |
|---|---|---|
| m4-elf | ELF 重定位类型 + lld 链接 | `.o` 重定位正确；lld 产出 EM_RM 可执行 ELF |
| llvm-official | RM target 移植到官方 23.1.7 | 官方版上 M1 300/300 + M2/M3 用例 |
| spike-rm | Spike 框架内 RM 处理器（模块化） | spike-rm 与 rmsim 逐寄存器一致；可跑 llc 产物 |

## 已知差距/风险

- 分支范围 ±8KB：rmcc 无长分支展开（当前基准均在范围内）；LLVM 侧松弛未实现；
- 已修复 M2 遗留：i32 全局 store 被丢失（类型合法化产生 truncating store，选择器直接 break）→ 现在允许 i32/f32 截断存储映射到 SW，`run-llc-global` 验证 42 往返；
- `llvm.fma` 仍走 libcall（`llvm.fmuladd` 已展开为 fmul+fadd）；NaN/无序比较与 fcsr 舍入未细化；
- M4 的符号地址物化采用 AUIPC+addi×3 固定 4 指令序列，需 lld 协同打补丁；
- 旧编码资产（旧 `.s/.img`、`iss.cjs` 基准）仅存档，不作为验收依据。

## 2026-12-03 深夜补充验证

- **spike-rm**（Spike 框架正式模拟器）：独立复跑 `bash _tools/spike-rm/run-diff-all.sh` → **PASS=305 FAIL=0**；`_tools/spike-rm/check-elf-link.sh` → 两条 ELF 链路都通过（llvm-mc/llc 目标文件 → `ld.lld -m elf64rm` → `rm-spike` 执行，退出码/寄存器与 rmsim 一致）。
- **M4 全局地址重定位**：手写 `startup.s + helper.ll(@value 全局变量)` → 链接 → spike-rm 执行，结果 `r21=0x2a(42)`、`r0=0x29`（读到的全局值 41）— AUIPC+addi×3 四指令序列的 lld 重定位正确。
- **rmsim 修复**：`checkMem` 的 `addr+n` 溢出回绕导致负数地址静默越界写堆（UB），改为 `addr > size || n > size-addr`；重建后 `--check-encoding` 300/300。
