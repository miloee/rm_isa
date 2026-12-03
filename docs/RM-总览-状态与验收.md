# RM 工具链总览：状态与验收命令（2026-12-03 夜）

## 基线与决策

| 项 | 决策/现状 |
|---|---|
| ISA | RM 编码规范 **v1.3.1**（4 位 major：bit0 长度 + 3 位 class，payload 28 位，300 条指令） |
| LLVM | **官方 release `llvmorg-23.1.7`**（✅ 已构建并通过全部验收；23.0.0git 快照保留为可选对照） |
| 模拟器 | **Spike 框架正式模拟器**（✅ `rm-spike`，模块化 12 文件，复用 sim_t/HTIF/ELF）；`rmsim` 为快速 oracle |
| 汇编器 | `RM-Tools/asm.mjs`（v1.3，支持任意 64 位 `li/la`、伪指令/别名） |
| C 编译器 | `RM-Compiler/rmcc.mjs` 已迁移 v1.3（三基准通过） |

## 阶段状态

| 阶段 | 状态 | 证据 |
|---|---|---|
| M1 MC | ✅ | llvm-mc 编码 **300/300**、反汇编往返 **300/300**、伪指令 31/31 |
| M2 CodeGen（整数） | ✅ | `run-llc-{add,branch,mem,loop,call}` **5/5**、`run-llc-global`（全局变量 store/load → lld → spike-rm）**PASS** |
| M3 浮点 lowering | ✅ 首轮 | `run-llc-fp` **11/11**、`run-llc-fp16` **4/4**（f32/f64/f16/bf16，统一寄存器；fmuladd=fmul+fadd） |
| rmcc + 基准 | ✅ | dhrystone（should-be 全对）、CoreMark（**Correct operation validated**，CRC 匹配）、Linpack（**info=0 norm=1.945618**） |
| M4 ELF + lld | ✅ | `check-elf-v13.py`（R_RM_64/PCREL_21/PCREL_ADDR/PCREL_12/ADDR/32 全部正确）+ `check-link-v13.sh`（`ld.lld -m elf64rm` 链接、地址物化补丁、运行输出 OK） |
| 正式 LLVM 23.1.7 | ✅ | `/home/milo/rvv-alt/llvm-official/build-official`（llc/llvm-mc/llvm-readobj/llvm-objdump/llvm-objcopy/ld.lld）；M1 300/300、M2 5/5、M3 11/11+4/4、M4 检查全过 |
| Spike(RM) 模拟器 | ✅ | 模块化 `rm/`（12 文件，复用 Spike sim_t/HTIF/ELF）；差分 **305/305 PASS**；ELF 链路 A/B 通过；22.8 Msteps/s |
| M5 DWARF | ✅ 首轮 | `_tools/m5-dwarf-accept.sh`：DWARF5 CU/行表/子程序/变量；`dwarfdump --verify` No errors；C 源码经通用 IR → RM 对象 → lld → spike-rm 执行 main=6 |
| M5 DWARF/CFI/差分/基准 | ✅ 第十轮 | C 差分套件 **-O0 9/9、-O2 9/9**（含 select/FP select/跳转表 switch）；修复 BL/r16/SP-RA 别名/live-in/RET/SELECT/TargetFrameIndex/截断存储；实现 BR_JT 跳转表（标签差表项 + 间接跳转），-O2 加 `-verify-machineinstrs`；varargs -O0/-O2 全通过 |
| M6 Linux 用户态 | 🔄 第四轮 | 系统调用 ABI（write/exit/brk/read）、hello/libc-lite/ELF/argv/read stdin 全部双模拟器差分通过；详见 docs/RM-LLVM-M6进度.md |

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

## 官方基线验收矩阵（2026-12-03 深夜，全部在 llvmorg-23.1.7 上复跑）

| 检查 | 命令（默认已指向官方构建） | 结果 |
|---|---|---|
| M1 编码 | `python3 _tools/check-encodings-v13.py` | **300/300 PASS** |
| M1 往返 | `python3 _tools/check-roundtrip-v13.py` | **300/300 PASS**（助记符精确） |
| M2 | `run-llc-{add,branch,mem,loop,call}.mjs` | **5/5 PASS**（call r21=43） |
| M3 | `run-llc-fp.mjs` / `run-llc-fp16.mjs` | **11/11** / **4/4 PASS** |
| M2 全局变量 | `run-llc-global.mjs`（llc+ld.lld+spike-rm） | **PASS**（42 往返） |
| M4 目标文件 | `python3 _tools/check-elf-v13.py` | **ALL PASS**（llc 3 个 + llvm-mc 8 个重定位类型正确） |
| M4 链接 | `bash _tools/check-link-v13.sh
bash _tools/m5-lld-extra.sh    # lld -r / --gc-sections / -s` | **ALL PASS**（EM_RM ET_EXEC、地址物化补丁、rmsim 输出 OK） |
| Spike 模拟器差分 | `bash _tools/spike-rm/run-diff-all.sh` | **305/305 PASS** |
| 旧树对照 | 快照 `build-rm`（23.0.0git）仍可显式指定 | 全部同样通过 |

## 官方构建信息

- 版本：LLVM **23.1.7**（tag `llvmorg-23.1.7`，target commit `6532c21545b74e8dbc62183785d397da73e2442e`）；
- 源码：`/home/milo/rvv-alt/llvm-official/llvm-project-23.1.7.src`（tarball sha256 `dad1251b…923c`，TUNA 镜像获取）；
- 构建：`/home/milo/rvv-alt/llvm-official/build-official`（X86;RM + lld，Release，make -j16）；
- 核心补丁：`llvm-target/RM-mc/patches/llvm-official-23.1.7.patch`（Triple/DataLayout/CMake/ELF EM_RM/RM.def/ELF.cpp/ELFObjectFile.h）；
- 重建脚本：`llvm-target/RM-mc/build-official-23.1.7.sh`（目标）与 `build-rm-lld.sh`（含 lld）；
- 源码兼容：`GET_CALLING_CONV_IMPL`（23.1.7 需要）与 `llvm/ADT/Twine.h` include。

## M6 验收命令

```bash
bash _tools/m6-all.sh   # 含 qsort/函数指针回调 (m6-sort.sh)         # 一次跑全部 M6 验收（7 项）
bash _tools/m6-hello.sh        # hello world（spike-rm --syscall）
bash _tools/m6-hello-diff.sh   # rmsim vs spike-rm 平面镜像差分
bash _tools/m6-libc.sh         # libc-lite 差分（输出逐字节一致）
bash _tools/m6-hello-elf.sh    # ELF 用户态差分（rmsim --elf vs spike-rm）
bash _tools/m6-argv.sh         # argv/envp 初始栈差分（--args "alpha beta"）
bash _tools/m6-read.sh         # read(63) stdin echo 差分
bash _tools/m6-file.sh         # openat/read/close 宿主文件差分
```
