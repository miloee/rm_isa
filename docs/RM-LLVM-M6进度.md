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


## 第四轮：栈参数 + 变参函数（printf 风格）

### 后端实现

| 项目 | 内容 | 位置 |
|---|---|---|
| 栈参数（callee） | 第 9 个及以后参数位于 "进入时 sp + 8*(k-8)"：`CreateFixedObject(8, LocMemOffset)` + 从固定对象 load；`eliminateFrameIndex` 加上 StackSize 得相对当前 sp 偏移 | `RMISelLowering.cpp` `LowerFormalArguments` |
| 栈参数（caller） | `CCInfo.getStackSize()` → `CALLSEQ_START/END`；出栈参数 store 到 sp+0/sp+8/…（地址 add(base,const) 折叠进访存立即数） | `LowerCall` |
| 调用帧 | 保留栈帧模型：序言一次性下移整帧（含 `MaxCallFrameSize`），`ADJCALLSTACKDOWN/UP` 只用于 PEI 记账 | `RMFrameLowering::eliminateCallFramePseudoInstr` |
| 参数寄存器隐式使用 | 调用指令把实际使用的 r21–r28 作为隐式 use（修复 FastRA 删除参数 COPY 的旧 bug） | `LowerCall` + `RMISelDAGToDAG` |
| `va_start` / `va_arg` | va_list = `void*` 游标；变参函数把未用的 r<k>..r28 保存到**紧贴进入时 sp 下方**的隐藏区，游标 +8 可从寄存器槽无缝走进调用者的栈参数 | `LowerVASTART/LowerVAARG` |
| `va_end` | VAEND → Expand（chain 直通）；VACOPY → Expand（未实现） | 构造器 |

### va_list 布局（详见 [RM-ABI-syscall.md](RM-ABI-syscall.md)）

```
  进入时 sp -+-- 高地址
            |  调用者栈参数 0        (= 进入时 sp + 0)
  进入时 sp -+  <- 最后一个寄存器槽 +8 正好落在这里
            |  r28 (若命名参数没用)   [进入时 sp - 8]
            |  ...
            |  r<k>                   [进入时 sp - SaveSize]
  保存区基址 -+-- 低地址             <- va_start 写入 *ap 的游标
```

`k` = 命名参数占用的参数寄存器个数，`SaveSize = 8*(8-k)`；k=8 时游标直接指向第一个
栈上变参。槽宽 8 字节，`va_arg` 推进 +8；i32/f32 读槽的低 4 字节。

### 测试

- `RM-Compiler/tests/m6/libc.c`：新增 `print_str` / `print_uint` / `rm_printf`
  （`%d %x %s %c %ld %lx %lu %%`）；
- `RM-Compiler/tests/m6/varargs.c` +
  [`_tools/m6-varargs.sh`](../_tools/m6-varargs.sh)：
  - `sum11`：11 个 long 参数（8 寄存器 + 3 栈参数，caller/callee 两侧）；
  - `mix10`：10 个 int 参数（提升为 i64 槽）；`ptr_arg`：指针宽度栈参数；
  - `vsum3` / `vsum8` / `vsum9`：游标起点 k=3、k=8（无命名栈参）、k=8（有命名栈参）三种情况；
  - `mix_vararg` / `dmix`：int/long/char*/double 混合变参；
  - `rm_printf`：6 种转换 + 11 个可变参数（跨越"寄存器 → 栈"边界）。

rmsim 与 spike-rm 输出**逐字节一致且等于期望文本**，退出码 0：

-O2 版本 `_tools/m6-varargs-opt.sh`（clang -O2 + `llc -O2`）同样 PASS；
-O2 下曾因"访存地址折叠丢掉 FrameIndex 常量偏移"把 `c = va_arg(ap,int)` 读成 slot0，
修复见下文"O2 地址折叠修复"。

```
M6 varargs: begin
sum11 = 506
mix10 = -5
ptr_arg = 304
vsum3 = 1222
vsum8 = 128
vsum9 = 340
mix_vararg = 1157
dmix = 3ff8000000000064
fmt: -42 beef RM Z
long: -1234567890123 deadbeefcafe 18446744073709551615
regs->stack: 11 22 33 44 55 66 77 88 99 110 121
mix: 1 two 3 4 5 six 7 8 9 a 11
percent: 100% done
M6 varargs: end
RESULT: PASS
```

### 顺带修复的旧后端缺陷

1. **参数寄存器 COPY 被 FastRA 删除**：调用指令把 r21–r28 写在 `Defs`（调用破坏）里却
   没有声明使用，-O0 的 FastRA 把"写参数寄存器"的 COPY 当死定义删除；当一个值同时喂两个
   参数寄存器时（`rm_write(1,"\n",1)` 的 fd/len 都是常数 1）必现，导致 libc 的
   putchar/换行输出全部丢失（M6 libc 此前"两模拟器一致"但其实没打印出数字）。
   修复：调用指令带参数寄存器隐式使用。
