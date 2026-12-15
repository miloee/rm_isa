# RM ABI v1

> 状态：**草案，已按 M/S/U 三级特权模型设计**。本文只规定 **U 模式可见**的契约
> （寄存器角色、调用约定、syscall、信号帧、TLS、ELF 标记）。S/M 模式如何实现
> 与本文无关——syscall ABI 是用户态与内核之间的约定，不依赖特权架构先落地。
>
> 已实现部分在各节里标注；未实现的是 ABI 先定、代码后补。

## 0. 三条前置事实

1. **RM 没有硬件零寄存器。** 64 个通用寄存器全是普通寄存器，没有任何一个是
   硬连零的。所有"零"都必须由软件自己建立和维护。
2. **统一寄存器文件。** 整数和全部标量浮点（f16/f32/f64）共用同一组 64 个
   64 位寄存器，没有独立的 FP 寄存器文件。
3. **指令定长 32 位**，寄存器编号 6 位，条件字段 4 位。

## 1. 寄存器角色

| 寄存器 | 角色 | 跨调用 | 备注 |
|---|---|---|---|
| r0–r7 | 参数 / 临时 | 调用者保存 | 同时是条件寄存器 c0–c7 |
| **r8–r14** | **callee-saved** | 被调用者保存 | |
| r15 | 临时 | 调用者保存 | 曾是唯一条件传送寄存器，ABI v1 起回归通用池 |
| **r16 (ra)** | 链接寄存器 | **调用者保存** | `jal r16` 写入；返回地址由 callee 存栈 |
| **r17 (tp)** | **线程指针** | **不破坏** | 编译器保留，内核/线程库维护 |
| **r18 (sp)** | 栈指针 | — | 不进可分配寄存器类 |
| **r19** | callee-saved | 被调用者保存 | |
| r20 | 临时 | 调用者保存 | |
| **r21–r28** | **参数 / 返回值** | 调用者保存 | 整数与全部浮点共用，溢出走栈 |
| **r29–r36** | **callee-saved** | 被调用者保存 | |
| r37–r52 | 临时 | 调用者保存 | |
| **r53** | 帧调整 scratch | — | 编译器保留（大帧 SP 调整用） |
| r54–r62 | 临时 | 调用者保存 | |
| **r63** | **软件零寄存器** | **不破坏** | 见第 2 节 |

callee-saved 合计 **16 个**（r8–r14、r19、r29–r36）+ sp。

**条件寄存器 c0–c15 就是 r0–r15。** 因为两者是同一物理寄存器，所以这 16 个
寄存器既能当普通数据寄存器，也能零代价作为 `csel/cmov/cseli` 的条件操作数。
编译器据此把不同条件分散到不同 cN，而不是全部塞进一个寄存器。

## 2. 软件零寄存器 r63

**没有任何硬件保证 r63 是 0。** 它是编译器保留的寄存器，其"恒为零"是**软件
不变量**，由下面这几条共同维持：

| 谁 | 义务 |
|---|---|
| 进程入口（`_start`/crt0） | **必须**执行 `lu12i r63, 0` 后再进入编译代码 |
| 编译代码 | 只读 r63，**永不写**（寄存器分配器把它标为保留） |
| 内核：syscall | **必须**保留 r63（上下文切换整组 GPR 都存，天然满足） |
| 内核：信号 | 同上，r63 存进信号帧并原样恢复 |
| 手写汇编 | 可把 r63 当普通寄存器用，但**返回编译代码前必须恢复为 0** |

违反这条契约的后果是静默算错（"零比较"其实在跟非零值比），不会触发任何陷阱。

> 现状：`_tools/` 里 24 个启动序列与 `RM-Compiler/tests/m6/crt0*.s` 已全部
> 加上 `lu12i r63, 0`。此前它们都没清零，测试能过只是因为模拟器把寄存器
> 初始化成 0——真机上这就是隐患。

## 3. 调用约定（CC_RM）

