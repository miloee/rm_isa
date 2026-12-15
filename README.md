# RM 指令集（RISC-V MILO）

从零设计的一套 **64 位定长 32 位指令集**，目标是能跑 Linux 用户态，核心取向是
**减少跳转**：小段条件逻辑用条件选择（`csel` / `cmov`）完成，而不是产生分支。

三个和主流 ISA 最不一样的地方：

1. **没有标志寄存器，也没有硬连零寄存器。** 条件是普通通用寄存器 `r0`–`r15`
   （同时是条件寄存器 `c0`–`c15`）；零由软件自己维持（编译器保留 `r63`）。
2. **统一寄存器文件。** 64 个 64 位寄存器同时承载整数和全部标量浮点
   （f16/f32/f64），没有独立的 FP 寄存器文件。
3. **64 个通用寄存器**，没有专用寄存器槽位浪费。

> 当前状态：标量卷已完成；LLVM 后端、汇编器、链接器、模拟器、C 运行时可用；
> **特权级、MMU、中断、Linux 内核移植尚未开始**（ABI 已按 M/S/U 三级模型设计）。

## 快速开始

依赖：Linux 或 WSL2，`cmake` ≥ 3.20、`g++`、`python3`、`curl`。首次构建约 30–60 分钟
（LLVM 全量编译）。

```bash
git clone https://github.com/miloee/rm_isa.git
cd rm_isa

bash _tools/fetch-deps.sh          # 1. 下载 LLVM 23.1.7 源码（约 130MB）
bash _tools/build-toolchain.sh     # 2. 打补丁 + 编译 clang/llc/ld.lld + 重建模拟器
bash _tools/smoke-test.sh          # 3. 端到端验证：C → ELF → 模拟器运行
```

也可以直接用 LLVM fork：`miloee/llvm-project` 的 **`rm-isa`** 分支（基于
`llvmorg-23.1.7`，已包含 RM 后端 + lld + clang 集成；与 `llvm-target/RM-mc/`
同源）：

```bash
git clone -b rm-isa https://github.com/miloee/llvm-project.git
```

对照：`git diff llvmorg-23.1.7 rm-isa --stat`（约 84 个文件：RM target 61 个 +
lld / clang / TargetParser 等最小接入改动）。

看到 `SMOKE: PASS` 就说明工具链能用了：

```bash
$RM_BIN/clang --target=rm -O2 hello.c -o hello    # 一条命令直出 ELF
$RMSIM --elf hello --syscall                      # 在模拟器里跑
```

路径都由 `_tools/rm-env.sh` 推导，也可以用环境变量覆盖：
`RM_ROOT` / `LLVM_SRC` / `LLVM_BUILD` / `RM_BIN` / `RMSIM`。

### 只想跑模拟器

模拟器是单文件 C++17，不依赖 LLVM：

```bash
cd RM-Tools/sim && g++ -O2 -std=c++17 -o rmsim sim.cpp
./rmsim --elf prog.elf --syscall
```

## 目录

| 路径 | 内容 |
|---|---|
| `RM-ISA-Manual.adoc` | 标量卷：编程模型、编码、指令分类、ABI、扩展路线 |
| `RM-Encoding-Table.adoc` | 完整编码表，逐条含语义与示例编码 |
| `RM-Test-Vectors.csv` | 编码测试向量（416 条） |
| `docs/RM-ABI-v1.md` | **ABI 规范**：寄存器角色、调用约定、syscall、信号帧、TLS、线程 |
| `docs/RM-ABI-对比评审.md` | **ABI 对比评审**：与 RISC-V / AArch64 / x86-64 / POWER+s390x / LoongArch 逐项对比与问题清单 |
| `llvm-target/RM-mc/` | LLVM 后端（TableGen + CodeGen + MC + lld 移植 + clang 集成） |
| `RM-Tools/sim/` | C++ 功能模拟器 `rmsim`（推荐） |
| `RM-Tools/asm.mjs`, `iss.cjs` | JS 汇编器与 ISS（作为参考实现/oracle） |
| `RM-Compiler/` | C 运行时（libc-lite）、测试用例 |
| `_tools/` | 构建与验收脚本 |

## 工具链组成

