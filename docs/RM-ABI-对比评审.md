# RM ABI v1 对比评审：与 RISC-V / AArch64 / x86-64 / POWER+s390x / LoongArch

> 评审对象：`docs/RM-ABI-v1.md` 以及它对应的实现（`llvm-target/RM-mc/`、`third_party/musl-1.2.5/arch/rm/`、`RM-Tools/sim/rmsim`）。
> 参照：RISC-V（LP64D psABI / Linux）、AArch64（AAPCS64 / Linux）、x86-64（SysV / Linux）、
> IBM POWER（ppc64le ELFv2 / Linux）与 s390x（Linux）、LoongArch（LP64 / Linux）。
>
> 对照数据取自本机 musl 1.2.5 的 `arch/*`（`pthread_arch.h`、`atomic_arch.h`、
> `syscall_arch.h`、`bits/signal.h`、`reloc.h`）、LLVM 23.1.7 各 target 的
> `*CallingConv*.td` / `*FrameLowering*`，以及 RM 实际产物（CSV 向量、反汇编、rmsim 行为）。

## 0. 结论速览

| # | 维度 | RM 现状 | 六家参照 | 评价 |
|---|---|---|---|---|
| 1 | 寄存器文件 | **统一 GPR**（FP 也在 r0–r63） | 六家都有独立 FP/SIMD 寄存器文件 | **合理且是最大特色**：信号上下文、varargs、ABI 都大幅简化；代价是无法原生 f128 / 无 FP 状态（见 §4） |
| 2 | 零寄存器 | **无硬连零**，r63 是软件约定零 | RISC-V/LoongArch/ARM 硬连零；x86/POWER/s390 无零寄存器（也不留软件零） | **可接受但需要额外契约**：是六家里唯一的"软件零寄存器"；见 §2 |
| 3 | 参数/返回寄存器 | r21–r28（8 个）；r21/r22 返回 | RV/AArch64/LoongArch 8；POWER 8；x86-64 6；s390x 5 | 合理 |
| 4 | callee-saved | 16 个（r8–r14, r19, r29–r36） | RV 12；AArch64 10(+fp)；x86-64 6；POWER 18；s390x 8；LoongArch 10 | 合理（64 个寄存器，16 个偏多但在合理区间） |
| 5 | 条件/标志 | c0–c15 = r0–r15 的 bit0，无标志寄存器 | RV/LoongArch 无标志；ARM NZCV、x86 RFLAGS、POWER CR、s390 CC | **合理**：条件分散在 16 个寄存器，无 flag 串行化；代价是归约到 0/1 的指令（同 RV 的 setcc 用法） |
| 6 | 栈对齐 | 原 8（叶函数竟可 1）；**本轮改 16** | RV/ARM/x86-64/POWER/LoongArch 16；s390x 8 | 原实现与手册（16）、DataLayout（S128）、i128 对齐（16）、信号帧（16）矛盾 → 已修正 |
| 7 | 结构体传参/返回 | **≤16 字节进 2 个寄存器（r21/r22），>16 字节按引用 + sret**（本轮已改，见 §12） | RV/ARM/x86-64/LoongArch：≤16B 放 2 寄存器，>16B 按引用；s390x：全部按引用 | 原实现是 s390 风格（全按引用），与文档"按标量拆分"不符 → 已按多数派改成路线 A |
| 8 | i128 | 2 个 GPR（低/高），返回 r21/r22 | RV/LoongArch/x86-64/POWER 同样拆 2 寄存器 | 合理；**文档未写** |
| 9 | varargs / va_list | 实参全走 r21–r28 + 寄存器保存区；**va_list = 一个指针**（ARM32 AAPCS 风格） | RV/AArch64/POWER/s390/LoongArch 复合 va_list（含 reg_save_area + offsets）；x86-64 四字段；ARM32 单指针 | **合理且更简单**；文档未写 |
| 10 | long double | **64 位 = double** | RV/AArch64/LoongArch/s390x 128；POWER 128（double-double，53 位尾数）；x86-64 80；ARM32 EABI 64 | 有 ARM32 先例；因无 f128 硬件/无 compiler-rt 而自洽，记录即可 |
| 11 | 严格 FP / fenv | 不支持（无 fcsr）；fenv 为 musl 的 dummy 桩 | 六家都有 FP CSR/控制状态 | 统一寄存器文件的自然结果；**ISA 层限制**，不是 ABI 错 |
| 12 | syscall | r28 号、r21–r26 参、r21 返回；**除 r21 外全部保留** | RV/LoongArch/AArch64/s390x 同（LoongArch 另破坏 t0–t8）；x86-64 破坏 rcx/r11；POWER 破坏 r4–r12+cr0 | **合理**（最省心的一档）；文档原写"第二返回值 r22"与实现不符 → 已改 |
| 13 | 信号帧 | 64 GPR + pc（mcontext 520B；整帧 816B），无 FP 保存区 | mcontext：RV 784B；AArch64 ~4.3KB；x86-64 ~256B+fpstate；POWER/s390 ~KiB 级；LoongArch ~1KB | **RM 明显更小、更简单**，统一寄存器的红利 |
| 14 | SA_RESTORER | 原未定义（rmsim 用固定 0xFFF000 跳板） | aarch64/arm/x86-64/ppc/s390x **定义**；riscv64/loongarch64 不定义（内核 vDSO 提供 __kernel_rt_sigreturn） | RM 无 vDSO → 必须由 libc 提供；**本轮补上 SA_RESTORER**（见 §5） |
| 15 | TLS | Variant 2（TLS 在 tp 下方）；TPOFF_K 0、DTP_OFFSET 0 | x86-64/s390x Variant 2；RV/AArch64/POWER/LoongArch Variant 1 | 合理；比 RV（DTP_OFFSET 0x800）、POWER（0x8000 / -0x7000）更干净 |
| 16 | 动态链接 | PLT 16B（auipc+addi+ld+jalr）；无 GOT 头；无 lazy；无松弛 | PLT 16B（RV/ARM/x86/LoongArch）；GOT 头/多保留槽各异 | 自洽的简化；代价见 §8 |
| 17 | 重定位 | 一条重定位覆盖 2–3 条指令（R_RM_ADDR / PCREL_ADDR / GOT_PCREL / TLS_*） | 一条重定位一个字段（RV HI20/LO12 分离、AArch64 ADRP+ADD 分离、PPC HA/LO、MIPS HI/LO 成对） | **可工作但非主流**：不能做链接期松弛；工具（objdump/objcopy/--emit-relocs）需特判；见 §8 |
| 18 | ELF 头 | **EM_RM=0xCD52**（0x8000+ 处理器特定区 + 'RM'）；**e_flags=0x301**（ABI v1 | 入口 r63=0 | 硬件浮点）；无 vDSO | 官方 EM 值（RV 243、ARM64 183、x86-64 62、PPC64 21、s390 22、LoongArch 258）；POWER 用 e_flags=2 区分 ABI 版本 | **第三轮已修**：原 0x4D52 落在 IANA 官方未分配段、e_flags=0；现改用 0x8000+ 区并写入 0x301（见 §7）；`.o` 的 e_flags 暂为 0 |
| 19 | 原子性 | ISA 有 amo*.w/.d + cas.w/cas.d + fence；**第三轮后**：32/64 位 RMW→amo*.w/.d、cmpxchg→cas.w/cas.d；8/16 位 RMW/cmpxchg → 32 位 CAS 循环或带掩码 amo*.w；Sub/Nand/FAdd → cmpxchg 循环；原子 load/store + release/acquire/acq_rel/seq_cst 前后 fence；musl a_cas 用 cas.w/cas.d | 六家都由硬件原子指令（lr/sc、ldxr/stxr、lock cmpxchg、cs、ll/sc）实现 | 原为最大实现缺口（P0）→ **已修**（见 §10）；残留仅性能（SC 用前后全屏障、子字 RMW 走 CAS 循环）、128 位/向量原子 |
| 20 | 线程 | clone 参数 (flags,stack,ptid,tls,ctid)；futex WAIT/WAKE；协作式调度 | RV/AArch64 同顺序；x86-64/LoongArch 是 (flags,stack,ptid,ctid,tls) | 合理；文档"与 x86-64 一致"写错 → 已改；clone3、每线程信号掩码、robust list 第三轮已实现 |