| 项 | 约定 |
|---|---|
| 前 8 个标量参数 | r21…r28，整数/指针/f16/f32/f64 共用；f16/bf16/f32/f64 放 GPR 低位（高 bits 未定义） |
| 第 9 个起 | 调用者栈，`sp+0, sp+8, …`，每槽 8 字节、8 字节对齐 |
| 窄整数 | i8/i16 按源码类型扩展；**i32 在寄存器里恒为符号扩展**（高 32 位 = bit31，调用者负责） |
| `__int128` | 占连续 2 个参数寄存器（低 64 位在低号寄存器）；返回 r21(低)/r22(高) |
| 返回值 | r21；第二返回值 r22 |
| 聚合（结构体/联合体/复数） | **≤16 字节进 2 个寄存器**（≤8B 占 1 个，>8B 占 2 个；返回 r21/r22）；**>16 字节按引用**（`byval` 指针占 1 个参数寄存器），返回走隐藏 sret 指针（占 r21），见下 |
| varargs | 实参走 r21…r28 + 寄存器保存区；`va_list` 是**单个指针**（指向下一个参数；保存区之后接栈溢出区） |
| 栈方向 | 向下增长 |
| 栈对齐 | **16 字节**（进程入口与每次调用边界；叶函数也保持 16） |
| 帧指针 | 无（省略） |
| red zone | 无：叶函数也不得在 sp 之下写数据 |

说明（与实现一致；与 RV/ARM/x86-64/POWER/s390x/LoongArch 的对照见
[`RM-ABI-对比评审.md`](RM-ABI-对比评审.md) §3）：

* **聚合（结构体/联合体/复数）**：≤16 字节的聚合按整数位型传——大小 ≤8 字节用 1 个寄存器
  （i8…i64），>8 字节用 2 个寄存器（16 字节对齐的用 i128，否则 `[2 x i64]`）；返回同样
  走 r21（1 个）或 r21+r22（2 个）。>16 字节的聚合按引用：实参是 `byval` 指针（占 1 个
  参数寄存器），返回值走隐藏 sret 指针（占 r21，其余参数顺延）。因为统一寄存器文件，聚合
  不需要"HFA/整数-浮点"分类，全部当整数位型即可（RISC-V/AArch64 要分类）。与 RISC-V/
  AArch64/x86-64/LoongArch 的"≤16B 进寄存器"一致；s390x 是全部按引用。
  * 实现：clang 的 `RMABIInfo`（`clang/lib/CodeGen/Targets/RM.cpp`，由
    `M7/apply-clang-rm.py` 安装）；空结构体不占参数；C++ 非平凡拷贝/析构的记录仍按引用。
* **varargs / `va_list`**：实参（含变参）照常走 r21…r28，被调用者在序言把参数寄存器溢出到
  寄存器保存区；`va_list` 是**单个指针**（`__builtin_va_list` 在 clang 是
  `VoidPtrBuiltinVaList`），指向"下一个参数"：保存区内按序，之后接栈上溢出区。与 **ARM32
  AAPCS** 同构；因为 FP 也在 GPR 里，不需要独立的 FP 保存区/偏移字段（RISC-V/AArch64/
  LoongArch/x86-64/POWER/s390x 的 va_list 都是多字段结构）。变参默认提升按 C 标准
  （`float` → `double` 等）。变参里的聚合：≤16B 直接占保存区的 1/2 个槽；>16B 传指针
  （占 1 个槽），`va_arg` 按此解引用（与 RISC-V 的 `IsIndirect` 规则一致）。
* **`__int128`**：实测 r21=低、r22=高；第二参数 r23/r24；返回 r21/r22（与 RV/x86-64/
  POWER/LoongArch 一致）。16 字节对齐（DataLayout `i128:128`），依赖栈 16 字节对齐。
* **对齐**：`long`/指针 8 字节，`__int128` 16 字节；`max_align_t` = 16
  （`SuitableAlign=128`）。

## 4. syscall 契约

**触发**：`ecall`

| 项 | 约定 |
|---|---|
| 系统调用号 | **r28** |
| 参数 | **r21–r26**（最多 6 个，更多走指针） |
| 返回 | **r21**（64 位）；错误时 r21 = `-errno`（-4095…-1）；**不设第二返回值** |
| 编号空间 | 沿用 Linux asm-generic 编号（同 RISC-V/AArch64/LoongArch：write=64、exit=93、read=63、openat=56、close=57、lseek=62、brk=214…） |

### 内核的保留义务

> **syscall 返回时，除 r21 之外的所有寄存器必须与进入时相同**（含 r22、r27/r28、tp、sp、r63）。

这包括全部 callee-saved、sp、tp、r63。内核内部用哪些 scratch 是内核自己存栈
的事，与用户态无关。

这条契约让用户态的 syscall 包装只需要声明 `r21` 被破坏，不必在每次 syscall
前把活值落栈。musl 的 `arch/rm/syscall_arch.h` 就是按这个假设写的。

