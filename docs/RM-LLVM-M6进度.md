# RM LLVM M6 进度：Linux 用户态（第一轮）

## 已完成

| 里程碑 | 证据 |
|---|---|
| 用户态 hello world（C main + crt0 + write/exit 系统调用） | `_tools/m6-hello.sh`：spike-rm `--syscall` 输出 `hello, RM userland!`，exit 0 |
| 双模拟器差分（rmsim vs spike-rm，平面镜像） | `_tools/m6-hello-diff.sh`：两边输出一致、exit 0 |
| libc-lite（puts/putchar/print_int/print_hex/malloc+brk/strlen/memcpy/memset） | `_tools/m6-libc.sh`：两模拟器输出**逐字节一致**，rc=0 |

## 为运行 C 用户态补齐的编译器能力（本轮修复）

1. **BRCOND 下降**：`&&`/`||`/布尔值分支产生 `ISD::BRCOND`（i1 条件）；改为“条件扩展后与 0 比较”的 `RMISD::BR_CC`。
2. **CONDCODE 跳过**：CondCodeSDNode（dump 为 `ch = setlt`）不是可执行节点，选择器需标记已选择，否则误报/崩溃。
3. **乘法高位**：常数除法强度削减生成 `MULHU/MULHS`，映射到 `mulhu/mulh`。
4. **i8/i16 访存**：`lbu/lb/lhu/lh` 与 `sb/sh`（字符/短整型数组、字符串 C 代码必需）。
5. 默认选择失败改为 `report_fatal_error`（避免 release 构建 `llvm_unreachable` UB 自旋）。

## 系统调用 ABI

见 [RM-ABI-syscall.md](RM-ABI-syscall.md)：ecall，r28=调用号，r21–r23=参数，r21=返回值；已实现 write(64)/exit(93)/brk(214)。

## 全回归（官方 LLVM 23.1.7）

- M1 300/300 + 往返 300/300；
- M2 5/5；M3 11/11 + 4/4；
- M4 目标文件/链接 ALL PASS；M5 C 套件 7/7、DWARF `No errors`；
- M6 hello 与 libc-lite 均通过 rmsim/spike-rm 差分。

## 第二轮：ELF 加载 + ELF 级差分

- `rmsim` 新增 `--elf prog.elf`：解析 ELF64（EM_RM）PT_LOAD 段并加载，设置入口；与 spike-rm 的 ELF 加载路径对齐。
- `_tools/m6-hello-elf.sh`：hello ELF 直接在 **rmsim `--elf`** 与 **spike-rm ELF** 上运行，输出与退出码一致（PASS）。
- 现在用户态验收同时覆盖平面镜像（`--image`）和 ELF（`--elf` / spike-rm ELF）两种加载方式。

## 第三轮：argv/envp 初始栈

- ABI：入口 `_start` 时 sp 指向 `[argc][argv0..argvN][NULL][envp NULL]`（argv[0]="prog"）；
- rmsim 与 spike-rm 均支持 `--args "a b c"` 构建初始栈（spike-rm 侧用逐字节写，修复 8 字节块写覆盖相邻字符串的问题）；
- `_tools/m6-argv.sh`：C 程序 `main(argc, argv)` 打印 argv[1]、返回 argc，两个模拟器输出 `alpha`、退出码 3，**完全一致 PASS**。

## 第四轮：read(63) + MC li 伪指令 bug 修复

- 两个模拟器实现 `read(63)`（fd=0 stdin）：C 程序读 stdin 并 echo；`_tools/m6-read.sh` 中 rmsim 与 spike-rm **输出与退出码一致 PASS**。
- **修复 MC 层真实 bug**：`li rd, imm` 对小常量走捷径 `addi rd, r0, imm`，但 RM 的 r0 不是硬连线零（统一 64 寄存器模型，r0 可写），r0 被程序使用后 li 得到错误值（表现为 ecall 系统调用号错乱、-ENOSYS 死循环）。现在 li 始终用 `lu12i rd, 0` 建立零基址再 addi；M1 伪指令检查仍 31/31。

## 第五轮：openat/close/lseek（宿主文件映射）

- 两个模拟器增加 fd 表：`openat(56)` 打开宿主文件（flags 0/1/2 → rb/wb/r+b，fd 从 3 起），`close(57)`、`lseek(62)`，read/write 支持 fd 表；
- 系统调用参数扩展到 r21–r26；
- `_tools/m6-file.sh`：C 程序用 argv[1] 打开宿主文件、读出并 echo，rmsim 与 spike-rm 输出一致（`file content via RM userland`）、退出码 29（长度&0x7f）**PASS**。

## M6 验收汇总

`bash _tools/m6-all.sh` 一次跑 7 个用户态验收脚本（hello/差分/libc/ELF/argv/read/file），全部 PASS：

```
PASS m6-hello.sh      RESULT: PASS (userland write syscall works)
PASS m6-hello-diff.sh RESULT: PASS (rmsim/spike-rm userland differential)
PASS m6-libc.sh       RESULT: PASS (libc-lite differential identical)
PASS m6-hello-elf.sh  RESULT: PASS (ELF userland differential identical)
PASS m6-argv.sh       RESULT: PASS (argv stack identical on rmsim and spike-rm, argc=3)
PASS m6-read.sh       RESULT: PASS (read/echo identical on rmsim and spike-rm)
PASS m6-file.sh       RESULT: PASS (openat/read/close host file identical on both simulators)
==== M6 scripts: PASS=7 FAIL=0 ====
```

## 后续(更新)

1. read/open/close/fstat/argv 等系统调用；rmsim 增加 ELF 加载；
2. libc 增强（printf 变参、qsort/stdio 等）与 musl 端口评估；
3. 内核/特权级、异常中断模型（需要 ISA 特权级规范）；
4. 动态链接（GOT/PLT/lazy binding）——远期。
- [x] rmsim ELF 加载（`--elf`），hello ELF 双模拟器差分 PASS（`_tools/m6-hello-elf.sh`）

- [x] argv/envp 初始栈（`--args`），rmsim/spike-rm 差分 PASS（`_tools/m6-argv.sh`）

- [x] read(63) 系统调用（stdin），rmsim/spike-rm 差分 PASS（`_tools/m6-read.sh`）
- [x] 修复 li 伪指令使用 r0 当零寄存器的问题

- [x] openat/close/lseek（宿主文件 fd 表），`_tools/m6-file.sh` 双模拟器差分 PASS