**总评**：RM 的 ABI 骨架（LP64、8 参数寄存器、callee-saved、r21 返回、-errno、asm-generic 编号、
信号帧、TLS、PLT）与 RISC-V/AArch64/LoongArch 的主流 Linux 惯例高度一致，设计是**成立的**；
统一寄存器文件带来的简化（信号帧、varargs、mcontext）是真的优势。主要问题不在"骨架"，而在
三类：(a) **文档与实现不一致**（结构体传参、栈对齐、ucontext、syscall 破坏集、clone 顺序）；
(b) **实现级正确性缺口**（原子性；栈对齐；rmsim 初始栈对齐）；(c) **ABI 空白/待定项**
（i128、varargs、结构体规则、e_flags/EM_RM、SA_RESTORER/restorer 机制、vDSO、clone3、HWCAP）。
本轮已修掉能安全落地的部分（§11），其余列为建议。

## 1. 寄存器模型与角色

| 项 | RM | RISC-V | AArch64 | x86-64 | POWER (ELFv2) | s390x | LoongArch |
|---|---|---|---|---|---|---|---|
| 通用寄存器数 | 64 | 32 | 31(+sp) | 16 | 32 | 16 | 32 |
| 零寄存器 | 无硬连零；r63 软件约定 | x0 硬连零 | xzr 硬连零 | 无（用立即数/xor） | 无（r0 有特殊寻址语义） | 无（r0 有特殊语义） | r0 硬连零 |
| 链接寄存器 | r16 (ra)，调用者保存 | x1 (ra) | x30 (lr) | 栈 | LR | r14 | r1 (ra) |
| 栈指针 | r18 (sp) | x2 (sp) | sp | rsp | r1 | r15 | r3 (sp) |
| 线程指针 | r17 (tp) | x4 (tp) | tpidr_el0（系统寄存器） | fs 基址（非 GPR） | r13 | 访问寄存器 a0/a1（非 GPR） | r2 (tp) |
| 参数寄存器 | r21–r28 (8) | a0–a7 (8) | x0–x7 (8) | rdi,rsi,rdx,rcx,r8,r9 (6) | r3–r10 (8) | r2–r6 (5) | a0–a7 (8) |
| 返回值 | r21；r22 第二 | a0；a1 第二 | x0；x1 第二 | rax；rdx 第二 | r3；r4 第二 | r2；r3 第二 | a0；a1 第二 |
| callee-saved | 16 | 12 (s0–s11) | 10 (x19–x28)+fp | 6 (rbx,rbp,r12–r15) | 18 (r14–r31) | 8 (r6–r13) | 10 (s0–s8+fp) |
| 保留/特殊 | r17 tp、r18 sp、r53 scratch、r63 zero | gp(x3)、tp(x4)；x0 | x18 平台寄存器、x29 fp | — | r2 TOC、r13 TP | — | tp、r0 |
| 条件/标志 | c0–c15 = r0–r15 bit0 | 无 | NZCV（PSTATE） | RFLAGS | CR + XER | CC（PSW） | 无 |

**判断**
- 64 个全功能寄存器（63 可用 + 软件零）与 RISC-V（31 可用 + 硬零）比，可用寄存器数接近翻倍，
  对代码质量（callee-saved 16 个、临时寄存器 r37–r52/r54–r62）有利；代价是零寄存器要软件维护。
- r16=ra、r17=tp、r18=sp 放在 r15 之后是**必然**：c0–c15 占用了 r0–r15，特殊寄存器只能从
  r16 起排；这避免了"cN 与特殊寄存器重叠"的矛盾，合理。
- 把 TP 放 GPR（r17）而 AArch64/s390x 用系统寄存器/访问寄存器：好处是普通 load/add 可用、
  上下文切换只存 GPR；坏处是"tp 是不变量"要编译器（reserved）与手写代码共同维持，
  与 RISC-V（x4 tp 也是 GPR）同款。合理。
- **没有 gp（全局指针）**：RISC-V 有 x3(gp) 做 small-data 寻址，RV64 代码能省指令；RM 没有
  small-data 机制（地址统一 auipc+addi / lu12i+…），这对 64 位 RISC 可以接受（RISC-V 也在弱化 gp），
  但若将来要省 code size，值得考虑加 gp + small-data 重定位（ABI 级扩展）。

## 2. 无硬连零 + 软件零 r63

**事实**：六家参照中 RISC-V(x0)、AArch64(xzr)、LoongArch(r0) 零是硬件；x86-64/POWER/s390
根本没有零寄存器，编译器用立即数/`xor reg,reg` 清零，**也不保留软件零寄存器**。
RM 是唯一"用 ABI 契约让 r63 恒为 0"的设计。

**合理性**
- 动机成立：省掉硬连零的编码槽（64 个都能写），`li rd, imm` 退化成 `addi rd, r63, imm` 一条，
  和 RISC-V 的 `addi rd, x0, imm` 同效；同时 r0–r15 还能兼作条件寄存器。