对照：RISC-V（a0）、AArch64（x0）、LoongArch（a0）、s390x（r2）同样只改写返回寄存器；
x86-64 额外破坏 rcx/r11（`syscall` 指令），POWER 破坏 r0/r4–r12 与 cr0。RM 属于"保留全部"
这一档，对用户态最友好。早期 `docs/RM-ABI-syscall.md`（v0）写的"除 r16/r18 外全破坏"
描述的是 **libc 包装函数**（按 CC_RM 是调用破坏），不是内核契约；已在该文标注被本节取代。

## 5. 信号与 ucontext

统一寄存器文件让上下文非常简单——**FP 寄存器就是 GPR**，没有独立的 FP/SIMD 状态，
也没有标志寄存器（条件位就在 r0–r15 的 bit0 里），所以只需要一组 64 个 64 位字加 PC：

```c
typedef struct mcontext_t {
    unsigned long __gregs[64];  /* r0..r63（含 ra=r16 / tp=r17 / sp=r18 / r63） */
    unsigned long __pc;         /* 被打断的 PC */
} mcontext_t;
```

`ucontext_t` 的字段顺序沿用 Linux RISC-V：`uc_flags, uc_link, uc_stack, uc_sigmask
（128 字节，内核只写前 8 字节）, uc_mcontext`。**完整布局以 §8.3 与
`arch/rm/bits/signal.h` 为准**（此前本节另有一份 `rm_mcontext_t{gregs[64]; pc; flags;}`
草案，与实现冲突，已删除）。`rt_sigreturn`(139) 从 `sp` 指向的 ucontext 恢复全部
64 个 GPR、pc 与信号掩码。

## 6. TLS

- **tp = r17** 指向线程描述符 `struct __pthread`。
- 静态 TLS（local-exec / initial-exec）走 tp 相对寻址（`R_RM_TLS_TPREL`）；
  动态 TLS（global-dynamic / local-dynamic）走 `__tls_get_addr`（GOT 里的
  `{DTPMOD64, DTPREL64}` 槽对，`R_RM_TLS_GD_PCREL`）。
- 编译器侧 TLS lowering 与链接器重定位已实现（M8/M9 验收覆盖静态、动态可执行、
  共享库三种场景，含共享库的 initial-exec）。
- 布局是 **ELF TLS Variant 2**（TLS 块在 `tp` 下方、`TP_ADJ(p) = p`）：同 x86-64/s390x；
  RISC-V/AArch64/POWER/LoongArch 是 Variant 1（TLS 在 tp 上方）。`TPOFF_K = 0`、
  `DTP_OFFSET = 0`（无偏移魔术；RISC-V 是 0x800，POWER 是 0x8000 / -0x7000）。

## 7. ELF 标记

现状 `e_flags = 0`。ABI v1 建议给版本留位，让将来的内核能拒绝不兼容二进制：

| 位 | 含义 |
|---|---|
| 0–7 | ABI 主版本，当前 = **1** |
| 8 | 入口是否保证 r63 已清零（建议 = 1） |
| 9 | 是否使用硬件浮点（统一寄存器文件下恒为 1） |
| 10–31 | 保留，必须为 0 |

实现状态：**尚未写入** `e_flags`（当前所有产物 `e_flags = 0`）。**在写入之前，约定
`e_flags == 0` 即 ABI v1**，v2 起必须非 0；或者干脆现在就写 1。另：

- `e_machine = EM_RM = 0x4D52`（'RM'）是自定义值，不在 IANA 官方已分配表里。ELF 规范把
  `0x8000+` 留给处理器特定用途（如 Alpha 0x9026）；**建议**改用 `0x8000+` 区间，或公开前
  向 IANA 登记，避免将来与官方分配撞车。
- **无 vDSO**：不提供 `AT_SYSINFO_EHDR`；时间/时钟类 syscall 直接走 `ecall`。
- 进程入口：`sp` 16 字节对齐，`sp → argc, argv[], NULL, envp[] NULL, auxv[]`（同 Linux）。
  内核至少应提供 auxv：AT_PHDR/PHENT/PHNUM/PAGESZ/BASE/ENTRY、AT_UID/EUID/GID/EGID、
  AT_HWCAP(0，无扩展位)、AT_CLKTCK(100)、AT_SECURE(0)、AT_RANDOM(16 字节)、AT_EXECFN、
  AT_NULL。rmsim 已按此提供（`AT_RANDOM` 供 `__stack_chk_guard`）。

## 8. 与 RISC-V / AArch64 的差异摘要