2. **i8/i16 截断存储无法选择**：`char` 变量的 `store i8` 走截断存储，旧选择器放弃节点
   导致 store 被静默丢弃；修复为直接选 `sb/sh`（天然截断）。
   两项修复后 `m6-libc` 输出变成真正正确的
   `puts/12345/-678/deadbeef`（原来只剩字符串）。

### O2 地址折叠修复（2026-12-04 凌晨第二轮）

-O2 下 `_tools/m6-varargs-opt.sh` 曾把 `mix_vararg` 算成 1145（期望 1157）。原因：
`-O2` 的 DAG 把 `va_start` 存进 va_list 的游标 store-to-load 转发成保存区
`FrameIndex(slot0)` 地址，于是 `c = va_arg(ap,int)` 的地址 `%3+24` 在选择器里被折叠成
"FrameIndex + 24"，而旧的 FrameIndex 分支把帧索引放进访存立即数域时**丢掉了 +24**，c 读回
slot0（a 的槽）。（i32 SEXTLOAD 选 `lw` 的修复解决了符号扩展，但地址错误仍在。）

修复：`RMISelDAGToDAG.cpp` 抽出 `MaterializeMemOperands(Base, ImmOff, Size)`：
- FrameIndex + 偏移 0：立即数域放帧索引、基址 r18（1 条指令，同原来）；
- FrameIndex + 非零偏移：先 `addi rt, r18, %frameindex` 物化对象地址，再把偏移放进
  立即数域（2 条指令），**偏移不再丢失**；
- 偏移超出符号 12 位（按访问宽度缩放）或不是访问宽度整数倍：物化常量 + `add`；
- 非 FrameIndex 基址：立即数合法就折叠，否则同样物化常量 + `add`（此前会截断编码）。

验收输出（-O2，rmsim 与 spike-rm 一致，rc=0）：

```
mix_vararg = 1157
dmix = 3ff8000000000064
...（其余行与 -O0 相同）
RESULT: PASS (varargs + stack args：rmsim == spike-rm == expected, exit 0)
```

## 全回归（第四轮后，官方 LLVM 23.1.7）

| 套件 | 结果 |
|---|---|
| M1 编码 | 300/300 |
| M1 往返 | 300/300 |
| M2 llc add/branch/mem/loop/call | 5/5 PASS |
| M3 FP / FP16 | 11/11 PASS、4/4 PASS |
| M4 ELF 目标文件 / 链接 | ALL PASS |
| M5 C 差分套件 | 7/7 PASS |
| M6 用户态脚本（`_tools/m6-all.sh`，含新增 varargs） | 8/8 PASS |
| M6 varargs -O0 / -O2 | PASS / PASS（`m6-varargs.sh`、`m6-varargs-opt.sh`） |
| M5 C 差分 -O0 / -O2（`-verify-machineinstrs`） | 8/8、8/8 |
| M1 编码 / 往返 / 伪指令 | 300/300、300/300、31/31 |
| M4 ELF 目标文件 / 链接 | ALL PASS |

## 后续(更新)

1. read/open/close/fstat/argv 等系统调用；rmsim 增加 ELF 加载；
2. libc 增强（printf 变参、qsort/stdio 等）与 musl 端口评估；
3. 内核/特权级、异常中断模型（需要 ISA 特权级规范）；
4. 动态链接（GOT/PLT/lazy binding）——远期。
- [x] rmsim ELF 加载（`--elf`），hello ELF 双模拟器差分 PASS（`_tools/m6-hello-elf.sh`）

- [x] argv/envp 初始栈（`--args`），rmsim/spike-rm 差分 PASS（`_tools/m6-argv.sh`）
- [x] 栈参数（第 9 个起走栈）+ 变参函数 printf（va_list 游标 + 隐藏寄存器保存区），
      rmsim/spike-rm 输出与期望文本完全一致 PASS（`_tools/m6-varargs.sh`）

- [x] read(63) 系统调用（stdin），rmsim/spike-rm 差分 PASS（`_tools/m6-read.sh`）
- [x] 修复 li 伪指令使用 r0 当零寄存器的问题

- [x] openat/close/lseek（宿主文件 fd 表），`_tools/m6-file.sh` 双模拟器差分 PASS
## M6 第七轮：qsort/strcmp/函数指针回调（2026-12-04 凌晨）

libc-lite 增加 `strcmp`/`strcpy`/`qsort`（插入排序实现，行为确定便于差分），新增用户态测试 `sorttest.c`：