- 但它**不是"没有专用零寄存器"**——r63 实际上就是专用零寄存器（编译器 reserved、只读），
  只是由软件而非硬件强制。ADR-001 说"不浪费任何寄存器槽位"，严格说 r63 仍是专用槽位，
  只是换成了软件约定。**评价**：这是可接受的设计取舍，但文档不应暗示"64 个都可用"；
  建议明确写成"63 个通用 + 1 个软件零（r63）"，并写清 §2 的责任表。
- **与 `jal rd=0` 的特殊规则组合产生两个不对称**：
  1. `jal/jalr rd=0` 不写 r0——即"r0 既可以是普通数据寄存器，又在一个编码位置上被当成
     '不写'"。RISC-V 的 `jal x0` 之所以无歧义，是因为 x0 硬连零（写 x0 本就无效）；RM 的 r0
     可写，于是 `jal r0` 变成一条"特殊语义分支"。这已经写进 ISA（class 6），可以接受，
     但必须在 ABI 文档里显式提醒：**r0 在 jal/jalr 里不是普通目的寄存器**；且"把返回地址存到 r0"
     不可用（要 `jal r16` + `mv r0, r16`）。
  2. 既然 r63 是零，若当初选 `rd=63` 作"不链接"（像 RISC-V 用 x0），会更自洽；现已选 rd=0，
     要保持文档/汇编器/模拟器一致（当前一致 ✓）。
- **风险**：r63 被任何手写汇编/内核路径写脏后是**静默错误**（没有陷阱）。所有入口都必须排序：
  内核 execve、信号返回、clone 子线程、vfork、setcontext。文档 §2 已列责任表，**内核实现时
  必须把"信号帧恢复 r63"和"clone 子线程 r63=0"写进 checklist**（当前 ucontext 里含 r63，
  rt_sigreturn 原样恢复 ✓；clone 子线程复制父寄存器 ✓）。如果哪天不想背这个契约，备选是
  把 r0 硬连零（RISC-V 路线）或允许编译器每次自己 `lu12i r63,0`（多 1 条指令/函数）。
- **结论**：设计可以保留（有 s390/POWER 的 r0 惯例与 ARM xzr 的"精神"先例），但文档措辞要改，
  并按 P2 在 ISA/ABI 里把"rd=0 不链接"与"r63 软件零"两条规则并列讲清楚。

## 3. 调用约定

### 3.1 参数/返回/栈

| 项 | RM | 主流 | 评价 |
|---|---|---|---|
| 标量参数寄存器 | r21–r28（8 个） | 8（RV/ARM/LA）、6（x86-64）、5（s390x） | 与 RV/ARM/LA 同级 ✓ |
| 溢出参数 | 栈 sp+0 起，每槽 8 字节 | RV：8 字节槽；x86-64：8 字节；ARM：8 字节；s390：8 字节 | ✓ |
| 返回 | r21；i128/结构体 → r22 或 sret | RV：a0/a1；ARM：x0/x1 或 x8（间接结果寄存器）；x86-64：rax/rdx 或隐藏指针 rdi；POWER：r3/r4；s390x：r2/r3 | ✓ |
| 栈对齐（入口） | **16 字节（本轮修正前是 8；叶函数甚至 1）** | RV/ARM/x86-64/POWER/LoongArch 16；s390x 8 | 原实现有 bug（见 §6）；改后与 5/6 一致 ✓ |
| 帧指针 | 无（r18 为 CFA） | RV 可选 fp=s0；ARM x29 约定；x86-64 rbp 可选；POWER 约定 r31 为 fp；s390x 无 | 无 fp 是允许的（RISC-V/LoongArch 同样可选）；DWARF CFI 用 r18 表达 ✓ |
| red zone | 无 | x86-64 128B、POWER 288B、s390x 160B 有；RV/ARM/LA 无 | ✓ 无 red zone 与 RV/ARM/LA 一致 |
| 栈方向 | 向下 | 全部向下 | ✓ |

### 3.2 结构体/联合体（**已按路线 A 修好**）

- **原问题**：文档 §3 写"结构体按标量拆分依次放入"（RISC-V/AArch64/x86-64/LoongArch 风格），
  但 clang 没有 RM 的 ABIInfo，走默认 ABIInfo → **所有聚合**（哪怕 8/16 字节）都按引用传
  （IR `byval` 指针），返回一律走隐藏 sret 指针（占 r21），即 **s390x 风格**。
  实测原代码 `struct S16` 是 `ptr byval(%struct.S16)`。文档说 A、实现做 B，手写 asm
  或外部编译器按文档写就会错（文档说放 r21/r22，实际要传指针）。
- **修复（本轮，路线 A）**：新增 clang `RMABIInfo`（`clang/lib/CodeGen/Targets/RM.cpp`，
  由 `M7/apply-clang-rm.py` 安装并接线到 `CodeGenModule`）：
  * ≤16 字节聚合：按整数位型传——≤8B 一个寄存器，>8B 两个寄存器（16B 对齐用 i128，否则
    `[2 x i64]`）；返回同样 r21 或 r21+r22；
  * >16 字节：实参 `byval` 指针（1 个寄存器）、返回 sret（占 r21）；
  * 统一寄存器文件下**不需要 HFA/整数-浮点分类**——这是 RM 相对 RISC-V/AArch64 的简化
    （它们要逐字段判断 FP 类型）；
  * `va_arg` 同步：`va_list` 单指针；≤16B 聚合按 1/2 个槽直接读，>16B 读指针后解引用
    （`emitVoidPtrVAArg`，与 RISC-V 的 `IsIndirect = Width > 2*SlotSize` 同规则）；
  * 验证：`f16`→`[2 x i64] @f16([2 x i64], i64)`、`f24`→sret+byval；`struct S16`
    传参进 r21/r22；变参结构体、栈溢出参数、函数指针、`ldiv_t`（16B 返回值）静态+动态链接
    全过（M12）。
- 另外：padding/对齐沿用系统 C ABI（8 字节对齐的 long；16 字节的 i128/SuitableAlign=128）。
  `__int128` 有 16 字节对齐（DataLayout `i128:128`），栈对齐已改 16（§6），一致。

### 3.3 `__int128`

- 实测（noinline）：`add128(__int128 a, __int128 b)` 用 **r21=低、r22=高** 传参，第二参数
  r23/r24；返回 r21/r22；小端字序（低字在前）。与 RISC-V（a0/a1）、LoongArch、x86-64、
  POWER 一致。
- **文档没写**。建议补一行："128 位整数占连续 2 个参数寄存器（低 64 位在低号寄存器）、返回
  在 r21/r22"。

### 3.4 窄整数与 f16/bf16

- 实测：`i32` 在寄存器里恒为符号扩展（`addw` 等）；`char`/`short` 实参在调用前被
  提升为 i32（符号/零扩展按源码类型）；返回 `char` 时 `sext.b`。