> 六家（RISC-V / AArch64 / x86-64 / POWER / s390x / LoongArch）完整对比见
> [RM-ABI-对比评审.md](RM-ABI-对比评审.md)。

| 项 | RM | RISC-V | AArch64 |
|---|---|---|---|
| 零寄存器 | **软件约定 r63** | x0 硬连零 | xzr 硬连零 |
| FP 寄存器 | **与 GPR 统一** | 独立 f0–f31 | 独立 v0–v31 |
| 参数寄存器 | r21–r28（8 个） | a0–a7 | x0–x7 |
| 返回地址 | r16，**调用者保存** | ra，调用者保存 | x30，调用者保存 |
| 线程指针 | r17 | tp(x4) | tpidr_el0 |
| syscall 号 | r28 | a7(x17) | x8 |
| syscall 参数 | r21–r26 | a0–a5 | x0–x5 |
| callee-saved | 16 个（r8–r14, r19, r29–r36） | 12 个（s0–s11） | 10 个（x19–x28） |

## 8.1 浮点：`long double` 与严格浮点

| 项 | 规定 |
|---|---|
| 标量浮点类型 | f16 / f32 / f64，全部在 GPR 里 |
| **`long double`** | **64 位**，与 `double` 相同（RM 无原生 f128） |
| 严格浮点 | **不支持**：没有 FP 状态/控制寄存器（无 fcsr、无舍入模式、无异常标志） |
| `-frounding-math` | 编译器会告警并禁用；`-ffp-exception-behavior=strict` 同理 |

> 为什么 `long double` 是 64 位：若取 128 位，printf 这类用 `long double` 的库代码
> 需要 `__floatsitf` / `__eqtf2` 等软浮点辅助函数，而 RM 没有 compiler-rt。
> 取 64 位后与 32 位目标（如 arm）一致，静态 musl 可以完全自洽地链接。
> 对应地 `arch/rm/bits/float.h` 的 `LDBL_*` 取 double 的值。

## 8.2 动态链接与 TLS

### PIC / GOT / PLT

| 场景 | 代码序列 | 重定位 |
|---|---|---|
| 非 PIC 或 DSO-local 全局地址 | `auipc rd, sym; addi rd, rd, lo` | `R_RM_PCREL_ADDR` |
| PIC 且可抢占的全局地址 | `auipc rd, sym; addi rd, rd, lo; ld rd, 0(rd)` | `R_RM_GOT_PCREL`（GOT 槽地址） |
| 可抢占函数调用 | `jal r16, plt_stub` | `R_RM_PCREL_21` → 链接器视可抢占性生成 PLT 项 |
| PLT 项（16 字节） | `auipc r7,hi; addi r7,r7,lo; ld r7,0(r7); jalr r0,r7,0` | GOT.PLT 槽由 `R_RM_JUMP_SLOT` 填 |

- GOT 槽里放符号地址：可抢占符号用 `R_RM_GLOB_DAT`，本地符号用
  `R_RM_RELATIVE`（由 lld 直接算好）。
- 只有 r7（caller-saved）在 PLT 项里当临时寄存器；r16 = ra，r18 = sp。
- 动态链接器就是 musl 的 `libc.so`（`-e _dlstart`）：musl 的 ldso 不做懒绑定，
  加载时一次性解析全部 PLT 重定位，所以没有 PLT 头（`pltHeaderSize = 0`）。

### TLS

| 项 | 规定 |
|---|---|
| 线程指针 | `tp = r17`（不变量；不分配、不保存） |
| 布局 | **ELF TLS Variant 2**：TLS 块在 `tp` **下方**（与 musl 的 `!TLS_ABOVE_TP` 一致） |
| local-exec / 非 PIC initial-exec | `lu12i rd,hi; addi rd,rd,lo1; addi rd,rd,lo2; add rd,rd,tp`，重定位 `R_RM_TLS_TPREL`（值 = 符号的 TP 相对偏移，可为负） |
| PIC initial-exec | `auipc+addi` 物化 GOT 的 TP 偏移槽（`R_RM_TLS_IE_PCREL`），`ld rd,0(rd); add rd,rd,tp` |
| global-dynamic / local-dynamic | `auipc+addi` 物化 GOT 的 `{DTPMOD64, DTPREL64}` 槽对（`R_RM_TLS_GD_PCREL`，链接器按 `handleTlsGd` 分配槽对），`jal r16, __tls_get_addr` |

