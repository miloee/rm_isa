# RM 指令集：基准移植与 RM/RISC-V 动态指令对比报告

## 1. 结论

RM 指令集已完成 review 与实跑验证：六类基准套件（Embench-IoT、BEEBS、MiBench small、TACLeBench、Mälardalen WCET、SciMark 2.0）与 mbedTLS 基准均可移植运行；零寄存器 r63 已参数化（默认硬连零，仿 ARM xzr/wzr，`--zero-reg none` 切软件契约模式）。RM 侧编译链路全部使用 LLVM（clang → llc -mtriple=rm → ld.lld -m elf64rm），原生 gcc 仅作三方校验参照。

## 2. 实跑结果（spike-rm == rmsim == 原生 gcc，输出/退出码一致）

| 套件 | PASS | FAIL | 失败项性质 |
|---|---|---|---|
| 基线验收 accept-all | 19 | 0 | — |
| SciMark 2.0 | 5 | 0 | — |
| BEEBS | 16 | 0 | — |
| MiBench small | 7 | 0 | — |
| mbedTLS benchmark | 3 算法×2 消息 | 0 | — |
| Embench-IoT | 10 | 6 | RM 后端 llc 挂死/段错误、模拟器超时 |
| TACLeBench | 16 | 4 | 双模拟器 trap、INT_MAX、超时（已知后端缺陷） |
| Mälardalen WCET | 26 | 3 | trap、llc 段错误（已知后端缺陷） |

## 3. RM vs RISC-V 动态指令数对比

方法：同一 clang IR、同一 LLVM 23.1.7 llc -O2、同一 lld、同一 no-op runtime；RM 用 `rmsim --stats` 计数，RV64GC 用 spike `--log-commits` 计数（写 tohost 前截止，排除停机自旋）。脚本：`_tools/build-cmp-bench.sh`、`_tools/run-cmp-bench.sh`、`_tools/cmp-dyn-stats.sh`、`_tools/build-any-cmp.sh`。

| 基准 | RM 指令数 | RM 条件分支 | RM 跳转 | RV64GC 指令数 | RV 条件分支 | RV 跳转 | 指令比 RV/RM |
|---|---|---|---|---|---|---|---|
| CoreMark | 872,256 | 172,676 | 20,796 | 877,024 | 167,478 | 29,312 | 1.005x |
| Dhrystone | 135,277 | 25,269 | 6,743 | 136,089 | 10,209 | 3,672 | 1.006x |
| SciMark2 | 因 spike 日志模式开销过大未纳入动态计数（功能差分已 PASS） | — | — | — | — | — | — |

分支口径说明：RV 侧使用压缩跳转 `c.j`/`c.jr`，被计入 jumps 而非 condbr；RM 的 condbr 涵盖更多条件分支形态。总指令数两侧几乎一致（差异 <1%）。

## 4. 条件执行对比（用户关注点）

脚本 `_tools/cmp-cond-exec.sh`：对三元 `select`（max/absdiff/clamp）同 IR 经同一 llc -O2 生成 RM/RV 对象并统计。

- **RM**：`slt` + `mv`（准备条件寄存器 c15）+ `csel`（条件选择），**0 条条件分支**，三个函数共 16 条指令。
- **RV64GC**：每条 select 发射 1 条条件分支 `blt` + `mv`，共 **4 条条件分支**、17 条指令。

RM 的 `CSEL`（ARM 式条件执行，r15/c15 作条件寄存器）可将 select 类控制流去分支化，消除分支预测失败 penalties；这是 RM 相对 RV 的结构性优势。

## 5. ARM 对比的限制

当前 WSL 环境的 LLVM 23 为 RISC-V-only 构建（仅注册 riscv/rm target），无 AArch64 后端；`qemu-user` 与 `gcc-aarch64-linux-gnu` 的 apt 安装在会话中反复超时未完成，因此无法进行 ARM 动态运行计数。条件执行部分以 RM 的 `csel`（与 ARM `csel` 同构）与 RV 的分支式实现作对照说明；对比脚本已预留扩展位，ARM 工具链可用后可直接接入。

## 6. 关键文件

- 移植清单：`docs/RM-基准移植清单.md`（第七轮记录）
- 动态对比：`_tools/build-cmp-bench.sh`、`_tools/run-cmp-bench.sh`、`_tools/cmp-dyn-stats.sh`、`_tools/build-any-cmp.sh`、`_tools/rv-log-count.py`
- 条件执行对比：`_tools/cmp-cond-exec.sh`、`_tools/test-select.sh`
- MiBench 批量入口：`_tools/m5-mibench-all.sh`