- f16/bf16 直接作为 16 位值放 GPR 低位（`fadd.h r21, r21, r22`）；**没有**像 x86-64/ARM/RV
  的 FP 寄存器规则（因为 FP 就在 GPR 里）。
- 对比：RISC-V psABI 明确"窄于 XLEN 的整数按类型符号扩展到 32 位再符号扩展到 XLEN"；
  x86-64 SysV 对小于 64 位的参数"高 bits 未定义"；AArch64 AAPCS64 按 LDR 语义（零扩展）。
  RM 文档只写了 i32 符号扩展，**没有写 i8/i16** 与 f16/bf16 的位布局。建议：
  "窄整数（i8/i16）按类型扩展；i32 恒为符号扩展；f16/bf16/f32/f64 占 GPR 低位、高 bits 未定义"。

### 3.5 varargs / `va_list`

- 实测：`vsum(long n, ...)` 的实参（10L,20L,30L,40L）走 **r22–r25**（正常参数寄存器），被调用者
  在序言把参数寄存器溢出到 **寄存器保存区**（sp+8..），`va_list` 就是"指向下一个参数的指针"
  （保存区之后接栈上溢出区）。`__builtin_va_list` 在 clang 是 `VoidPtrBuiltinVaList`
  （单个指针）。**这与 ARM32 AAPCS（va_list 单指针 → 寄存器保存区）同构**。
- 对比：RISC-V/AArch64/LoongArch 用 `{stack, gr_top, vr_top, gr_offs, vr_offs}`（因为 FP 参数
  另有保存区）；x86-64/POWER/s390x 用 2~4 字段复合结构。RM 因为统一寄存器文件，**只需要一个
  保存区，va_list 一个指针**——比六家都简单，是统一寄存器的红利。
- **文档没写 varargs**。建议补：实参在 r21–r28 + 寄存器保存区；`va_list` 是单指针
  （具体 C 类型/`va_copy` 语义）；变参默认提升（float→double 等）按 C 标准。
- 注意：`va_list` 作为形参传给 `vfprintf` 等时，跨函数后指针指向的是**调用者的**保存区，
  只要编译器按"指针值传递"就正确 ✓（实现已如此）。

### 3.6 结构体返回（sret）与间接结果

- 实测：`f16`/`f24` 返回结构体 → 调用者在 r21 传一个隐藏指针（sret），返回值无寄存器返回。
  对比：RISC-V/LoongArch/x86-64/POWER 把隐藏指针放**第一个参数寄存器**（消耗 a0）；AArch64 用
  专门的 **x8**（不占参数寄存器）；s390x 也走隐藏指针。RM 走"第一个参数寄存器"（= RV/x86-64/POWER
  路线），一致 ✓；文档应写明"结构体返回占 r21 作为隐藏指针，因此参数移位"。

## 4. 浮点与 long double / 严格 FP

- **统一寄存器文件**：FP 操作数/结果都在 GPR；这使所有"FP 寄存器保存/上下文/varargs"问题消失。
  代价：
  1. 没有 FP 控制/状态寄存器 → 无舍入模式、无异常标志、无 fenv（`fesetround` 等在 musl 里是
     dummy 桩：`src/fenv/fenv.c` "Dummy functions for archs lacking fenv implementation"）。
     六家对照都提供 fcsr/FPCR/MXCSR/FPSCR/FCSR0。**这是 ISA 层设计取舍**，ABI 只能如实写
     "不支持严格浮点、fenv 为 no-op"（已经写了对的部分）。
  2. 没有原生 f128 → long double 只能取 64 位（ARM32 EABI 先例）；对照六家全部 ≥80 位
     （POWER 是 IBM double-double 128；x86-64 80；其余 IEEE 128）。文档已在 §8.1 说明理由
     （无 compiler-rt；避免 __floatsitf 等），**自洽**。影响：跨平台 ABI 不兼容（数据交换/
     printf %Lf 长度）、精度预期。建议在 README/ABI 显眼处标注"long double == double"。
  3. 向量扩展（RM-VD 提案）没有 FP/SIMD 寄存器空间可用：若向量要独立的 128/256 位寄存器，
     必须新开寄存器编码空间（当前 6 位字段只有 64 个值是 GPR 的）。这是统一寄存器文件与向量
     扩展之间的结构性张力，应在 ISA/ABI 规划里明确（例如向量值住在 GPR 的打包形式，或另开
     扩展类别的寄存器命名空间）。**ABI 评审视角：需提前决定，否则将来加向量会破坏 ABI**。
- NaN/denormal/舍入：ISA 固定 round-to-nearest（无模式位）；fmin/fmax 任一 NaN→NaN（与 RISC-V
  的 fmin 语义不同：RISC-V fmin 在单 NaN 时返回非 NaN；IEEE 754-2019 minimumNumber）。这是 ISA
  语义差异，ABI 层面只影响"跨平台结果差异"，需在手册写清（手册已写 fmin/fmax NaN 规则 ✓）。

## 5. 信号与 ucontext

- **mcontext**：64 GPR + pc（520 B）。对照：RV gregs[32]+fp(528) = 784 B；AArch64 含 4096 B
  fpsimd 保留区（~4.3 KB）；x86-64 256 B + fpstate；POWER/s390 数 KB；LoongArch ~1 KB。
  **RM 最小**，且无需任何 FP/SIMD 保存逻辑——统一寄存器的红利，设计好。
- **ucontext_t 布局**：RM 沿用了 Linux RISC-V 的字段顺序（`uc_flags, uc_link, uc_stack,
  uc_sigmask, uc_mcontext`，见 musl `arch/rm/bits/signal.h`）；`mcontext_t { __gregs[64];
  __pc; }` 合法且简单（RISC-V 把 pc 放在 gregs[0]；ARM64/x86-64 单独放 pc/rip；RM 单独放 pc 更直观）。
  **但 `docs/RM-ABI-v1.md` §5 还留着另一套 `rm_mcontext_t { gregs[64]; pc; flags; }` /
  `rm_ucontext_t { mcontext; sigmask; }` 的旧草案**，与 §8.3 及实现（`arch/rm/bits/signal.h`）
  冲突 → 已把 §5 改为指向 §8.3 的单一定义。