**重定位**（`RM.def`）：`R_RM_TLS_TPREL`(13)、`R_RM_TLS_DTPMOD64`(14)、
`R_RM_TLS_DTPREL64`(15)、`R_RM_TLS_GD_PCREL`(17)、`R_RM_TLS_IE_PCREL`(18)。

* 静态链接：lld 把槽对写成 8 字节常量——模块号 `1` + 符号的 TLS 段内偏移；
  `__tls_get_addr` 从 `libc.a` 解析，返回 `dtv[1] + offset`。
* 共享链接：槽对变成动态重定位 `R_RM_TLS_DTPMOD64` / `R_RM_TLS_DTPREL64`，
  由 musl ldso 填（`REL_DTPMOD` = `dso->tls_id`、`REL_DTPOFF` = `tls_val - DTP_OFFSET`）；
  `__tls_get_addr` 经 PLT 解析到 ldso 里的实现。
* local-dynamic 与 global-dynamic 用同一套序列（与 RISC-V 一致）。

> 静态链接下 initial-exec 与 local-exec 等价（不经 GOT）；非 PIC 的 IE 直接走
> `tp + tprel`。**动态库里的 IE**（`-fPIC -ftls-model=initial-exec`）走
> `R_RM_TLS_IE_PCREL` 的 GOT 槽：槽里是符号的 TP 相对偏移——静态链接时 lld
> 写常量，共享库用 `R_RM_TLS_TPREL` 动态重定位（ldso 的 `REL_TPOFF` 填
> `tls_val - dso->tls.offset`）。

## 8.3 信号帧与投递

统一寄存器文件 → 信号帧只需保存 64 个 GPR 加 PC，没有独立 FP 状态。

```c
/* arch/rm/bits/signal.h */
typedef unsigned long __rm_mc_gp_state[64];

typedef struct mcontext_t {
	__rm_mc_gp_state __gregs;   /* __gregs[i] = 被中断时的 r_i（r16=ra/r17=tp/r18=sp 在其中） */
	unsigned long __pc;         /* 被中断时的 PC */
} mcontext_t;

struct sigcontext {              /* _GNU_SOURCE / _BSD_SOURCE */
	unsigned long gregs[64];
	unsigned long pc;
};
```

### 信号帧布局（内核/模拟器构造；`sp` 指向帧首）

```
sp + 0      ucontext_t（688 字节）
  +0      uc_flags
  +8      uc_link
  +16     uc_stack：ss_sp(+16, 8B)、ss_flags(+24, 4B)、ss_size(+32, 8B)
  +40     uc_sigmask（128 字节；内核只写前 8 字节）
  +168    uc_mcontext：__gregs[64]（168..680）、__pc（+680）
sp + 688    siginfo_t（128 字节；si_signo@0、si_errno@4、si_code@8、si_pid@+16、si_uid@+20）
sp + 816    帧尾（816 = 51×16，`sp` 16 字节对齐）
```

### `rt_sigaction` 的内核结构（`arch/rm` 定义了 `SA_RESTORER`）

`arch/rm/bits/signal.h` 定义 **`SA_RESTORER 0x04000000`**（与 aarch64/arm/x86-64/powerpc/
s390x 一致）。RM 没有 vDSO，不能像 riscv64/loongarch64 那样由内核 vDSO 提供
`__kernel_rt_sigreturn`；改为由 libc 通过 `sa_restorer` 提供，内核把 `sa_restorer` 写进
handler 的 `ra`。musl 的 `src/signal/rm/restore.s` 提供 `__restore`/`__restore_rt`
（`li r28,139; ecall`）。

```c
struct k_sigaction {          /* 32 字节；sigsetsize = 8 */
    void (*handler)(int);     /* +0 */
    unsigned long flags;      /* +8 */
    void (*restorer)(void);   /* +16：libc 的 rt_sigreturn 跳板（SA_RESTORER） */
    unsigned mask[2];         /* +24：内核 sigset，8 字节 */
};
```

> 旧版本（无 `SA_RESTORER`）布局是 `handler@0, flags@8, mask@16, unused@24`；rmsim 已同步为
> 带 restorer 的布局，并在投递时优先用 `sa_restorer`（为 0 时退回固定跳板 `0xFFF000`）。

### 进入 handler 时的寄存器