| 组件 | 状态 |
|---|---|
| `clang --target=rm` | ✅ C/C++ 直编，一条命令出 ELF |
| `llc -mtriple=rm` | ✅ 完整后端（分支放松、成对访存、条件选择） |
| `llvm-mc -triple=rm` | ✅ 汇编/反汇编，416 条指令编码一致 |
| `ld.lld -m elf64rm` | ✅ 静态链接、静态 PIE、动态重定位 |
| `llvm-ar/nm/size/strings` | ✅ 静态库与 binutils 功能 |
| `rmsim` | ✅ 功能模拟器（Linux 用户态 syscall 差分已验证） |

## 验收

```bash
bash _tools/accept-all.sh --full   # 24 项全量验收
```

嵌入式基准（需先跑 `_tools/bench-fetch-*.sh` 拉取源码）：

```bash
bash _tools/m5-malardalen-llc.sh   # 29/29
bash _tools/m5-tacle-llc.sh        # 20/20
bash _tools/m5-beebs-llc.sh        # 16/16
bash _tools/m5-embench-llc.sh      # 16/16
```

## 已实现的关键设计

- **条件执行。** `csel rd, rs1, rs2, cN` 的条件操作数是 `r0`–`r15` 中任意一个，
  编译器把不同条件的比较结果直接写进不同的 `cN`，没有专用的"条件标志"寄存器，
  也没有单一条件寄存器的串行点。
- **分支放松。** ±2048 字节的短分支越界时自动扩展，不会静默截断。
- **成对访存。** 相邻的 `ld`/`sd` 折叠成 `ldp`/`stp`。
- **软件零寄存器。** `r63` 由进程入口清零、编译代码只读；没有硬件零寄存器，
  这条不变量由 ABI 明确规定各方的义务（见 `docs/RM-ABI-v1.md` 第 2 节）。
- **ABI 标记。** ELF `e_machine = EM_RM = 0xCD52`（0x8000+ 处理器特定区 + `'RM'`），
  `e_flags = 0x301`（ABI v1 | 入口 r63=0 | 硬件浮点，lld 写入；`.o` 暂为 0）；
  `e_flags == 0` 的旧产物按 v0。`_start` 执行 `lu12i r63, 0`。

## 已知缺口

- **特权架构**（M/S 模式、中断、异常向量、MMU/TLB）未实现。
- **信号投递的内核侧**未实现：用户态信号帧布局（`ucontext_t` 688B + `siginfo_t`
  128B，`mcontext_t` = 64 GPR + PC）已定（ABI §8.3），**rmsim 已实现用户态投递**
  （`rt_sigaction`/`rt_sigprocmask`/`rt_sigreturn` + `kill`/`tkill`/`tgkill`，
  `_tools/m10-signal.sh` 验收）；没有内核构造信号帧。
- **原子**：全宽度真原子——32/64 位 `atomicrmw` → `amo*.w/.d`、`cmpxchg` → `cas.w/cas.d`；
  8/16 位 `cmpxchg` → 对齐 32 位 CAS 循环（`cas.w`，不破坏同字邻字节）、8/16 位 `atomicrmw`
  → 带掩码 `amo*.w` 或 CAS 循环；`Sub`/`Nand`/`FAdd` 等 → `cmpxchg` 循环；原子 load/store
  按 ordering 在前后插 `fence`（release 前 / acquire 后 / `acq_rel`·`seq_cst` 两者；
  `monotonic`/`relaxed` 不插）；clang 定义 `__GCC_HAVE_SYNC_COMPARE_AND_SWAP_1/2/4/8`
  （`_tools/m12-abi.sh`、`_tools/m13-abi2.sh` 验收）。内存模型见 `docs/RM-ABI-v1.md` §8.5。
  残留（非阻塞）：`seq_cst` 用前后全屏障（保守、略慢）；子字 RMW 走 CAS 循环。
- **结构体/聚合 ABI**：≤16 字节走 2 个寄存器（返回 r21/r22）、>16 字节按引用 + sret
  （与 RISC-V/AArch64/x86-64/LoongArch 一致；原先是 s390x 式全按引用）。