- **SA_RESTORER / handler 返回机制**：原 ABI 说"arch/rm 没有 SA_RESTORER"，但**没有说内核把
  handler 的返回地址设成什么**——rmsim 用固定 0xFFF000 的私有跳板，这只是模拟器私货，不是 ABI。
  对照：aarch64/x86-64/powerpc/s390x **定义 SA_RESTORER**（libc 通过 `sa_restorer` 提供
  `__restore_rt`）；riscv64/loongarch64 不定义，因为它们的**内核 vDSO** 里有
  `__kernel_rt_sigreturn`（内核把 ra 指向它）。RM **没有 vDSO**，所以正确路线是 SA_RESTORER
  （libc 的 `src/signal/rm/restore.s` 本来就有 `__restore`/`__restore_rt`，之前是死代码）。
  **本轮已补**：`arch/rm/bits/signal.h` 定义 `SA_RESTORER 0x04000000`；`k_sigaction` 变为
  `{handler@0, flags@8, restorer@16, mask@24}`（32 B，与 aarch64/x86-64/ppc/s390x 同构）；
  rmsim 读 restorer 并在投递时写 `ra`（无 restorer 时回退到固定跳板）。这样"handler 返回 →
  restorer → `rt_sigreturn(139)`"成为 ABI 定义的行为，而不是模拟器特例。
- 其他对照：`sigsetsize = 8`（内核 sigset 64 位）与六家一致；`SA_ONSTACK`、`SA_NODEFER`、
  `SA_SIGINFO` 值沿用 asm-generic ✓。
- **无 vDSO**（§7）：若将来加 vDSO，则可改回"内核提供 restorer"，但要同时定义
  `AT_SYSINFO_EHDR` 与 vDSO 符号；当前用 SA_RESTORER 更简单，推荐保持。

## 6. 栈对齐与初始栈（**已修**）

- 发现 1：`RMFrameLowering` 构造器写的是 `StackAlignment=Align(8)` 且没给
  `TransientStackAlignment`（默认 1）→ 有调用的函数帧按 8 对齐，**叶函数按 1 对齐**（实测
  `addi r18, r18, -1`）。而 `RMCallingConv.td` 的栈槽是 8、DataLayout 是 `S128`（16）、
  ABI 文档 §3 写 8、ISA 手册 ABI 章写 16、信号帧按 16 对齐——**五处说法不一**；且 `i128`
  对齐 16 与 8 字节栈冲突。
- 发现 2：`rmsim` 的 `buildStack` 先 16 对齐再减 `(argc+1+3)*8 + 14*8` 字节 →
  **入口 sp 是否 16 对齐取决于 argc 奇偶**（argc 奇数时 8 对齐）。Linux 所有现代架构在进程
  入口都保证 16 对齐（RISC-V/AArch64/x86-64 由内核 `create_elf_tables` 对齐）。
- 修复（本轮）：`RMFrameLowering` 改为 `StackAlignment=Align(16)` + `Transient=Align(16)`
  （与 RISC-V 的 `getABIStackAlignment` 同样同时设两者）；`buildStack` 把整块按 16 对齐；
  ABI 文档 §3 改为 16。**对照**：RV/ARM/x86-64/POWER/LoongArch 都是 16（s390x 是 8）。
  改后手册（已是 16）与实现一致；i128/信号帧/未来向量扩展的 16 对齐要求也自洽。
- 剩余：`CCAssignToStack<8,8>` 的栈槽仍 8 对齐（参数自然对齐最小 8，与 RV 一致）✓ 无需改。

## 7. ABI 版本 / ELF / auxv / 进程入口

| 项 | RM | 主流 | 评价/建议 |
|---|---|---|---|
| EI_CLASS/DATA | ELF64、小端 | 全部 ELF64 LE（除部分 BE 变体） | ✓ |
| e_machine | **EM_RM = 0x4D52 → 0xCD52**（0x8000+ 处理器特定区 + 'RM'） | IANA 官方：RV 243、AArch64 183、x86-64 62、PPC64 21、s390 22、LoongArch 258 | **第三轮已改**：原 0x4D52 落在 IANA 官方未分配段，将来可能与官方分配撞车；现改为 `0x8000 | 'RM'` = 0xCD52（处理器特定区，`EM_ALPHA` 0x9026 先例），低 16 位仍含 'RM'。`ELF.h`/补丁/`RMELFObjectWriter`/rmsim/检查脚本/`spike-rm` 加载器已同步；公开前可向 IANA 登记正式值 |
| e_flags | **0x301**（bits0–7 = 1 ABI v1；bit8 = 入口 r63=0；bit9 = 硬件浮点） | 多数 0；RISC-V 用它表达 RVC/浮点 ABI；**POWER 用 e_flags=2 区分 ELFv1/v2** | **第三轮已写**：`RM::calcEFlags()` 返回 0x301，可执行/共享库统一写 0x301（`e_flags==0` 的旧产物按 v0）；`.o` 暂为 0（对象级需 `TargetStreamer`，见 §11）；内核/加载器可校验 `(e_flags & 0xff) == 1` |
| auxv | 现提供：AT_PHDR/PHENT/PHNUM/PAGESZ/BASE/ENTRY + **本轮补齐** AT_UID/EUID/GID/EGID(0)、AT_HWCAP(0)、AT_CLKTCK(100)、AT_SECURE(0)、AT_RANDOM(16B)、AT_EXECFN；**无 AT_SYSINFO_EHDR**（无 vDSO） | Linux 常规集：上述 + AT_HWCAP/2、AT_PLATFORM、AT_RANDOM、AT_EXECFN、AT_SECURE 等 | 补齐后与 musl/glibc 的期望一致（`AT_RANDOM` 之前缺失，`__init_ssp` 只能拿到 0 → stack canary 弱）。**建议把"内核必须提供的 auxv 项"写进 ABI**，并定义 HWCAP 位（无扩展时 0） |
| 进程入口栈 | `sp → argc, argv[], NULL, envp[] NULL, auxv`（与 RISC-V/Linux 一致） | 全部 Linux 相同 | ✓；文档已写（`RM-ABI-syscall.md` 的初始栈小节 ✓，建议搬进 v1） |
| vDSO | **无** | 六家都有 vDSO（至少 clock_gettime/gettimeofday/time） | 无 vDSO 是简化：时间类全部 syscall（慢但正确）。**建议在 ABI 明确写"无 vDSO"**，并预留 AT_SYSINFO_EHDR=0 的语义；将来若要加（时钟/时间性能），需按 Linux 惯例定义 vDSO 符号表与版本 |
| PT_GNU_STACK | 已生成 `PT_GNU_STACK RW`（非可执行栈）✓ | 全部 | ✓ |
| GNU property/BTI/CFI | 无 | AArch64 BTI/PAC、x86 CET 有；RV/LoongArch 暂无 | 新架构可先没有；若将来要加，预留 `.note.gnu.property` |

## 8. 动态链接与重定位