| 项 | 值 |
|---|---|
| `pc` | `handler` |
| `ra`（r16） | `sa_restorer`（musl 的 `__restore_rt`：`li r28,139; ecall`）；未设置时 rmsim 回退到固定跳板 `0xFFF000` |
| `sp`（r18） | 信号帧首（`ucontext_t`） |
| `a0`（r21） | `signo` |
| `a1`（r22） | `SA_SIGINFO` 时 = `&siginfo`，否则 0 |
| `a2`（r23） | `SA_SIGINFO` 时 = `&ucontext`，否则 0 |
| 新阻塞集 | `sigBlocked ∪ sa_mask ∪ {sig}`（`SA_NODEFER` 时不加 `sig`） |

`rt_sigreturn`（139）从 `sp` 指向的 `ucontext_t` 恢复全部 64 个 GPR、`pc` 与信号掩码；
恢复后若有「未阻塞且未决」的信号则继续投递。`sigsetjmp`/`siglongjmp` 借助
`rt_sigprocmask` 保存/恢复掩码（musl 的 `__sigsetjmp_tail`）。

* 相关 syscall：`rt_sigaction`(134)、`rt_sigprocmask`(135)、`rt_sigpending`(136)、
  `rt_sigtimedwait`(137)、`rt_sigsuspend`(133)、`rt_sigreturn`(139)、
  `sigaltstack`(132)、`kill`(129)、`tkill`(130)、`tgkill`(131)、`gettid`(178)。
* **备用栈**：`sigaltstack` 设置备用栈后，带 `SA_ONSTACK` 的 handler 在备用栈顶
  建帧；`uc_stack` 记录备用栈（`SS_ONSTACK`）。
* **硬件异常 → 信号**（rmsim）：访存越界 → `SIGSEGV`（`si_code = 1`，
  `si_addr` = 越界地址），非法指令/非法字段 → `SIGILL`（`si_code = 1`，
  `si_addr` = 指令地址），`ebreak` → `SIGTRAP`（有 handler 时投递；否则按旧的
  诊断 + 退出码退出）。`SIGFPE` 不产生（本 ISA 除零有定义结果，不是异常）。
  `kill`/`raise` 产生的信号 `si_code = 0`（`SI_USER`，`si_pid = 1`）。
* **实现状态**：rmsim 已实现上述用户态信号帧投递（`_tools/m10-signal.sh`，M10 验收，
  静态 + 动态链接）；真实内核侧（特权架构）尚未实现。
  `rt_sigsuspend`/`rt_sigtimedwait` 在单线程模拟器里没有阻塞等待：无待处理信号时
  直接返回 `-EINTR` / `-EAGAIN`。
* `SIGSTKSZ` / `MINSIGSTKSZ` = 8192 / 2048 字节。

## 8.4 线程（clone / futex / 调度）

`tp = r17` 是**每线程**的：线程切换时保存/恢复 64 个 GPR（含 tp、sp、ra）与 PC。

- `clone(220)`：参数 `(flags, stack, ptid, tls, ctid)`（与 **RISC-V / AArch64** 一致；
  x86-64 和 LoongArch 是 `(flags, stack, ptid, ctid, tls)`，POWER/s390x 更特殊）。
  新代码建议用 `clone3`(435)（结构体传参，不依赖寄存器顺序；rmsim 尚未实现）。
  * 支持 `CLONE_VM|CLONE_THREAD`（musl 的 `pthread_create` 用
    `CLONE_VM|CLONE_FS|CLONE_FILES|CLONE_SIGHAND|CLONE_THREAD|CLONE_SYSVSEM|CLONE_SETTLS|CLONE_PARENT_SETTID|CLONE_CHILD_CLEARTID|CLONE_DETACHED`）；
  * 子线程：复制父线程寄存器，`sp = stack`，`CLONE_SETTLS` 时 `tp = tls`，
    `a0 = 0`，`pc = ecall 之后`；父线程返回子线程 tid；
  * `CLONE_PARENT_SETTID` 写 `*ptid = tid`；`CLONE_CHILD_CLEARTID` 记下
    `ctid`，线程退出时写 `*ctid = 0` 并 futex-wake（供 `pthread_join`）；
  * 不支持非 `CLONE_VM`（fork 语义）→ `-ENOSYS`。
- `futex(98)`：`FUTEX_WAIT`(0) / `FUTEX_WAKE`(1)，忽略 `FUTEX_PRIVATE`(128)
  与 `FUTEX_CLOCK_REALTIME`(256) 位；`FUTEX_WAIT` 值不等返回 `-EAGAIN`，
  否则阻塞并让出 CPU；`FUTEX_WAKE` 唤醒至多 `val` 个等待者。其余命令
  （`REQUEUE`/`WAKE_OP`/`WAIT_BITSET` 等）返回 `-ENOSYS`。