- 字符串数组按 `strcmp` 排序并通过 `puts` 输出；
- 整数数组按自定义比较函数排序并打印；
- 两个比较函数都以**函数指针**形式传给 `qsort`（间接调用 + 回调）。

验收 `_tools/m6-sort.sh`：rmsim 与 spike-rm 输出逐字节相同、退出码 0、且与期望排序结果完全一致；
加入 `_tools/m6-all.sh` 后 M6 汇总 **9/9 PASS**。

## M6 第八轮：文件统计 + 排序工具（wc/sort 雏形，2026-12-04 凌晨）

新增用户态工具 `wctool.c`：`openat` 打开宿主文件 → `read` 读入 → 统计行/词/字符数 → 用 `qsort`+`strcmp`
把单词按字典序排序 → `puts` 输出。`syscalls3.s` 补充 `rm_brk`（libc `malloc` 依赖）。

验收 `_tools/m6-wc.sh`（加入 `m6-all.sh` 后 M6 汇总 **10/10 PASS**）：

```
lines=3 words=5 chars=31
alpha / bravo / charlie / delta / echo
RESULT: PASS (file stats + qsort: rmsim == spike-rm == expected)
```

## M6 第九轮：行排序/去重工具（2026-12-04 凌晨）

新增 `linetool.c`：`openat`/`read` 读取文件 → 按 `\n` 切分行 → `qsort`+`strcmp` 排序 → 输出去重后的行与统计。

验收 `_tools/m6-lines.sh`（M6 汇总 **11/11 PASS**）：

```
apple / banana / cherry / pear
lines=7 uniq=4
RESULT: PASS (line sort/uniq: rmsim == spike-rm == expected)
```

## M6 第十轮：子串搜索工具（grep 雏形，2026-12-04 凌晨）

新增 `greptool.c`：`openat`/`read` 读文件 → 按行切分 → libc `strstr` 子串匹配 → 输出 `行号: 匹配行` 与匹配数。
libc 增加 `strstr`。

验收 `_tools/m6-grep.sh`（M6 汇总 **12/12 PASS**）：

```
1: the quick brown fox
2: jumps over the lazy dog
3: the end
matches=3
RESULT: PASS (grep substring: rmsim == spike-rm == expected)
```

（`--args` 是一个以空格分隔的字符串，多参数测试写成 `--args "file pat"`。）

## M6 第十一轮：argv 数字解析 + 多文件拼接（2026-12-04 凌晨）

- libc 增加 `strtol`（支持 0x 十六进制/八进制/十进制）；
- `addtool.c`：从 argv 解析两个数（`0x1f`、`42`）→ 计算和 → 打印十进制与十六进制；
- `cattool.c`：循环打开 argv 中的多个文件并拼接输出（cat 雏形）。

验收（M6 汇总 **14/14 PASS**）：

```
a=31 b=42 sum=73 hex=49      (m6-calc.sh)
alpha / beta                  (m6-cat.sh)
RESULT: PASS (strtol/hex formatting: rmsim == spike-rm == expected)
RESULT: PASS (multi-file cat: rmsim == spike-rm == expected)
```

## M6 第十二轮：snprintf 格式化（va_list 转发）（2026-12-04 凌晨）

libc 增加 `vsnprintf`/`snprintf`（`%d/%ld/%u/%x/%s/%c/%%` + 宽度/补零 + 截断），
新测试 `fmttool.c` 用 snprintf 构造字符串后 `puts` 输出，同时覆盖 **va_list 作为参数转发**。

验收（M6 汇总 **15/15 PASS**）：

```
val=42 tail=ok
hex=001f char=Z num=-1234
truncat                       # cap=8 截断
RESULT: PASS (snprintf formatting: rmsim == spike-rm == expected, exit 39)
```

## M6 第十三轮：错误路径测试 + musl 移植评估（2026-12-04 凌晨）

- 新增 `errtool.c` 与 `_tools/m6-err.sh`：覆盖 open 不存在的文件（返回负值→退出码 2）、缺参数（退出码 1）、正常短读；两种模拟器输出/退出码一致（M6 汇总 **16/16 PASS**）。
- 新增文档 **[RM-M6-musl移植评估.md](RM-M6-musl移植评估.md)**：盘点现状与 musl 依赖差距，实测确认 **LLVM 后端尚未选择 C11 atomic 节点**（`AtomicLoadAdd` cannot select），这是 musl 移植的硬阻塞；给出阶段 A（atomics lowering + syscall 扩展）/B（静态 musl）/C（动态链接）路线与工作量估计，以及 tp 寄存器、CAS 语义两个需决策的 ISA/ABI 事项。

## M6 第十四轮：C11 atomics 用户态验证（2026-12-04 凌晨）

llc 现在能编译 C11 atomics（IR 级 NotAtomic 展开，见 M5 第十七轮）。新增 `atomictool.c`：