| 项 | RM | 参照 | 评价 |
|---|---|---|---|
| PLT 项 | 16 B：`auipc/addi/ld/jalr`（r7 临时） | RV 16B（auipc/ld/jalr + relax）、AArch64 16B、x86-64 16B、LoongArch 16B；POWER 16B；s390x 32B | ✓ 16B 主流尺寸 |
| PLT 头/懒绑定 | 无 PLT 头（`pltHeaderSize=0`），无懒绑定（ldso 加载时全解析） | 多数有 PLT 头/懒绑定（x86-64 16B 头 + GOT[1]/[2]）；RISC-V 可选；musl 的 ldso 本身是 eager 重定位 | 自洽简化；与 musl 匹配；无法利用"未调用函数不解析"（dlopen 大量符号的库略慢）✓ |
| GOT 头 | 无；`_GLOBAL_OFFSET_TABLE_` 未定义；GOT 槽按需分配 | RV/AArch64/LoongArch 的 GOT[0] 保留给 `_DYNAMIC` | 因为 RM 的全局访问都能 PC 相对（auipc）或 GOT_PCREL 物化，不需要 GOT 基址寄存器；**缺 `_GLOBAL_OFFSET_TABLE_` 意味着 BD 模型 / 手写 asm 取 GOT 基址要自己 auipc**；可在文档写明"不提供 `_GLOBAL_OFFSET_TABLE_` 符号" |
| GOT 槽内容 | 可抢占 → `R_RM_GLOB_DAT`；本地 → `R_RM_RELATIVE` | 同（RELATIVE/GLOB_DAT） | ✓ |
| 重定位粒度 | **一整段地址物化一条重定位**：`R_RM_ADDR`（lu12i+2×addi，12B）、`R_RM_PCREL_ADDR`/`GOT_PCREL`/`TLS_*`（auipc+addi，8B） | RV：HI20 + LO12 两条（可松弛 auipc+addi→addi）；AArch64：ADRP+ADD 两条；PPC：HA/LO 两条；MIPS：HI16/LO16 成对；x86-64：单指令 PC32 | 可行、自洽（链接器直接补整段），**但不是主流模型**：① 无法做链接期松弛；② `objdump -r`/`--emit-relocs`/`objcopy`/调试器 只看到一条重定位落在首指令上；③ 无法与"字段级"工具（二进制重写/热补丁）配合。**建议在 psABI 里写明"R_RM_ADDR 同时修补 `+0/+4/+8` 三条指令"**（`RM.def` 有注 ✓，但应进 ABI 文档） |
| 松弛 | 无 | RV 有（代码密度优化）；ARM64 有（ADRP→NOP 等）；LoongArch/PPC/s390 也有若干 | 无松弛对固定 32 位 ISA 影响小（没有 RVC），但 auipc+addi 两指令本可省 1 条（如 2KB 内偏移用单条——RM 没有 `addi rd,pc` 所以省不了，除非定义短形式）；**建议：不引入松弛没问题，但把理由写清** |
| TLS 重定位 | TPOFF@13、DTPMOD64@14、DTPREL64@15、GD@17、IE@18 | RV：TPREL_HI20/LO12、TLS_GD_HI20 等一整套；x86-64：TPOFF32/GOTTPOFF/DTPOFF 等 | RM 的 5 条覆盖 LE/IE/GD/LD 全部模型，且格式与 ELF 通用 TLS 语义一致 ✓；**与 RV 比更少** |
| DTP_OFFSET/TPOFF_K | 0 / 0 | RV 0x800 / 0；POWER 0x8000 / -0x7000；x86-64 默认 / — | RM 无偏移魔术，musl ldso 直接支持 ✓ |

## 9. 线程与 futex

- **clone 参数顺序**：RM = `(flags, stack, ptid, tls, ctid)`。对照实测：**RISC-V、AArch64 相同**；
  **x86-64、LoongArch 是 `(flags, stack, ptid, ctid, tls)`**（tls 在最后）；POWER/s390x 更特殊
  （函数指针/参数在寄存器/栈传递）。文档原写"与 RISC-V / x86-64 一致"——x86-64 写错，已改。
- **clone3**：asm-generic 编号表里 `__NR_clone3=435` 存在；**rmsim 第三轮已实现**（`struct
  clone_args` 前 64 字节、子线程 sp = stack+size、错误码 EINVAL/E2BIG/ENOSYS；M14 验收）；
  内核侧未实现。现代新架构应把 clone3 作为推荐路径（结构体传参，避免 5 寄存器参数顺序分歧）。
  ABI 已注明"新代码用 clone3；clone 的 5 参数顺序按本文"。
- **futex**：musl 只用 `FUTEX_WAIT/FUTEX_WAKE`（带 `FUTEX_PRIVATE` 位）；RM 只需 32 位 futex
  ✓；与所有对照一致。robust list（asm-generic 99/100）第三轮已在 rmsim 实现：`set_robust_list`/
  `get_robust_list` + 线程退出清理（`FUTEX_OWNER_DIED` + wake）；`pthread_mutexattr_setrobust`
  可用，持锁线程退出后 `lock` 返回 `EOWNERDEAD`（M14 验收）；内核侧未实现。
- **TLS 变体**见 §7：各线程 `tp` 不同，`__tls_get_addr` 用 `dtv` ✓。
- **信号掩码**：POSIX 要求线程级信号掩码（`pthread_sigmask`）；ABI 已写"内核/线程库按线程
  维护掩码"；rmsim 第三轮已改为每线程（`rt_sig*` 按调用线程、clone 继承掩码、`pthread_kill`
  走目标线程；M14 验收）；内核侧未实现。

## 10. 原子性与内存模型（**原为最大实现缺口 P0 — 本轮已修主要部分**）

> **本轮修复（2026-12-15）**：musl `a_cas` 用 `cas.w/cas.d`；编译器新增 32/64 位
> `atomicrmw` → `amo*.w/.d`、32/64 位 `cmpxchg` → `cas.w/cas.d`（`CAS_W`/`CAS_D`
> 的 rd 改为"期望值输入/旧值输出"的读写绑定，`ATOMIC_CMP_SWAP` 在 ISel 里选成 cas），
> clang 定义 `__GCC_HAVE_SYNC_COMPARE_AND_SWAP_4/8`。下面保留原分析，并标出剩余缺口。
>
> **第三轮补齐（2026-12-16）**：8/16 位 RMW/cmpxchg 真原子（AtomicExpand partword →
> 对齐 32 位 CAS 循环 / 带掩码 `amo*.w`；`Sub`/`Nand`/`FAdd` → cmpxchg 循环）；原子
> load/store 保留到后端按 MemoryVT 选择；按 ordering 在操作前后插 `fence`（release 前、
> acquire 后、`acq_rel`/`seq_cst` 两者；monotonic 不插）；
> `__GCC_HAVE_SYNC_COMPARE_AND_SWAP_1/2/4/8`；ABI 新增 **§8.5 内存模型与原子**；M13 验收。