- `exit(93)`：结束当前线程；最后一个线程退出 = 进程退出（退出码 `a0 & 0xff`）。
  `exit_group(94)` 结束所有线程。
- `gettid(178)`、`set_tid_address(96)`：每线程 tid（主线程 1，新线程从 2 递增）。
- `sched_yield(124)`：让出 CPU（round-robin）。
- `kill(129)`/`tkill(130)`/`tgkill(131)`：`tkill`/`tgkill` 按 tid 投递；发给
  别的线程时记为它的 pending 信号，等它被调度时在它的上下文里投递。
- 调度：协作式 + 抢占点——每 4096 条指令、`sched_yield`、阻塞或退出时切到下一个
  可运行线程（round-robin）；全阻塞时视为结束（无阻塞等待）。
- **限制**（rmsim）：信号处理函数表与掩码仍是进程级（POSIX 语义上掩码应按线程，
  见 §8.5）；robust futex 清理（`set_robust_list`）未实现；`futex` 超时不生效（无时钟）；
  不支持 `fork`/`execve`。
- **原子性/内存模型**（与线程相关）：ISA 有 `amo*.w/.d` + `cas.w/cas.d` + `fence`
  （无 LR/SC）。现状：
  * musl 的 `a_cas`/`a_cas_p` 用 `cas.w/cas.d`（`arch/rm/atomic_arch.h`）；
  * 编译器：32/64 位 `atomicrmw` 的 Add/And/Or/Xor/Max/Min/UMax/UMin/Xchg → `amo*.w/.d`；
    32/64 位 `cmpxchg` → `cas.w/cas.d`（clang 定义了 `__GCC_HAVE_SYNC_COMPARE_AND_SWAP_4/8`，
    `__sync_*` 内联为 cmpxchg）；
  * **仍然不是原子**的：8/16 位 RMW/cmpxchg、不支持的 RMW 操作（Sub/Nand/FAdd 等）→ 仍按
    NotAtomic 展开（单核正确）；原子 load/store 是普通 `ld/sd`（对齐 32/64 位访存本身是
    single-copy atomic 的）；
  * **排序**：`amo`/`cas` 没有 aq/rl 位，顺序语义靠 `fence`；目前 `seq_cst`/`acq_rel`
    的 RMW/CAS 不会自动插 `fence`（显式 `__atomic_thread_fence` → `fence` 已支持）。
  内存模型/剩余缺口见 [RM-ABI-对比评审.md](RM-ABI-对比评审.md) §10。

## 8.5 与其它架构的关系（摘要）

完整六家对比（RISC-V / AArch64 / x86-64 / POWER / s390x / LoongArch，含寄存器角色、调用
约定、syscall、信号、TLS、动态链接、重定位、ELF、线程、原子性）见
[`RM-ABI-对比评审.md`](RM-ABI-对比评审.md)。要点：

* 与 **RISC-V/AArch64/LoongArch** 最接近：8 参数寄存器、r21 返回、asm-generic 编号、
  信号帧/mcontext 结构、"syscall 只改写返回寄存器"的契约、16 字节栈对齐（本轮修正后）。
* 聚合传参也是多数派做法：≤16B 进 2 个寄存器、>16B 按引用（同 RV/AArch64/x86-64/
  LoongArch；s390x 是全按引用）。
* 与其他家的有意差异：varargs/`va_list` 是 **ARM32 风格**（单指针）；TLS 是
  **x86-64/s390x 的 Variant 2**；`long double` 是 **ARM32 风格 64 位**（其余六家 ≥80 位）；
  无 vDSO（六家都有）。
* 统一寄存器文件让信号帧（816 B；RV ~2 KB、AArch64 ~9 KB）和 varargs 显著更简单，
  聚合也无需 HFA/FP 分类。
* 主要待补：8/16 位原子与 RMW 排序（fence）、ABI 版本 `e_flags` / `EM_RM`、
  内存模型/auxv 入文档。

## 9. 待办

1. `e_flags` 写入 ABI 版本（等内核侧需求）。
2. 动态库里的 local-exec（DSO 请用 GD 或 IE；LE 的偏移由链接器静态给出，
   对运行时分配 TLS 偏移的 DSO 不成立）。