- `__atomic_fetch_add`（int 与 long）；
- `__atomic_compare_exchange_n`（成功/失败路径、expected 回写）；
- `__atomic_load_n`/`__atomic_store_n`。

验收 `_tools/m6-atomic.sh`（M6 汇总 **17/17 PASS**）：

```
counter=15 / big=123 / counter=99 expected=99 ok=3 / stored=77
RESULT: PASS (C11 atomics via NotAtomic expansion: rmsim == spike-rm == expected)
```

## M6 第十五轮：i64 atomic RMW → AMO 指令（2026-12-04 凌晨）

atomictool 扩展 i64 的 fetch_and/fetch_or/fetch_xor/atomic_exchange；llc 对 i64 RMW 现在直接生成 AMO 指令：

```
amoadd.d / amoand.d / amoor.d / amoxor.d / amoswap.d（各 1 条）
RESULT: PASS (C11 atomics: i64 AMO + i32 NotAtomic, rmsim == spike-rm == expected)
```

M6 汇总保持 **17/17 PASS**。

## M6 第十六轮：atomic fence 用户态验证（2026-12-04 凌晨）

atomictool 加入 `__atomic_thread_fence(__ATOMIC_SEQ_CST)` 与 `__atomic_signal_fence(__ATOMIC_ACQUIRE)`；llc 现在生成 `fence` 指令，双模拟器输出一致。

## M6 第十七轮：扩展模拟器 syscall 层（2026-12-04 凌晨）

为 musl 静态启动准备，rmsim 与 spike-rm **同步**实现以下 Linux 风格 syscall（riscv 编号）：

| 号 | 调用 | 实现 |
|---|---|---|
| 222 | mmap | 4MB 起的 bump 分配区（零填充）；rmsim 内存从 1MB 扩到 16MB 与 spike-rm 对齐 |
| 215/226 | munmap/mprotect | 返回 0 |
| 94 | exit_group | 停机，退出码 = r21 & 0xff |
| 113 | clock_gettime | 时间戳写 0 |
| 169 | gettimeofday | 同上 |
| 278 | getrandom | 确定性字节 `i*37+11`（便于差分） |
| 66 | writev | 逐 iovec 写 fd |
| 172 | getpid | 1 |

新增 `syscalls4.s`（汇编包装）与 `systool.c`（mmap 写字符串 + writev + clock_gettime + getrandom + getpid + exit_group）。

验收 `_tools/m6-sys.sh`（M6 汇总 **18/18 PASS**）：

```
mmap-ok / writev-ok / ts=0,0 / rnd=11 48 85 122 / pid=1, exit 7
RESULT: PASS (mmap/writev/clock_gettime/getrandom/getpid/exit_group identical on both simulators)
```

## M6 第十八轮：musl 启动相关 syscall（2026-12-04 凌晨）

rmsim 与 spike-rm 继续同步实现 musl 启动会用到的系统调用：

| 号 | 调用 | 行为 |
|---|---|---|
| 96 | set_tid_address | 返回 tid=1 |
| 98 | futex | 单线程直接返回 0 |
| 134/135/139 | rt_sigaction / rt_sigprocmask / rt_sigreturn | 返回 0 |
| 80 | fstat | 写 128 字节零，返回 0 |
| 291 | statx | 写 256 字节零，返回 0 |
| 174-177 | getuid/euid/gid/egid | 0 |
| 124 | sched_yield | 0 |
| 115 | clock_nanosleep | 0 |
| 216 | mremap | -ENOSYS（让 musl 走回退路径） |

验收 `_tools/m6-sys2.sh`（M6 汇总 **19/19 PASS**）：

```
tid=1 uid=0 futex=0 sig=0 yield=0 nsleep=0 fstat=0:0 statx=0:0 mremap=-38
RESULT: PASS (musl startup syscalls identical on both simulators)
```

## M6 第十九轮：真实程序 SHA-256（2026-12-04 凌晨）

新增 `sha256tool.c`：自包含 SHA-256 实现（消息调度 + 压缩函数 + 填充），用 `snprintf("%02x")` 输出摘要。
经 **llc -O2** 编译、链接 libc-lite 后在双模拟器上运行，与标准测试向量逐字节一致：

```
abc:   ba7816bf8f01cfea414140de5dae2223b00361a396177a9cb410ff61f20015ad
long:  248d6a61d20638b8e5c026930c3e6039a33ce45964ff2167f6ecedd419db06c1
empty: e3b0c44298fc1c149afbf4c8996fb92427ae41e4649b934ca495991b7852b855
RESULT: PASS (SHA-256 real program: rmsim == spike-rm == known vectors)
```

M6 汇总 **20/20 PASS**（accept-all 全套仍 PASS=19 个套件、FAIL=0）。