- ISA：有 `amo*.w/.d`（add/swap/and/or/xor/min/max/minu/maxu）与 `cas.w/cas.d`（class 0
  group 4），以及 `fence`；**没有 LR/SC**。与 RISC-V（LR/SC，Zacas 才有 CAS）不同，但能力足够
  做原子库（CAS 是关键；x86-64 的 `lock cmpxchg`、s390x 的 `cs`、ARM64 的 LSE `cas` 先例）。
- 对照：六家全部由硬件原子原语实现 `a_cas`（RV lr/sc、ARM64 ldxr/stxr 或 LSE cas、x86-64 lock cmpxchg、
  POWER lwarx/stwcx.、s390x cs、LoongArch ll/sc）。
- RM 当前状态：
  * musl `arch/rm/atomic_arch.h` 原来用普通 load/store（注释说"RM 没有 CAS"）→ **错误**，
    多核/抢占内核下所有锁/引用计数都会丢更新。**本轮已改为 `cas.w/cas.d`**。
  * LLVM 后端：`shouldExpandAtomicRMWInIR` 只对 i64 返回 None（ISel 选 `AMO*_D`）；i32 atomicrmw
    与**全部 cmpxchg** 走 NotAtomic 展开（`shouldExpandAtomicCmpXchgInIR` 返回 NotAtomic）→
    编译器生成的 `__atomic_compare_exchange` 是**非原子**的 load/store；且
    `__GCC_HAVE_SYNC_COMPARE_AND_SWAP_*` 未定义（注释曾称"走 libatomic 调用"，实际是内联展开，
    注释也已更新）。
  * 影响面：rmsim 是单核协作调度，所以 pthread 测试全绿；真实多核/可抢占内核下，atomic 与锁会错。
- **已做**（见本节开头）：i32/i64 RMW → AMO；i32/i64 cmpxchg → CAS；`__GCC_HAVE_SYNC_COMPARE_AND_SWAP_4/8`；
  musl `a_cas`/`a_cas_p` 用 `cas.w/cas.d`。实现细节：`CAS_W/CAS_D` 采用 RISCV Zacas
  `AMOCAS` 的写法——`(outs GPR:$rd_wb), (ins GPR:$rd, ...)` + `Constraints = "$rd_wb = $rd"`；
  `ISD::ATOMIC_CMP_SWAP`（由默认 Expand 的 `ATOMIC_CMP_SWAP_WITH_SUCCESS` 拆出）在选择器里
  按 `(cmp, swap, ptr)` 建节点。测试 M12 反汇编确认 `cas.w/cas.d/amo*.w/.d` 已出现。
- **剩余（非阻塞，性能/范围）**：
  1. `seq_cst` 用"操作前后全屏障"实现（正确但保守、略慢）；ISA 若不定义 aq/rl 位，这就是等价于
     RISC-V `fence rw, rw` 的标准做法；将来若加 aq/rl 编码可优化。
  2. `<32` 位 RMW 与 `Sub`/`Nand`/`FAdd` 走 CAS 循环（性能低于原生指令）。
  3. 无 128 位/向量原子；无 libatomic（不需要）；C++ 标准库未验证。
- 注意 `cas.w` 的语义是"`rd = 期望（输入）/旧值（输出）`、`rs2 = 新值`、`rs1 = 地址`"
  ——与 RISC-V Zacas `amocas` / x86 `cmpxchg`（rax 隐式）一致，很自然；用它写 `a_cas` 只需
  `old = t; cas.w old, s, (p)` 一条内联汇编 ✓。


## 11. 文档一致性问题清单（已修 / 待修）

**已修（第一轮：ABI 评审）**
- ABI §3 栈对齐 8 → **16**；实现 `RMFrameLowering` 8/1 → **16/16**。
- ABI §5 删除重复/过时的 `rm_mcontext_t/rm_ucontext_t` 定义 → 指向 §8.3 单一布局。
- ABI §4 "第二个返回值 r22 / 除 r21(及 r22) 外保留" → 改为"仅 r21 被改写，其余（含 r22）保留"
  （与 musl `syscall_arch.h` 只声明 x0 输出、RISC-V/LoongArch/AArch64 一致）。
- ABI §8.4 clone 顺序"与 RISC-V / x86-64 一致" → **RISC-V / AArch64**；注明 x86-64/LoongArch 不同。
- ABI §8.3 "没有 SA_RESTORER" → 定义 **SA_RESTORER 0x04000000**，`k_sigaction` 新布局
  （handler@0/flags@8/restorer@16/mask@24），handler 的 ra = sa_restorer（rmsim 同步）。
- ABI §6/§8.2 补"Variant 2 与 x86-64/s390x 同；RV/ARM/POWER/LA 是 Variant 1"。
- `docs/RM-ABI-syscall.md`（v0）标为**已被 RM-ABI-v1 §4 取代**，修掉"除 r16/r18 外全破坏"的错误行。
- `docs/RM-ABI-r63.md`：`addi r63, r0, 0` 是错的（r0 不是零）→ `lu12i r63, 0`。
- `RMRegisterInfo.cpp` 注释"r63 由 emitPrologue 在入口清零"已过时（现已提升为进程入口不变量）。
- `RMISelLowering.cpp` / `clang/RM.*` 注释"没有 CAS / 走 libatomic 调用"过时 → 已改。
- rmsim `buildStack`：入口 sp 恒 16 对齐；auxv 补齐（见 §7）。
- musl `atomic_arch.h`：a_cas/a_cas_p 用 `cas.w/cas.d`；`signal.h` 加 `SA_RESTORER`。

**已修（第二轮：原子 + 结构体传参）**
- **结构体传参**：新增 clang `RMABIInfo`（`clang/lib/CodeGen/Targets/RM.cpp`）——≤16B 聚合
  进 2 个寄存器（返回 r21/r22）、>16B 按引用 + sret、`va_arg` 同步；ABI 文档 §3 与实现一致。
- **编译器原子**：32/64 位 atomicrmw → `amo*.w/.d`、32/64 位 cmpxchg → `cas.w/cas.d`
  （TableGen `CAS_W/CAS_D` 改成 `(outs $rd_wb), (ins $rd, ...)` + `Constraints = "$rd_wb = $rd"`；
  `ATOMIC_CMP_SWAP` ISel）；clang 定义 `__GCC_HAVE_SYNC_COMPARE_AND_SWAP_4/8`。
- **验收**：新增 M12（`_tools/m12-abi.sh`）——CAS/AMO 指令、`__sync_*`、pthread 原子计数；
  ≤16B/>16B 结构体传参/返回/变参/栈溢出/函数指针/`ldiv_t`（静态+动态）。