3. 信号投递的内核实现（用户态布局与 rmsim 模拟已就绪，见 §8.3；内核侧未实现）。
4. 线程的内核实现（rmsim 已模拟 clone/futex/调度，见 §8.4；内核侧未实现）。
5. ~~结构体/聚合传参定案~~ → 已完成（≤16B 进 2 寄存器，见 §3）。
6. 补写 ABI：内存模型/原子、auxv 必备集与 HWCAP、无 vDSO/无 `_GLOBAL_OFFSET_TABLE_`、
   重定位多指令修补语义（大部分已在 §3/§7/§8.4 补，见评审文档）。
7. `e_flags` 写 ABI 版本（或明示 `0 = v1`）；`EM_RM` 改 `0x8000+` 或登记。
8. 剩余原子缺口：8/16 位 RMW/cmpxchg（可用 32 位 cas + 掩码，或 libatomic）；不支持的 RMW
   操作（Sub/Nand/FAdd）；`seq_cst`/`acq_rel` 的 RMW/CAS 自动插 `fence`（评审文档 §10）。
9. 线程级信号掩码；`clone3`、robust futex（`set_robust_list`）。

## 10. 变更记录

- 2026-12-15（第二轮）：**原子与聚合传参落地**。
  * 顺带修复：`RET` 伪指令原来写死 `Uses = [R21]`，-O2 下 2 寄存器返回（≤16B 结构体 /
    `__int128`）的 r22 的 COPY 会被当死代码删掉（`ldiv` 丢余数）。现由 LowerReturn 把实际
    返回寄存器作为隐式使用挂到 RET 上（RISC-V 同款机制），void/单返回不受影响。
  * 结构体/聚合 ABI 改为"≤16 字节进 2 个寄存器、>16 字节按引用 + sret"（新增 clang
    `RMABIInfo`，`clang/lib/CodeGen/Targets/RM.cpp`）；此前实现是全按引用（s390 风格），
    与本文"按标量拆分"不符。
  * 编译器原子：32/64 位 atomicrmw → `amo*.w/.d`、32/64 位 cmpxchg → `cas.w/cas.d`
    （`CAS_W`/`CAS_D` 的 rd 改成"期望值输入/旧值输出"的读写绑定；`ATOMIC_CMP_SWAP`
    在 ISel 里选成 cas）；clang 定义 `__GCC_HAVE_SYNC_COMPARE_AND_SWAP_4/8`。8/16 位与
    不支持的 RMW 仍按 NotAtomic 展开。
  * 新增验收 M12（`_tools/m12-abi.sh`）：CAS/AMO 指令与结果、`__sync_*`、pthread 原子
    计数、≤16B/>16B 结构体的传参/返回/变参/栈溢出/函数指针/`ldiv_t`（静态 + 动态）。

- 2026-12-15：**ABI 对比评审**（[`RM-ABI-对比评审.md`](RM-ABI-对比评审.md)：与 RISC-V/
  AArch64/x86-64/POWER+s390x/LoongArch 逐项对比）。据此修正：栈对齐 8→**16**（含叶函数
  transient，`RMFrameLowering`）、rmsim 入口栈恒 16 对齐 + 补齐 auxv、**定义
  `SA_RESTORER`**（`k_sigaction` 改为 handler/flags/restorer/mask，`ra = sa_restorer`）、
  musl `a_cas` 改用硬件 `cas.w`/`cas.d`、文档一致性修正（§3 聚合/varargs/i128、
  §4 syscall 破坏集、§5 ucontext 单一定义、§8.4 clone 顺序、§7 e_flags/EM_RM/auxv）。

- 2026-12-14：`long double` 从 128 位改为 64 位；明确不支持严格浮点
  （`HasStrictFP = false`）。这样 musl 的 printf/malloc 等不依赖软浮点 f128，
  静态 musl 可以完整构建并运行。
- 2026-12-14：TLS lowering（`R_RM_TLS_TPREL`、`RMISD::TLS_ADDR`）；动态链接
  （PIC GOT / PLT、`R_RM_GOT_PCREL`、`R_RM_GLOB_DAT`/`JUMP_SLOT`、musl ldso
  移植、rmsim 的 PT_INTERP / 文件映射 `mmap` / `MAP_FIXED`）。
- 2026-12-14：`dlopen`/`dlsym` 修复——rmsim 的 `fstat` 之前返回全零的
  `st_dev/st_ino`，musl 的 `load_library` 用 `(dev,ino)` 判断"文件是否已加载"，
  导致任何 `.so` 都匹配到已加载的 `libc.so`；现在 `fstat`/`newfstatat` 填真实
  `dev/ino/size/...`（stdin/stdout/stderr 仍写零，与 spike-rm 对齐）。