- **线程的内核侧**未实现：rmsim 已实现 `clone`/`clone3`/`futex`/协作式调度/每线程信号掩码/
  虚拟时钟 + futex 超时/robust list，pthread（create/join、mutex、condvar、barrier、detached、
  pthread_once、robust mutex）可用（`_tools/m11-pthread.sh`、`_tools/m14-rmsim.sh` 验收）；
  限制：无 `fork`/`execve`/`wait4`（多进程模型）、`mprotect`/`munmap` 为空实现（无页保护）、
  无 vDSO（见 ABI §8.4）。
- 动态库里的 **local-exec** 不适用（DSO 的 TLS 偏移由 ldso 在加载时分配）；
  可执行文件/静态链接可用 local-exec；DSO 里请用 global-dynamic 或 initial-exec。
- 向量/矩阵扩展只在编码空间预留（逃逸区 `0x78`–`0x7F`），未定义。
- `long double` 与 `double` 同为 64 位（RM 无原生 f128）；不支持严格浮点
  （无 FP 状态/控制寄存器，`-frounding-math` 会被禁用并告警）。

## 动态链接与 TLS

```bash
bash _tools/m9-dynamic.sh   # 动态可执行 + 自定义 .so（PLT 调用 / GOT 变量）
bash _tools/m8-tls.sh       # __thread（local-exec / initial-exec / global-dynamic / local-dynamic）
bash _tools/m10-signal.sh   # 信号：sigaction/raise/sigprocmask/sigsetjmp（rmsim 信号帧）
bash _tools/m11-pthread.sh  # pthread：create/join、mutex、condvar、barrier、detached
bash _tools/m12-abi.sh      # 原子（cas/amo）与聚合 ABI（<=16B 进寄存器、>16B 按引用/sret）
bash _tools/m13-abi2.sh     # ABI 第三轮：EM_RM=0xCD52/e_flags=0x301、子字原子、fence 顺序
bash _tools/m14-rmsim.sh    # rmsim 第三轮：每线程信号掩码、虚拟时钟/futex 超时、clone3、robust
```

- **PIC**：`-fPIC` 下可抢占的全局地址走 GOT（`R_RM_GOT_PCREL` + `ld`），
  可抢占调用走 PLT（JAL 的 `R_RM_PCREL_21` 在链接时视符号可抢占性变成 PLT 项）。
- **ldso**：musl 的 `libc.so` 就是动态链接器（`-e _dlstart`）；rmsim 通过
  `PT_INTERP` 把它加载到固定基址，`auxv` 提供 `AT_BASE`/`AT_ENTRY`/`AT_PHDR`，
  并支持文件映射 `mmap` + `MAP_FIXED` 以加载 `.so`。
- **TLS**：`R_RM_TLS_TPREL`（TP 相对偏移），`tp = r17`；TLS 位于 `tp` 下方
  （ELF TLS Variant 2，与 musl 的 `!TLS_ABOVE_TP` 布局一致）。
  * **local-exec / 非 PIC initial-exec**：`tp + tprel`（静态链接、可执行文件）。
  * **PIC initial-exec**：`auipc+addi` 取 GOT 槽（`R_RM_TLS_IE_PCREL`），
    `ld` 出 TP 偏移再 `add tp`；静态链接时 lld 把偏移写成常量，共享库
    用 `R_RM_TLS_TPREL` 动态重定位（ldso 的 `REL_TPOFF`）。
  * **global-dynamic / local-dynamic**：`auipc+addi` 取 GOT 的 `{DTPMOD64,
    DTPREL64}` 槽对（`R_RM_TLS_GD_PCREL`），调用 `__tls_get_addr`；共享库
    由 ldso 填 `REL_DTPMOD`/`REL_DTPOFF`（musl `ldso` 已支持），
    静态链接时 lld 直接写模块号 1 + TLS 段内偏移。

## musl 静态库

```bash
bash _tools/fetch-deps.sh          # 下载 musl 1.2.5
bash _tools/m7-musl-static.sh      # 安装 arch/rm 移植 + 构建 libc.a + 链接运行测试
```

`libc.a` 可用的验证：`write` / `printf` / `malloc` / `argv` 都能跑。
`_tools/accept-all.sh` 已把这项作为 M7 阶段纳入。

## 许可证

LLVM 相关代码沿用 LLVM 的 Apache-2.0 WITH LLVM-exception；ISA 文档与其余部分见
仓库内的许可证说明。