**已修（第三轮：ABI 收尾 + 真原子 + rmsim 用户态补齐）**
- **e_flags/EM_RM**（§7）：`e_flags = 0x301`（`RM::calcEFlags()`）；`EM_RM = 0x4D52 → 0xCD52`
  （`ELF.h`/补丁/`RMELFObjectWriter`/rmsim/检查脚本/`spike-rm` 加载器）；musl
  `crt_arch.h` 补 `lu12i r63, 0`。
- **剩余原子**（§10）：8/16 位 RMW/cmpxchg、`Sub`/`Nand`/`FAdd`、原子 load/store、ordering
  `fence`；`__GCC_HAVE_SYNC_COMPARE_AND_SWAP_1/2/4/8`；ABI §8.5 内存模型；`_tools/m13-abi2.sh`。
- **线程级信号掩码 / clone3 / robust list / 虚拟时钟 + futex 超时**：rmsim 全部落地；
  `_tools/m14-rmsim.sh` 验收。
- **文档/脚本一致性**：ABI §2/§7/§8.4/§8.5/§9、README 缺口表、`check-elf-v13.py`/
  `check-linked-elf.py`/`check-link-v13.sh` 的 EM_RM 值、`spike-rm` 构建脚本（含旧 0x4D52
  补丁升级）。

**待修 / 待定（建议按序）**
1. 内核侧实现（特权架构、信号、clone/futex）；rmsim 的 `fork`/`execve`/`wait4`、vDSO、页保护。
2. `.o` 的 `e_flags`（当前链接产物 0x301、对象 0；需目标流/`TargetStreamer`，RISC-V 同款路径）。
3. 清理 `llvm-target/RM-mc/clang/`（旧副本，与 `M7/clang/` 不一致）；`arch/rm` 源文件
   只在 `M7/musl/` 维护（避免"改错副本"）。
4. C++ 标准库 / compiler-rt / sanitizer；向量扩展；公开前向 IANA 登记 `EM_*`。

## 12. 附：评审中落的修正与验证

- **第一轮**：`RMFrameLowering.h`（16/16）、`RM-Tools/sim/sim.cpp`（入口栈 16 对齐 + 完整
  auxv + SA_RESTORER/restorer）、`M7/musl/arch-rm/atomic_arch.h`、
  `M7/musl/arch-rm-bits/signal.h`、clang/后端注释。
- **第二轮**：`RMInstrInfo.td`（CAS 读写绑定）、`RMISelLowering.h`（原子策略）、
  `RMISelDAGToDAG.cpp`（i32 AMO + ATOMIC_CMP_SWAP + RET 隐式使用）、`M7/clang/RMCodeGen.cpp`（新，
  `RMABIInfo`）、`M7/apply-clang-rm.py`、`M7/clang/RM.cpp`（CAS 宏）、
  `RMInstrFormats.td`/`RMISel.td`/`RMISelLowering.cpp`（RET 隐式使用）、`_tools/m12-abi.sh`（新）。
  * 顺带修掉的编译器 bug（结构体返回暴露）：`RET` 伪指令原来写死 `Uses = [R21]`，
    在 -O2 下 2 寄存器返回（`[2 x i64]` 结构体 / `__int128`）的 r22 的 COPY 被当死拷贝删掉
    （`ldiv` 只剩 `div`，rem 丢失）。改成 RISC-V 式：LowerReturn 把实际返回寄存器用
    `DAG.getRegister` 挂到 RET 上（`SDNPVariadic` + `SDNPOptInGlue`），ISel 透传为 RET 的
    隐式使用；void/单返回不再误当 r22 活值。
- 重建：LLVM 工具链、musl（ABI 变，全部重编）、rmsim。
- 验证：`accept-all --full`（M1–M12 全绿）、Malardalen 29/29、TACLe 20/20、BEEBS 16/16、
  Embench 16/16；M12 反汇编确认 cas.w/cas.d/amo*.w/.d 与 IR 签名（见提交说明）。

- **第三轮**：`llvm/include/llvm/BinaryFormat/ELF.h`（EM_RM 0xCD52）、`M4/lld/ELF/Arch/RM.cpp`
  （`calcEFlags()=0x301`）、`CodeGen/RMISelLowering.h`（原子策略：全宽 cmpxchg/RMW/load/store
  保留 + CmpXChg 循环）、`CodeGen/RMISelDAGToDAG.cpp`（AMO/CAS/LOAD/STORE + ordering fence，
  fence 链逐结果 `ReplaceUses`）、`M7/clang/RM.cpp`（CAS 宏 1/2/4/8）、`M7/musl/arch-rm/crt_arch.h`
  （入口 r63）、rmsim（`RM-Tools/sim/sim.cpp`：每线程信号掩码/待处理、虚拟时钟、futex 超时、
  clone3、robust list、EM_RM 0xCD52、`__NR_nanosleep=101`）、`_tools/m13-abi2.sh`（新）、
  `_tools/m14-rmsim.sh`（新）、`_tools/check-elf-v13.py`/`check-linked-elf.py`/
  `check-link-v13.sh`/`spike-rm/build-rm-spike.sh`（EM_RM 值与 e_flags 检查）。
  * 重建：LLVM 工具链（`llc clang lld llvm-mc llvm-readobj llvm-objdump llvm-nm`）、musl（crt +
  全量重编）、`spike-rm`、rmsim。
  * 验证：`accept-all --full`（M1–M14 全绿）、Mälardalen 29/29、TACLe 20/20、BEEBS 16/16、
    Embench 16/16；M13/M14 全部断言通过。

## 13. 参考数据来源（本机）

- musl 1.2.5：`arch/{rm,riscv64,aarch64,x86_64,powerpc64,s390x,loongarch64}/{pthread_arch.h,
  reloc.h,atomic_arch.h,syscall_arch.h,bits/signal.h,bits/setjmp.h,bits/float.h}`；
  `src/thread/*/clone.s`；`src/internal/{atomic.h,futex.h,ksigaction.h}`；`src/env/__libc_start_main.c`；
  `src/fenv/fenv.c`。
- LLVM 23.1.7：`lib/Target/{RISCV,AArch64,X86,PowerPC,SystemZ,LoongArch}/*CallingConv*.td`、
  `*FrameLowering*.cpp`；RM 后端见 `llvm-target/RM-mc/`。
- Linux 约定：asm-generic syscall 编号/`SA_*`/`AT_*`；各架构内核 ABI（RISC-V psABI、
  AAPCS64、SysV x86-64、ELFv2 ppc64、s390 ABI、LoongArch psABI）。
