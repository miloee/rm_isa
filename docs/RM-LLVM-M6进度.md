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

## 后续(更新)

1. read/open/close/fstat/argv 等系统调用；rmsim 增加 ELF 加载；
2. libc 增强（printf 变参、qsort/stdio 等）与 musl 端口评估；
3. 内核/特权级、异常中断模型（需要 ISA 特权级规范）；
4. 动态链接（GOT/PLT/lazy binding）——远期。
- [x] rmsim ELF 加载（`--elf`），hello ELF 双模拟器差分 PASS（`_tools/m6-hello-elf.sh`）

- [x] argv/envp 初始栈（`--args`），rmsim/spike-rm 差分 PASS（`_tools/m6-argv.sh`）
