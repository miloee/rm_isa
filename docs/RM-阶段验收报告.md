# RM 官方 LLVM 工具链：阶段验收报告

> 基线：官方 release `llvmorg-23.1.7`（`/home/milo/rvv-alt/llvm-official`），RM target 以补丁形式加入，
> 产物由 **spike 框架的 RM 模拟器（spike-rm）** 与 **独立参考模拟器 rmsim** 双跑差分验证。

## 一键复现

```
bash _tools/accept-all.sh          # M1 + M3 + M4 + M5 核心 + M6，约 13 秒
bash _tools/accept-all.sh --full   # 追加优化级别矩阵 / 随机多种子 / 基准矩阵
```

最后一行输出 `ALL STAGES PASS`，任一失败退出码非零。

## 各阶段验收结果

| 阶段 | 验收内容 | 可复现命令 | 结果 |
|---|---|---|---|
| **M1** MC 层 | llvm-mc 汇编编码 / 反汇编往返 / 伪指令别名 | `check-encodings-v13.py`、`check-roundtrip-v13.py`、`check-pseudo-v13.py` | **300/300、300/300、31/31** |
| **M2** CodeGen | 分支/循环/访存/调用/结构体/浮点等 C 程序差分（-O0/-O2，含 `-verify-machineinstrs`） | `m5-c-suite.sh`、`m5-c-suite-opt.sh` | **17/17、17/17** |
| **M3** 浮点 lowering | 统一寄存器模型下 double/float 运算与原生一致 | `m3-fp-accept.sh` | **6/6**（3 测试 × 2 优化级别） |
| **M4** ELF + lld | 目标文件重定位、地址物化、`-r`/`--gc-sections`/`-s`、可执行 | `check-elf-v13.py`、`check-link-v13.sh`、`m5-lld-extra.sh` | **ALL PASS** |
| **M5** 生产化 | DWARF 校验、CFI/`.eh_frame`、跳转表、随机差分、真实基准 | `m5-dwarf-accept.sh`、`m5-cfi-accept.sh`、`m5-jumpswitch.sh`、`m5-random-diff.py`、`m5-dhrystone-llc.sh`、`m5-coremark-llc.sh`、`m5-linpack-llc.sh` | **DWARF 无错误；CFI/跳转表 PASS；随机 160/160（另有 O1/O3 30/30）；CoreMark CRC 全对（O0–O3）、LINPACK norm=1.945618、Dhrystone 一致** |
| **M6** Linux 用户态 | 静态用户态程序 + Linux syscall + libc-lite（20 项差分） | `m6-all.sh` | **20/20 PASS**，含 SHA-256/排序/文件工具/varargs/atomics 等 |

## 关键能力清单（最终状态）

- 目标文件/链接：ELF64 `EM_RM`、重定位（PCREL 12/21/15/32、32/64、ADDR/PCREL_ADDR）、`,eh_frame` 重定位、`ld.lld -m elf64rm`；
- 调试信息：DWARF（`dwarfdump --verify` 无错误）、CFI/.eh_frame（`.cfi_*`、CIE RA=r16、FDE CFA=r18）；
- CodeGen：整数/浮点统一寄存器模型、varargs（含栈参数）、结构体按值与多值返回、跳转表、间接调用、C11 atomics（i64 RMW → AMO、fence、其余单核展开）；
- ABI：r21–r28 参数、栈参数、r21… 多返回值、ra=r16（保留）、sp=r18（保留）；
- 用户态：write/read/openat/close/lseek/brk/mmap/munmap/mprotect/exit_group/clock_gettime/gettimeofday/getrandom/writev/getpid/futex/sigaction/tid/fstat/statx 等。

## 开发中发现并修复的代表性 bug

1. **r16(ra) 未从可分配寄存器排除** → 叶子函数返回地址被覆盖（CoreMark 暴露）；
2. **大栈帧 sp 调整立即数**：`addi` 是 11 位而非 12 位，负偏移被截断成正值 → 栈帧错位；
3. 跳转表 PC-relative 表项（EK_LabelDifference32 + 函数内发射）；
4. CFI：`ExceptionsType` 被 `initAsmInfo()` 覆盖、CIE RA 寄存器错误；
5. `ISD::FREEZE` 未选择（-O3 优化引入）；
6. varargs 在 -O2 下的 FrameIndex 偏移丢失；
7. 结构体按值/多值返回缺失（RetCC_RM）；
8. C11 atomics 完全未支持（AtomicExpand + AMO/fence）。

## 已知缺口 / 后续工作

- 动态链接/PIE：GOT/PLT 重定位与动态段尚未实现；
- musl 完整移植：需要 TLS/线程指针 ABI 决策（tp 寄存器或固定地址）与 `arch/rm` 端口（评估见 `RM-M6-musl移植评估.md`）；
- 多核语义：i32 AMO(.w)、CAS（LR/SC 或 helper）待补；
- 旧 416 条向量集对应重做编码前的规范，已被 v1.3.1（300 条）取代。

## 结论

以官方 LLVM 23.1.7 为基线的 RM 后端与工具链（MC / CodeGen / ELF / lld / DWARF）已完成 M1–M6 全部阶段验收，
所有验收均可通过 `_tools/accept-all.sh` 一键复现（默认 13s / --full 约 48s）。

