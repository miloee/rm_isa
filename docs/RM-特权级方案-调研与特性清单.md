# RM 特权级方案：调研与特性清单

> 状态：调研稿 v0.15（2026-12-17）。**硬约束：VPN 固定 1GB 粒度（26 位）不改**。v0.1 的「降到 4KB 粒度」推荐作废，改用 §3.2 的①+CPU 增强路线；§2.4 特权级优劣势、§2.5 用户态 agent 域机制区分、§2.6 常驻 agent 生态分析（纠正「常驻用进程就够」的误判）。
>
> 输入：
> - 现有 RM：标量卷 v1.3.1（class 4 SYSTEM：CSR 12 位 + SYS imm18 0–7；funct3 3–7 预留；class 7 整类 1024 槽预留；64 位空间预留）；ABI v1（已按 M/S/U 三级模型设计，`ecall`、r28/r21–r26 系统调用，r63 为软件零寄存器）。
> - 可变页大小 MMU 规范（2026-12-13）：56 位 VA / 52 位 PA / 4KB–8TB 任意 2^k 页 / 变粒度 m 页表 / x86 同位 PTE / ASID / TLB 失效语义；其原生场景是云端 3D DRAM 推理加速器的单地址空间 MMU。
> - RISC-V、Arm A-profile 与 M-profile、x86-64、LoongArch、MIPS、POWER、s390x 的特权模型，以及若干 RISC-V 厂商核的实际取舍。
>
> 读法：只想要结论看 §1；明天要拍板看 §6；挑特性看 §4（按编号）；想直接照做看 §5。§2/§3 是调研依据。

## 1. 结论摘要

1. **级数**：主流是 2–4 级。对「能跑 Linux」的 RM，**M/S/U 三级 + RISC-V 兼容的 CSR 分区与 trap 编码**是成本最低、可借鉴代码最多的选择。2 级（M+U 或 S+U）足够 MCU / 加速器 / 自制小内核，有 MIPS、s390x、x86 实际用法、ARMv8-M 的先例。4 级（+H 虚拟化、+安全世界）建议**只预留编码与 CSR 编号，v1 不实现**。
2. **硬约束：VPN 保持 26 位 / 1GB 粒度不变**。这份可变页 MMU 规范的独有价值在「页大小写进 PTE + 每层项数可变（m 6–13）+ 一项一页 + x86 同位 PTE」，对大块映射很好；代价是 4KB 页会占掉整个 1GB 区域号，在 1GB 步长 TLB 下同一区域最多缓存 16 个 4KB 页。**接受它**——RM 面向加速器/大块场景，进程页表不必密集小页。
3. **技术上最好的路线（VPN 不变）**：§3.2 的**①原样 + CPU 增强**（不是 v0.1 的降粒度）。原样保留 1GB  VPN，在其上补：PTE 的 D 位（bit6）与 G 位（bit3）、ASID 8→16、TLB 维护指令编码与特权、F1–F9→trap cause 映射、A/D 位策略。这样**不动规范的字面几何**（§1/§3/§5/§A 全部不改），只新增特权侧与 CPU 侧的外围；对比②改粒度要重写整份规范文字、③双模式要两套 walk+PTE+TLB、④不做 MMU 则留下页保护空洞。详见 §3.2 的对比表。
4. **建议第一批**（「最小特权闭环」，约 2–3 天）：A1–A3（三级 + CSR 规则 + 状态 CSR）+ B1–B5、B6、B10、B11（cause / 入口 / 保存 / mret·sret / 基本异常 / r63 入口处理 / ecall）+ J1–J4（LLVM 编码、rmsim、spike-rm、M15 验收）。它把「ecall → 内核 → 返回」和权限检查跑通，不依赖 MMU。
5. **第二批**（「内核就绪」，再约 2–3 天）：B8 委托 + E1–E4（本地 timer/IPI + 外部中断控制器 + 中断 CSR/入口）+ F1–F3（复位、M 固件、SBI 最小集）+ C1（PMP，可选）。没有 M 固件的自包含小内核可以省掉 SBI，由 S 直接管中断。
6. **第三批**（「Linux 风格 MMU」，再约 4–6 天）：D1–D9、D11 落到 rmsim/spike-rm + A5 计数器 + J4 的 MMU 用例。至于「最小内核跑 musl」（J6）是另一个量级（+1–2 周）；真正的 Linux 移植（J7）是周–月级，要内核 `arch/rm`、驱动、DTS、内核构建工具链，应与「特权规范」分开估。
7. **仍需你确认**：RM 是走「Linux 风格 CPU」还是「单地址空间加速器」。若是后者，特权级不需要 M/S/U，走 §4.K 轻量 profile；若是前者，按 §2.4 的三级 + 委托方案。MMU 本身两种目标都按①原样（VPN 1GB 不变）。
8. **「U 之下的 agent 级」= 低于 U 的执行态 A**（推荐编码为 **U+agent 子态位**，语义上 A<U；也可是真第四级），用 PTE 的 AG 位做授权：U 经 `mmap/mprotect(PROT_AGENT)`（或 `agent_grant/revoke`）授权 → S 内核落表 → agent 运行时自动按 AG 位检查；故障经内核信号报 manager（§2.7.3/§2.10/§2.12）。**不是与 M/S/U 正交的域**。常驻 agent 更需要它（§2.6）。

## 2. 各家特权模型调研

### 2.1 总表

| 架构（代表厂商） | 特权级 | 当前态 / 切换 | 控制寄存器 | 陷阱入口 / 返回 | 内存保护 / MMU | 中断 | 虚拟化 / 安全 |
|---|---|---|---|---|---|---|---|
| **RISC-V**（SiFive、T-Head、Andes、Nuclei、StarFive、香山等） | M / S / U（+ H 可选、D 调试） | CSR 隐式当前态；MPP/SPP 记录遗留态；`mret`/`sret` | 12 位 CSR：`[9:8]` 最低特权、`[11:10]=11` 只读；mstatus/medeleg/mideleg/mtvec/mepc/mcause/mtval/mscratch/… | `mtvec`/`stvec`（direct/vectored），trap 写 epc/cause/tval+状态，不写 GPR；xRET 返回 | PMP（16/64 区，TOR/NA4/NAPOT，L 锁，M 绕过）；Sv32/39/48/57 页表（R/W/X/U/G/A/D/V，satp：MODE+ASID 16+PPN）；Svpbmt/Svnapot/Svadu/Svukte/Svvptc | CLINT（timer+IPI）+ PLIC；或 AIA（APLIC+IMSIC）；mip/mie/mideleg；SBI 由 M 固件代理 | H 扩展（VS/VU、hgatp 两阶段）；Smstateen、Smepmp、Smdbltrp/Ssdbltrp、Sstc、Zicntr；SBI 固件接口 |
| **Arm A-profile**（Arm、高通、苹果、飞腾/鲲鹏等） | EL0 / EL1 / EL2 / EL3 | PSTATE.CurrentEL；SPSR_ELx 记录遗留；`ERET` | 系统寄存器（S3_… 编码）；VBAR_ELx、ELR_ELx、SPSR_ELx、ESR_ELx、FAR_ELx、SCR_EL3、HCR_EL2、TTBR0/1_EL1、TCR_EL1、MAIR_EL1、ASID | 异常向量表（VBAR + 偏移）；同步/中断/Serror；ERET 恢复 PSTATE | 4K/16K/64K 粒度；TTBR0/TTBR1 双根 + ASID；EL1&0 两阶段（stage1+stage2）；48/52 位 VA、52 位 PA；AP[2:1]、UXN/PXN、AF、nG、contiguous；硬件 A/D | GICv3/v4 + generic timer；DAIF 屏蔽位；中断路由到 EL；FIQ/IRQ/Serror | TrustZone（Secure/Non-secure）；RME（Root/Realm 世界）；MTE/PAC/BTI；PMU；RAS；调试/追踪 |
| **Arm M-profile**（Cortex-M 等 MCU） | Thread（特权 / 非特权）+ Handler，共 2 级 | CONTROL.nPRIV；MSP/PSP；EXC_RETURN | 系统寄存器（xPSR、PRIMASK/FAULTMASK/BASEPRI、CONTROL、VTOR、SHPR…） | 向量表（VTOR + 偏移）；异常/中断自动压栈 + EXC_RETURN 返回 | 无 MMU；MPU（PMSA v7/v8，区域可配）；TrustZone-M（SAU/IDAU，Secure/Non-secure） | NVIC + SysTick；优先级/抢占 | TrustZone-M；可选 FPU 惰性压栈 |
| **x86-64**（Intel、AMD、兆芯、海光） | ring 0–3（CPL = CS.RPL；门描述符 DPL 检查） | CS.RPL / CPL；SYSCALL/SYSRET、SYSENTER/SYSEXIT、中断门/陷阱门 | MSR（STAR/LSTAR/CSTAR/FMASK、EFER、GS_BASE/KERNEL_GS_BASE、CR0/CR3/CR4）；IDT；TSS/IST | IDT + 门；硬件压栈（SS/RSP/RFLAGS/CS/RIP，可切栈）；IRET；SYSCALL 不换栈、破坏 rcx/r11 | 4 级（PM L4）或 5 级（LA57）页表；4K/2M/1G；CR3 + PCID；PTE：P/RW/US/PWT/PCD/A/D/PAT/G/全局/NX/PK；硬件置 A/D；SMEP/SMAP/UMIP/PKU/CET | APIC/x2APIC（LAPIC + IOAPIC/MSI）；IDT；优先级；NMI/SMI/MCE | VMX/SVM（root/non-root + EPT/NPT）；SMM（ring −2）；TDX、SEV-SNP 机密 VM/TME 内存加密；IOMMU（VT-d/AMD-Vi） |
| **LoongArch**（龙芯） | PLV0–PLV3（Linux 用 PLV0 内核 / PLV3 用户；PLV1/2 常规几乎不用） | CRMD.PLV / PRMD.PPLV；ERTN 返回 | CSR（CRMD、PRMD、ECFG、EENTRY、ERA、BADV、ASID、TLBIDX/TLBEHI/TLBELO0/1、PGDL/PGDH、DMW0–3…） | 异常入口（EENTRY）+ 每异常偏移；ERTN | TLB 式 MMU + **软件 refill**；TLB 项带 PS/页大小（大页）；ASID；DMW 直接映射窗；G 位 | 本地定时器、IPI、外部中断控制器（如 extioi/PCIe MSI） | LVZ 虚拟化（root/guest 模式、GSTAT 等） |
| **MIPS**（MIPS / 龙芯早期） | Kernel / Supervisor / User（Status.KSU 2 位） | KSU + Status 的 UM/EXL/ERL；CP0 | CP0：Status、Cause、EPC、BadVAddr、EntryHi/Lo、Context/XContext、PageMask、Wired、Count/Compare… | 异常向量（BEV + 偏移，带偏移槽）；ERET | TLB 式 MMU，**软件 refill**；PageMask 可变页（4KB–256MB+）；TLB 项 G 位；ASID 8 位；无硬件 walk | CP0 Cause/Status 中断位；外部中断控制器（依 SoC） | VZ 虚拟化 |
| **POWER**（IBM） | Problem state（MSR.PR=1）/ Privileged（含 Supervisor）/ Hypervisor（HV）/ Ultravisor（UV，POWER9+） | MSR.PR/HV/UV；SRR0/1 | SPR（MSR、SRR0/1、DAR、DSISR、HID、LPCR、PID、PTCR、…） | 异常向量（按中断类）；rfid 返回 | 哈希页表（HPT）或 radix 树 MMU（POWER9+）；段表/SLB；LPAR 分区 | XIVE（POWER9+）；IPI；timer | LPAR、PEF/ultravisor（安全 VM） |
| **s390x**（IBM Z） | Problem state / Supervisor state（PSW 位） | PSW.problem bit；PSW 新/旧；LOAD PSW 类指令 | 控制寄存器 CR0–CR15（CR1=ASCE）、PSW、前缀寄存器、前缀区、访问寄存器 | PSW 新值（含中断码）+ 新 PSW 装载；SVC/Program 等中断 | DAT：region 3/2/1 表 + segment 表 + page 表（4KB 页、1MB/2GB 大页）；**storage keys**（4KB 块 4 位访问键 + fetch-protection + R/C 位）；访问寄存器/home space | 中断子类（I/O、外部、SVC、program、machine check…）；PSW 屏蔽位 | PR/SM、SIE（解释执行）；LPAR |
| **加速器 / GPU**（NVIDIA、AMD、Intel、自研） | 无 M/S/U；firmware / host / workload（context）角色 | 配置阶段 → 运行阶段；context/stream 切换 | 控制寄存器 + 上下文页表指针；配置锁 | fault 上报（类型/VA/ASID/访问类型）→ 中断/消息队列 | 每 context 页表 + IOMMU/PASID + ATS；设备侧翻译缓存；权限位少（V/W/U/NX 类） | MSI/MSI-X、fault 中断 | SoC 防火墙/IOMMU；安全启动；机密计算（可选） |

### 2.2 逐家要点与可借鉴处

- **RISC-V**：把「CSR 地址自带最低特权和只读属性」做到最简洁，内核处理 CSR 越权只需查地址位；trap cause 编号与 Linux 映射成熟（0 取指未对齐、1 取指访问故障、2 非法指令、3 断点、4/6 未对齐、5/7 访问故障、8/9/11 ecall(U/S/M)、12/13/15 页故障；中断高位=1：1/3 软件、5/7 定时、9/11 外部、13 计数溢出）；`medeleg/mideleg` 委托是 Linux 的命脉。PMP 是 M 固件与 S 内核隔离的标准答案。近年扩展提醒我们哪些是「后补」的坑：A/D 位软件/硬件策略（Svadu）、Sstc、Smstateen（CSR 访问细粒度开关）、Smepmp（PMP 加强）、Smdbltrp/Ssdbltrp（双陷阱）。厂商核多数实现 M/S/U 子集 + PMP + PLIC/CLINT；MCU 级只做 M(+U)+PMP（如 Nuclei ECLIC、部分 SiFive E 系列）。
- **Arm A-profile**：EL0–EL3 四级，但 Linux 只用 EL0/EL1（无虚拟化时 EL2/EL3 由固件/安全监控占据）；**TTBR0/TTBR1 双根**把用户/内核高半区天然分开，ASID 在 TTBR 里——对 RM「单根 + U 位」是一个替代设计；硬件 A/D 位 + AF（Access Flag）；GIC 的 distributor/redistributor 模型、generic timer（每核 timer + 虚拟 timer）；TrustZone/RME 说明「安全世界」是独立一级，不适合塞进 M/S/U 三级里。
- **Arm M-profile**：证明 2 级（Thread/Handler + 特权/非特权）也能构成完整 OS 模型（RTOS）；MPU 是低成本保护；自动压栈/EXC_RETURN 简化了软件，但对 Linux 意义不大（Linux 期望软件保存上下文）。
- **x86-64**：4 个 ring 里 1/2 无人用 → **少设级数不是问题**；IDT + 硬件压栈/切栈、SYSCALL/SYSRET 的无栈切换 + per-CPU scratch、swapgs 等是性能妥协，RM 的 ABI 已选择「syscall 不改寄存器」（比 x86 好）；PTE 位布局（A/D 硬件置位、U/S、NX、PCID、SMEP/SMAP）是 RM 可变页规范 PTE 的直接来源；SMM/TDX/SEV 说明安全/虚拟化是独立大块；**5 级页表**与 52 位 PA 证明可以扩到 56 位 VA。
- **LoongArch**：PLV0–3 但 Linux 实际只用 0/3；TLB 式 + 软件 refill 是 MIPS 路线的延续，页表格式/分配器自由度大，但每个 TLB miss 都要进异常，Linux 移植复杂；DMW（直接映射窗）用于内核高半区固定映射——RM 若用可变页 MMU，内核 direct map 也可以参考；LVZ 用独立 guest/root 模式承载虚拟化。
- **MIPS**：PageMask 是「TLB 内可变页大小」的鼻祖；软件 TLB refill 证明可变页可行，但也说明**硬件 walk + 规范定义覆盖/对齐**（可变页规范正是这样）更适合 Linux 风格内核。
- **POWER**：problem state 与 privileged 二分 + hypervisor/ultravisor 叠加；radix 树（POWER9）替代哈希页表的历史说明「页表几何可以换代，但进程/地址空间接口要稳」；ultravisor 是「比 hypervisor 更高的可信层」——对应 ARM EL3/RME，说明将来如需机密计算，应该新增一级而非改 M/S/U 语义。
- **s390x**：只有 problem/supervisor 两态，却支撑成熟多任务 OS；**storage keys** 按 4KB 块给访问键 + fetch-protection + reference/change 位，是在页表之外的第二层保护，启发了「页表权限之外还要有物理内存标签」的安全设计；访问寄存器/home space 是多地址空间切换的一种做法。
- **加速器/GPU**：没有特权环，靠 context 页表 + IOMMU/PASID + fault 上报 + 固件/主机分工 + 配置只读锁做隔离。**这份可变页 MMU 规范的原生世界就是这里**；若给加速器设计「特权」，本质是角色/上下文隔离，而不是 M/S/U 三级。

### 2.3 对 RM 的借鉴结论

1. 实现 **M/S/U 三级**，编号沿用旧草案与 RISC-V：U=0、S=1、H=2（预留）、M=3；允许裁剪为 M/U 或只 M（MCU/加速器 profile 用 `mstatus` 能力位或单独 `mconfigid` 暴露）。
2. 系统寄存器用 **12 位 CSR 地址 + RISC-V 分区**（0x000–0x0FF U、0x100–0x1FF S、0x200–0x2FF H、0x300–0x3FF M、0x800–0xBFF 自定义、0xC00–0xFFF 只读）；`[9:8]` 最低特权、`[11:10]=11` 只读；主要 CSR 编号照抄 RISC-V（mstatus=0x300、mtvec=0x305、mepc=0x341、mcause=0x342、mtval=0x343、medeleg=0x302、mideleg=0x303、mscratch=0x340、mip/mie=0x344/0x304、sstatus=0x100、stvec=0x105、sepc=0x141、scause=0x142、stval=0x143、sscratch=0x140、satp=0x180、mhartid=0xF14 等），便于直接对照 RISC-V 文档与 Linux 移植经验。
3. trap cause 照抄 RISC-V 编号；trap 入口 `mtvec`/`stvec` 支持 direct/vectored；返回指令 `mret`/`sret` 放 SYSTEM 类（见 §4.J1 的编码建议）。
4. 中断走「本地 timer + IPI + 外部控制器」的 RISC-V 路线（CLINT 风格 + PLIC 风格）；Linux 路线保留 **M 固件 + SBI**，小内核路线允许 S 直管。
5. MMU 选可变页规范（或 CPU 化变体），不必重造字段风格；x86 同位 PTE 已足够 Linux 内核使用（Linux 对 x86 与 RISC-V 两套 PTE 语义都熟）。
6. 旧 XJ64 特权草案（`_t/out-of-scope/XJ64-Privilege-Manual.adoc`，11-30）里的 M/S/U、CSR 编号、cause、mret/sret 思路仍可参考；但其 Sv39 页表与旧编码（major 0x04 等）已过时，本次以 v1.3.1 编码 + 可变页规范为准。

### 2.4 特权级到底怎么选：各方案的优劣势（通俗版）

**特权级的本质**：硬件给软件分层，规定「谁可以执行什么指令、访问哪些内存」。层数不是越多越好——**每一层都要多一套 CSR、多一条陷阱路径、多一份验证工作**。失配的层数反而增加 bug 和开销。x86 的 ring1/ring2 几乎没人用、LoongArch 的 PLV1/PLV2 在 Linux 里也不用，就是活生生的例子。

**先纠正一个常见误解**：各家编号方向不一致，不能按数字对照。RISC-V 是 U=0、S=1、M=3（**数字越大越特权**）；Arm 是 EL0→EL3（同样越大越特权）；x86 是 ring0 最特权（**反过来的**）；LoongArch 是 PLV0 最特权（又反过来）。真正要比较的是「有几层、谁管谁」，不是数字。

| 方案 | 本质 | 优点 | 缺点 | 什么时候选 |
|---|---|---|---|---|
| **无特权级**（加速器/GPU 的配置态→运行态） | 没有陷阱；上电/配置阶段能写寄存器，进入运行态后锁定；靠 IOMMU/防火墙隔离 | 硬件最简单、无陷阱开销、无软件上下文切换 | 没有硬件强制的「内核/应用」隔离；出错只能复位；不能跑通用 OS | 设备侧 MMU、单地址空间推理芯片（对应 §4.K） |
| **两级：U + S**（x86 ring0/3、MIPS kernel/user、s390x problem/supervisor、RTOS） | 应用 U，OS 内核 S；ecall/syscall 直接进 S，中断由 S 直管 | 最少层数；无固件层、无 SBI 往返；性能和验证成本最低；概念最好懂 | 内核必须与固件合一：没有独立的可信固件层，无法用 PMP 之类的机制保护固件不被内核/外设改写；没有标准的虚拟化/安全世界落点；Linux 生态里没有 SBI 抽象 | 自包含小内核、MCU（ARMv8-M）、加速器控制 CPU、不需要 Linux 移植的项目 |
| **三级：M + S + U**（RISC-V Linux 主流） | M 是最底层固件（启动、PMP、timer/IPI、关机），S 是内核，U 是应用 | ① M 可用 PMP 保护固件自身，形成可信根/安全启动；② SBI 把固件能力标准化，内核可跨实现移植；③ **委托机制**（medeleg/mideleg）让 U 的 syscall/缺页直接进 S，不必每次绕道 M，性能接近两级；④ 机器级错误（ECC、看门狗）有确定的落点；⑤ Linux 移植路径成熟，现成代码最多 | 多一套 M 态 CSR/trap 状态与 mret 路径，验证量增加；没有 Sstc 时必须经 SBI 设定时器，有软件开销；需要额外维护一个固件二进制 | **RM 的目标既然是 Linux 风格，三级是正解**（本清单的推荐） |
| **四级：+H 虚拟化 / +安全世界**（Arm EL0–EL3、RISC-V H、x86 VMX/SMM） | 多一层 hypervisor（跑多个内核）或安全世界（TrustZone） | 能跑虚拟机/可信执行环境 | 两阶段地址翻译、更多 CSR、验证成本翻倍；单 OS 场景纯属负担 | 云 virtualization、TEE；**RM v1 只预留编号与 CSR 空间，不实现** |

**两个关键概念，一句话讲清**：
- **委托（delegation）**：没有委托时，U 的一次 syscall 要先陷入 M，M 再用软件转发给 S，返回时再走一遍——两次陷阱。有了 `medeleg/mideleg`，硬件直接把 U 的陷阱送到 S。**这是三级方案性能不比两级差的原因**。
- **mstatus 里的 MPP/SPP（previous privilege）**：陷阱发生时硬件记住「我是从哪一级进来的」，执行 `mret/sret` 时按这个记录返回原级。没有它，返回后不知道该回内核还是回用户。

**对 RM 的具体建议**：如果第一目标是「自有内核 + musl 程序」而不是立刻 Linux，可以先用两级（M+U，内核直接跑在 M）省掉 SBI；但 ABI v1 已经按 `ecall` 从 U 进 S 写死，且未来要接 Linux，所以**仍建议直接做三级 M/S/U，但把 SBI 压到最小集（timer/IPI/console/shutdown 5 个）**，用委托把常规陷阱直接送给 S。若 RM 的真实目标只是加速器，则不走任何 M/S/U，用 §4.K。
### 2.5 用户态管理的 Agent 隔离域：机制区分调研

**需求**：在 U 之下切一层「agent 级」，用页表给每个 agent 隔离出独立内存（乃至硬盘）空间，由用户态管理者创建并施加权限，**切换不经过内核**。

**先定位（v0.13 修正）：agent 是低于 U 的执行态 A（推荐 U+agent 子态位），不是「与 M/S/U 正交的另一根轴」。** 本节先盘点相关机制（保护键、用户态多页表根、能力指针/句柄、SFI）；其中「② 用户态多页表根」是**可选变体**（需要用户态自管页表/独立根），基础模型见 §2.10/§2.12（共享根 + PTE AG 位 + 内核落表）。

#### 2.5.1 五类机制的本质区别

| 类别 | 代表 | 隔离的是什么 | 用户态能建映射吗 | 用户态切换要陷内核吗 | 能隔离「独立地址空间」吗 | 硬件成本 |
|---|---|---|---|---|---|---|---|
| **① 保护键（key per page）** | Intel MPK/PKU（WRPKRU）、Donky（RISC-V PTE top bits + PMP） | 同一张页表上叠加访问权限 | 不能，映射仍由内核建 | 不陷（一条用户指令） | ❌ 只有一张 VA→PA，键只管权限 | 极低：PTE 几位 + 一个用户寄存器 |
| **② 用户态多页表根**（可选变体） | 多个 root + 句柄切换（用户态自管页表） | 整套 VA→PA 映射 | 受约束地能（域内可建，越界被挡） | 不陷（写句柄寄存器） | ✅ 同 VA 可映射不同 PA | 中：域表 + 每域范围检查 |
| **③ 能力指针（bounds+perm 随指针走）** | CHERI（128b capability）、CHERIoT | 每个指针的边界与权限 | 能，能力可派生子能力 | 不陷（纯用户态委派） | ✅ 能力就是边界 | 高：指针变宽、工具链/ABI 大改 |
| **④ 能力句柄（fd/令牌）** | Capsicum（fd 变能力）、CloudABI | 文件/对象级权限，不是页级 | 不涉及页表 | 不涉及 | ❌ 管不了内存页 | 低：复用 fd 表 |
| **⑤ 软件沙箱（SFI）** | WebAssembly、Native Client、ERIM 的 SFI 变体 | 纯软件检查每次访存 | 不适用 | 不陷 | ✅（独立线性内存） | 无硬件，但有执行开销（每次访存加边界检查） |

**快速决策树（按你的真实需求选）**：

```
要隔离什么？
├─ 只是「同一片内存里，可信代码 vs 不可信代码的读写权限」
│    → ① 保护键（MPK/Donky 风格）：最便宜，一条用户指令切换
├─ 「独立内存空间」：同一 VA 可指向不同 PA，用户态自己建表/改权限
│    → ② 用户态多页表根（你的原始想法）：需 PA 范围检查兜底
├─ 要「指针级」的细粒度边界，能自由派生子区间
│    → ③ 能力指针 CHERI：最安全，但要改 C ABI（远期）
├─ 只是「硬盘/文件空间隔离」
│    → ④ 能力 fd（Capsicum/Landlock）：与页表正交，单独做
└─ 不想动硬件、能接受运行开销
     → ⑤ 软件沙箱 SFI/WASM
```
#### 2.5.2 各类机制的优缺点与适用场景

- **① 保护键**：便宜、快、切换零陷阱（Intel 的 `WRPKRU` 是用户指令），但**做不到「独立内存空间」**——所有 agent 共享同一张 VA→PA，键只决定能不能读写。适合「同地址空间内的可信/不可信模块隔离」（ERIM、Donky 的沙箱场景）。Donky 的关键设计是把 RISC-V PTE 保留的高位当 domain key，用 PMP 防止 untrusted code 改页表，call gate 做跨域切换。
- **② 用户态多页表根**：同时满足「独立地址空间 + 用户态建表 + 切换不陷」；**难点是安全**（用户建表越权映射，见 2.5.3）。这是**可选变体**；基础模型用 A 态 + AG 位 + 内核落表（§2.10/§2.12）。
- **③ 能力指针**：最优雅的安全模型（指针自带边界，越界访问根本表达不出来），CHERI 已在 seL4/CHERIoT 上验证；但指针从 64 位变 128 位，**C 生态、ABI、编译器全要改**——对 RM 现阶段是过大改动，可作远期方向。
- **④ 能力句柄**：内存页隔离帮不上忙，但**正好解决你「硬盘空间隔离」那一半**：把 fd 变成不可伪造的能力（Capsicum），manager 持有根能力、给 agent 发子集。Linux 的 **Landlock** 也允许非特权进程自我限制文件访问（LSM 钩子）。这是和页表方案正交、需要组合的另一半。
- **⑤ 软件沙箱**：无需硬件改动，WebAssembly 每个模块有独立线性内存；但每次访存要做边界检查，开销和侵入性都高，且不适用于你这种「用户态自己管页表」的诉求。

#### 2.5.3 用户态建表的安全模型（路线②的核心难点）

用户态能建页表 = 必须防止它映射越界物理页。三种解法：

1. **每域 PA 范围约束（推荐）**：内核为每个域登记 `[base, bound)`，硬件翻译后检查 PA 落点，越界 fault；不能逐页 owner 标签，成本最低（类似 IOMMU 的地址范围检查）。用户可随便建表，但只能指向自己分到的区间。
2. **逐物理页 owner 标签**：按 PPN 查 owner，PTE 的 owner 必须匹配；更灵活但多一张标签表 + 每次 walk 查表。
3. **每次改 PTE 陷内核校验**：安全但每条表项写入都 trap，慢到不可用。**不建议**。

**明文边界**：无论哪种，agent 的页表内存本身必须受保护——不能让 agent A 改写 agent B 的页表。做法：页表所在物理页属于 manager 的域，agent 域范围内不含页表区；或给页表页打专门标签。

#### 2.5.4 硬盘空间隔离（与页表正交）

你引用的 MMU 规范明确「无换页、无进程切换」，所以**页表管不了磁盘**。磁盘隔离要单独走能力式 fd：内核给 manager 一组能力（目录/文件句柄），manager 向 agent 发子集（Capsicum 风格），内核在 fd 使用时做能力校验。**强行让页表隔离磁盘 = 实现 mmap/swap**，会引入 page fault → 块设备路径，与「无换页」前提冲突，不建议混为一谈。

#### 2.5.5 RM 上的落地建议（v0.13 修正：以下为「用户态自管页表 / 多根」可选变体）

> 说明：`udom`/`setdom`/域表/root arena/PA 范围检查属于**可选变体**（用户态直接管理 agent 页表、每 agent 独立根）。**基础模型**（§2.10/§2.12）是共享根 + PTE 的 AG 位 + 内核落表 + 用户态 gate 指令 + 故障经信号报 manager——不需要 `udom`/域表/PA 检查。变体在需要「独立地址空间 / 多 agent 互不可见」时再启用。

- 新 CSR：`udom`（用户可写句柄）、可选 `ucap`；域表（base/bound/root/ASID）由 S 内核持有，用户只写句柄。
- 新指令：`setdom`/`getdom` 放 SYSTEM SYS funct3=2 的 imm18 空闲号。
- 复用 TLB 标签：一域一根一 ASID；切域换根 + ASID。
- PTE 不动（域信息放根表项/CSR）；4KB 页仍独占 1GB 区域号。
- RM 特有：agent 编译代码须维持 `r63 == 0`；切域只换根不换 GPR。
- 变体最小原型：rmsim 里 4 域 root arena + `udom` + PA 范围检查 + 域间 TLB 隔离。

#### 2.5.6 参考

- Intel MPK/PKRU 与 Linux 实现：kernel.org/core-api/protection-keys.html
- Donky（RISC-V 域键 + PMP + call gate）：USENIX Security 2020
- ERIM（MPK 进程内隔离）：USENIX Security 2019
- CHERI / CHERIoT capability：cheri-cpu.org、cheriot.org
- Capsicum（fd-as-capability）：FreeBSD man capsicum(4)
- Landlock（非特权文件沙箱）：docs.kernel.org/security/landlock.html

### 2.6 常驻 agent 为什么更需要用户态隔离域（生态分析）

> **先纠错**：此前「常驻/重量级用进程或容器就够了」的判断是错的。错在用了「切换频率」当核心指标——那是短命 agent 的指标。对常驻 agent，核心指标是**长期共处的隔离持续性 + 细粒度的部分共享**，切换频率低反而让硬件机制的切换开销不再是障碍。

#### 2.6.1 重新审视：短命 vs 常驻，评价指标完全不同

| 指标 | 短命 agent（我上一版的假设） | 常驻 agent（你的场景） |
|---|---|---|
| 切换频率 | 高（一次推理切几十次） | 低（ agent 长期驻留） |
| 切换开销重要性 | 关键（要免陷、要快） | 不重要（切换本就少，机制可以做重） |
| 隔离价值 | 低（跑完就销毁，攻击窗口短） | **高（状态长期暴露，攻击窗口持续）** |
| 核心需求 | 快速创建/销毁 | **长期最小权限 + 部分共享** |
| 进程/容器是否够用 | **不够**（fork/exec 建/切太重，与「切换频繁」冲突） | **不够**（隔离粒度全有全无，缺部分共享） |

**两者都暴露进程/容器的短板**：短命重在开关/切换成本，常驻重在持续隔离 + 精细共享；硬件 agent 级 + 页表授权对两者都成立。

#### 2.6.2 进程/容器为什么不满足常驻 agent

1. **隔离粒度全有全无**：进程要么共享整个地址空间（无隔离），要么完全隔离（只能靠 IPC）。做不到「同一地址空间内、部分页共享、部分页私有」——而这正是常驻 agent 的常态：共享模型权重、私有 KV cache/上下文。
2. **共享数据靠拷贝/IPC**：常驻 agent 之间数据交换频繁，进程模型下每次要陷内核走 IPC 或共享内存映射，热数据拷贝代价高。共享页方案是零拷贝、同 PA 多映射。
3. **共存密度低**：几百个 agent 用几百个进程，内核调度实体、页表、内核栈开销都大；用户态域只要几个 CSR 和域表项。
4. **权限静态**：进程权限在 fork/exec 时定死，运行时动态授权/收回要新的内核对象；用户态域可由 manager 直接改根表项。
5. **调度语义错配**：常驻 agent 需要的是「一起驻留、按事件激活」，不是进程的「时间片轮转」；套进程模型会引入不需要的调度开销。

#### 2.6.3 「user level 特权级 + 共享部分 user 页」的精确定义（v0.13 修正）

**manager 在 U；agent 在 A（低于 U，推荐先编码为 U+agent 子态位）**——不是「都在 U」。隔离靠页表权限（AG 位）；共享靠同一页 U=1 & AG=1（共享根），或同一 PA 映射进多个根（独立根变体）。

```
manager (U) : 所有 U 页 + AG=1 的共享页 + 自己的私有页
agent (A)   : 仅 AG=1 的页（含共享页）；看不到 manager 私有页 / 页表
```

- 基础模型（共享根）：agent 与 manager 同 VA 布局，agent 只能碰 AG=1 的页；无需切根、无 TLB 重载。
- 扩展（独立根）：同 VA 可指向不同 PA；共享页同一 PA 映射进多个根；切根由 gate 带句柄完成。
- 多 agent：单 AG 位只分「用户 vs agent」；多 agent 互不可见需 per-agent ID 或独立根。
- 与 MPK 的区别：MPK 的 PKRU 是用户可任意写的寄存器（无上下级授权）；这里授权由 U 经内核落表，agent 不能改。

#### 2.6.4 与推理加速器场景的契合（关键洞察）

你的 MMU 规范背景（3D DRAM 推理加速器）与这个模型**高度契合**：
- **模型权重**：只读大块（512MB / 1GB / 8MB），所有 agent 共享 → 一个区域号一项；共享根时 U=1 & AG=1 同页共享，独立根时同 PA 映射多根；TLB 一项一块；
- **每 agent 私有状态**：KV cache / 上下文 / 临时激活，小块私有 → agent 根里的私有映射；
- **VPN 1GB 固定**反而是优势：大块权重正好对齐区域粒度，共享映射不需要切碎页表；
- 这正好是「共享 user 页 + agent 私有页」的教科书用例。

#### 2.6.5 关键设计问题（v0.13 修正）

1. **授权与落表**：基础模型由 S 内核写 PTE（用户经 syscall 发起），因此用户不能越权授权；只有「用户态自管页表」变体才需要 PA 范围检查/owner 校验。
2. **共享页 shootdown**：改 AG 位/权限要失效 TLB（内核 mprotect 自带 shootdown；用户态自管才需额外指令/广播）。
3. **故障转发**：agent fault/ecall 先 trap 到 S 内核（previous-priv=A），内核再通过信号报给 manager；handler 在 U/altstack 运行，可杀/修复后 sigreturn 恢复 A。
4. **r63 约定**：agent 编译代码须维持 `r63 == 0`；enter/exit 是 gate 切换（只换态/PC，不换 GPR），manager 给每个 agent 建好栈和入口。
5. **页表保护**：页表页在 manager 私有内存（AG=0），agent 不可读写；页表只由内核写（基础模型）。

#### 2.6.6 什么生态最适合（修正版）

**最适合的生态 = 「长期驻留的多个 agent 共享大块只读资产 + 各有私有状态」**：
- 多租户 LLM 推理服务（共享模型权重、隔离会话状态/租户数据）——与你的加速器背景直接对应；
- 长期运行的插件/skill 宿主（编辑器、IDE、浏览器内的常驻扩展）；
- 数据库/中间件的扩展宿主（共享 buffer pool，隔离扩展私有状态）；
- 任何「一个宿主进程 + N 个长期共处的不可信组件」的结构。

**不适合**：agent 之间完全无共享、或生命周期极短、或数量极少（≤2）的场景——那些用进程更简单。

**一句话**：常驻不是「不需要新机制」的理由，恰恰相反——常驻让隔离的**持续性价值**最大化、让切换开销的**重要性**归零，还引入了进程做不到的「细粒度部分共享」需求。用户态页表根 + 能力 fd 正是对症的底座。
### 2.7 三个追问：量身定做的理由 / 特权级的真实代价 / A 与 U/S/M 的关系

#### 2.7.1 「VPN 1GB 固定」为什么是量身定做

不是口号，是六条可核对的逐项对应：

| 常驻 agent 的访问特征 | 规范里的对应机制 | 结果 |
|---|---|---|
| 共享权重是大块（512MB / 1GB / 8MB），长期只读 | §2 `SZ` 任意 2^k，`SZ=17` 就是 512MB；§1 一个区域号最多一页 | **一个区域号一项**，不必拆成 13 万条 4KB PTE |
| 每 agent 私有状态（KV cache/上下文）是块状、总量小 | §1 `k<30` 时页只映射区域开头 `2^k`，区域其余不映射 | 小页独占 1GB 区域号看似浪费，但每个 agent 只授权少量私有页、用不满 2^26 个区域号，无所谓 |
| 共享权重是热点，要求 TLB 不抖 | §5.2 命中公式；§A.3 一项管一块 | 一个 TLB 项覆盖整块 512MB/1GB；1024 项 TLB 能记住上千块 |
| 多 agent 共存 + 快速切换 | §7 ASID 在 TLB 标签、PTE 不含 ASID；§8 根寄存器 | 独立根时一域一根一 ASID；共享根时同 ASID、AG 位变更需失效 TLB |
| 共享资产加载后长期不变 | §10 I7 整页生命周期、不改大小不重映射、无换页 | 没有 COW/换页/页迁移语义，软件模型极简 |
| manager 用户态发起授权、内核落表 | §9.1 写项→屏障→失效、§9.2 8B 原子写 | 用户用 `mmap/mprotect(PROT_AGENT)` 表达授权，内核按 §9 写 PTE（基础模型）；用户态自管权限表变体才由普通 store 建表 |

**反面**：它不为「密集小页」定制——4KB 页独占 1GB 区域号、1GB 步长 TLB 下同区域只缓存 16 个小页。量身定做的前提：共享资产是大块、私有状态是块状、小页数量少。常驻 LLM agent 恰好符合；大量 4KB 随机小对象的 agent 则不合适。

对照标准 4KB 页表：共享 512MB 权重要 131072 条 PTE，TLB 只有上千项 → 疯狂 walk；2MB/1GB 大页档位固定，512MB 要么拆 256 项、要么向上取整浪费 512MB。规范的「任意 2^k + 一项一页」正好补上这个空档（`SZ=17` 一项搞定）。

#### 2.7.2 加一个低于 U 的 agent 级：真实代价与要解决的问题

（更正：此前把「把 agent 做成特权级」说成「会出事 / 方向反了」是错的。低于 U 的 A 级是合法的降权方向；A 的异常进 S/M，不需要另建一套 trap CSR bank。）

真正的成本与设计点：
1. **状态编码与权限**：A 在层级上低于 U（M > S > U > A）。沿用 U/S/M 的 2 位编码需重排或加一位；采用 U + agent 子态位则 U/S/M 编号不动。A 的 CSR 访问规则要定义（若要 A 不能访问 U 级 CSR，就必须按更低级处理）。
2. **trap 来源**：A 的 fault/ecall 先 trap 到 S/M；previous-privilege 字段要能表示 A（SPP 扩位或新增位）；`ecall` from A 需新 cause（RISC-V 的 10 保留可用）；`sret`/返回要能回到 A。
3. **进入/退出**：U→A 用用户态 gate 指令（降权，无需 syscall）；返回路径须由硬件保护（agent 不能劫持回 U 的任意 PC）。
4. **PTE 的 AG 位与硬件检查**：A 态访存必须命中 AG=1 的页（W/NX 照常）；否则 fault。
5. **信号帧**：fault 从内核报给 manager 的 siginfo 约定；handler 在 U 态运行（栈切到 manager 的 altstack），sigreturn 恢复 A 上下文。
6. **agent 的 ecall**：v1 建议禁止或先报给 manager；U 的 ecall ABI 完全不变。

**不需要**：第四套 CSR bank、独立 trap 入口、内核对象/生命周期、新的 syscall 族。

#### 2.7.3 A 与 U/S/M 的关系（修正版）

- **当前态互斥**：任一时刻 hart 处于 M、S、U、A 之一；A 是同一特权层级中的**独立状态（低于 U）**，不是可与 U/S/M 叠加的正交标志。
- **语义**：A = 受限执行态——只能访问 AG=1 的页、不能进 U、不能改页表/特权 CSR、其 fault/ecall 先到 S 内核再报给 manager。
- **两种编码**：
  - **真第四级**（M>S>U>A）：概念最干净；需扩展 previous-priv、ecall cause、xRET 回 A、CSR 权限检查；U/S/M 的 2 位编码要重排或加宽。
  - **U + agent 子态位**：保持 U/S/M 编码不变；agent 位只能由 gate 指令在 U 态进入，trap 时保存/恢复该位；A 访问时把 U 页检查换成 AG 检查。改动最小，但严格说 A 是 U 的子态（CSR 权限若要与 U 区分需额外规则）。
  - **建议**：架构语义按「低于 U 的 A 态」定义；编码先选改动小的一种，并显式写明 A 与 U 的差别（内存权限/进入退出/故障上报/CSR 规则）。
- **与「域」的关系**：它仍是「用页表权限做隔离」，但硬件需要 A 态才能自动区分「当前是 manager 还是 agent」并套用更严检查——这正是不能把 manager 与 agent 都放 U 的原因。

### 2.8 「User 是什么」与硬件特权级要做的额外之事

#### 2.8.1 U 的本质：一个「能力下限」，不是一个用户身份

U（user mode）不是「坐在键盘前的人」，而是**硬件强制执行的能力下限**。它的定义是**否定式**的——规定这段代码「不能做什么」：

1. **不能执行特权指令**：写 S/M 的 CSR、执行 `mret/sret`、写根寄存器（`satp` 等价物）、发 TLB 全失效等 —— 尝试即非法指令 trap；
2. **不能直接访问物理地址**：所有访存走 MMU，PTE 的 `U` 位为 0 的页 U 态不可访问（这是「用户页 vs 内核页」的全部含义）；
3. **只能靠 `ecall` 请求服务**：从 U 陷入 S（cause 8 / 委托后由 S 处理），不能自己切换页表根。

**U 提供能力下限，A 在其上进一步收窄**：agent 仍需 U 的基本指令能力与不可信保护（动不了机器状态、看不到内核页）；但它还要比 U 更受限（只能访问被授权的页），所以需要 A 态（或 U 的 agent 子态）。manager 在 U：它的 bug 不会击穿机器，只会毁掉它管的 agent 世界。

#### 2.8.2 硬件需要新增什么（修正）

| 必须由硬件提供的 | 为什么 |
|---|---|
| ① 低于 U 的 A 态（或 U + agent 子态位） | 硬件知道「当前是 agent」，才能套用 AG 检查、禁止进 U、把 trap 来源标为 A |
| ② PTE 的 AG（agent 可访问）位 | agent 态访存必须 AG=1（W/NX 照常）；U 私有页 AG=0；共享页 U=1 & AG=1 |
| ③ trap 来源 / previous-priv 表示 A | fault 后内核要知道是 agent 触发，才能报给 manager、返回 A |
| ④ 用户态 gate 指令（进入/退出 A） | 进入退出是降权/返回，不是 syscall；返回 PC 由硬件保护 |
| ⑤ fault/ecall 的上报约定 | 内核 → manager 的 siginfo 字段、信号常量/si_code；A 的 ecall 处理策略 |
| ⑥ TLB 行为 | 改 AG 位后失效对应 TLB 项（内核 mprotect 自带；用户态自管才需额外指令） |

**不需要（基础模型）**：域表/`udom`/PA 范围检查/不可伪造句柄——那些属于「用户态自管页表/独立根」的变体。M/S 管机器、U 是 manager、A 是受限 agent；授权由 U 经内核落表。

#### 2.8.3 权限与隔离怎么保证（修正）

- **A 与 U 不是同级**：A 低于 U，硬件用 A 态区分；此前「manager 和 agent 同在 U，凭什么区分」是误设问题——由此设计的域能力/内核域槽不是基础模型需求。
- **防提权**：页表页与 AG 位由内核（S）持有和写；agent 不能写页表、不能执行特权指令、不能进入 U；用户态 manager 通过 syscall 授权。（若采用「用户态可写 agent 权限表」变体，才需要 PA 归属/范围检查，且必须保证 agent 不能写该表。）
- **隔离**：U 私有页 AG=0 → agent 访问 fault；共享页 U=1 & AG=1 → manager 与 agent 都可访问；需要多 agent 互不可见时，用 per-agent ID 或每 agent 独立根（扩展）。
- **页表保护**：agent 的 A 态下 AG=0 的页不可读写；页表页 AG=0，agent 改不了自己的权限。

#### 2.8.4 小结

A 是**低于 U 的受限执行态**：语义上可作为 M>S>U>A 的一级，实现上可编码为第四级或 U 的子态位。它不需要新 CSR bank/trap 入口；内存权限由 PTE 的 AG 位决定，授权由 U 经内核落表，agent 运行时硬件自动检查、故障经内核报给 manager。

### 2.9 现有论文与实现：谁真的做了「用户态多域 + 部分共享」

直接回答：有，而且有多条独立线路。但没有一个和构想完全一样——有的做了多地址空间却要陷内核，有的免陷却没有独立 VA→PA，有的两者都有却只在受限场景。逐项列出：

#### 2.9.1 最接近构想的几个

| 工作 | 年份/venue | 机制 | 用户态建表 | 切换免陷 | 独立地址空间 | 部分共享 | 差别 |
|---|---|---|---|---|---|---|---|
| **Dune**（Belay et al., MIT，OSDI 2012） | 2012 OSDI | 用 VT-x 让用户态进程直接管理自己的 EPT（guest page table），进程内可切多个地址空间 | 是 | 是（VMFUNC 切 EPTP 免陷） | 是 | 是（不同 EPT 映射同 PA） | 依赖 VT-x、x86-only、重；本方案是轻量页表根，不引入 VMX 语义 |
| **lwC**（Light-weight contexts，OSDI 2016，Litton et al.） | 2016 OSDI | 一个进程内多个 compartment，各有独立视图，lc_set 切换；共享只读代码/数据、私有栈堆 | 是 | 是 | 是（独立 arena） | 是 | 基于传统页表，切 compartment 仍需内核建表；不面向 agent 授权模型 |
| **Donky**（Schrammel et al., USENIX Security 2020） | 2020 | RISC-V PTE 高位存 domain key + PMP 护页表 + call gate 切域 | 否（内核建表） | 是 call gate | 否（同 VA→PA） | 权限隔离 | 只有一张页表、叠加权限，做不到独立 VA→PA |
| **HFI**（Hardware Fault Isolation，RISC-V 社区提案） | 2023 前后，RISC-V 提案 | 用户态可配置 fault handler（多 domain 各有 handler），越界直接 trap 到用户 handler 不经内核 | 部分 | 是（域切换） | 否（同页表+权限） | 权限隔离 | 定位是 SFI 加速，域内权限隔离为主，不是独立页表根 |
| **SpaceJMP** | 2019 | 解耦 VA 与地址空间，进程内多个 address space 复用同一 VA 范围 | 是 | 部分（需内核切换） | 是 | 是 | 偏 OS/库方案，切换开销大；不是硬件原语 |
| **CHERI / CHERIoT**（Watson et al., Cambridge/MSR） | 2014–今 | 128 位能力指针，sealed capability 做 compartment switch，共享内存靠能力授权 | 是（能力派生） | 是（门调用） | 是（能力即边界） | 是 | 最优雅，但改指针表示、C ABI、工具链全栈；对 RM 改动过大 |
#### 2.9.2 相关但不命中「独立地址空间」的

- **Intel MPK / PKU**（Linux 4.9+）：PTE 里 4 位 key，WRPKRU 用户指令切权限。只有一张页表，无独立 VA→PA。ERIM（Vahldiek-Oberwagner 等，USENIX Security 2019）用它做进程内隔离，把可信代码和不可信库隔在同一地址空间。优点极便宜，缺点做不到核心需求。
- **Arm MTE**（Memory Tagging Extension，Armv8.5）：每 16B 内存带 4 位 tag，指针带 tag，用户指令 IRG/ADDG 可改 tag。防越界/use-after-free，不是地址空间隔离。
- **SGX / TrustZone / RISC-V Keystone（Enclave）**：强隔离，但 enclave 是独立执行环境、走 EENTER/ERETURN 或世界切换，与普通世界页表割裂；不是同一 U 内多域。
- **WebAssembly / Native Client (SFI)**：纯软件沙箱，每模块独立线性内存。无硬件改动但每次访存有边界检查开销，WASM 生态与 RM 原生 C 代码不兼容。
- **Capsicum**（FreeBSD）/ **Landlock**（Linux）：能力 fd 和文件沙箱，解决硬盘空间隔离那一半，与内存页表正交（§2.5.4）。

#### 2.9.3 结论：构想方案在学术界的位置

「低于 U 的 agent 级 + 页表 AG 位 + 用户态授权 + 共享页 + 1GB 可变页」这个精确组合，**初步检索（非正式查新）**未见完全命中的公开工作（2026 年已有相近的未评审预印本：Depth Permission Gate、Progressive Capability Delegation；需正式查新后才能下结论）：
- Dune 命中免陷多地址空间，但靠 VT-x、太重；
- Donky/HFI/MPK 命中免陷和部分共享，但没有独立 VA→PA；
- CHERI 命中全部安全属性，但要改 C ABI；
- lwC/SpaceJMP 命中多视图，但要内核参与、不面向用户授权。

独特组合恰好落在 RM 的甜蜜点：利用可变页规范「一项一页 + 任意 2^k + ASID 在 TLB」把 Dune 的多地址空间成本降到接近 MPK，同时不改 ABI、不依赖 VT-x。这是可写论文的差异点（若想发表，对比 Dune/Donky/HFI/CHERI 的 overhead 与隔离粒度）。

#### 2.9.4 参考

- Dune: Belay et al., OSDI 2012（pdos.csail.mit.edu 课程讲义有摘要）
- lwC（Light-weight contexts）: Litton et al., OSDI 2016
- Donky: Schrammel et al., USENIX Security 2020（usenix.org/sec20-schrammel）
- ERIM: Vahldiek-Oberwagner et al., USENIX Security 2019
- HFI: RISC-V sig-runtime-integrity / tech-hfi 邮件列表与提案 PDF
- SpaceJMP: 2019（多地址空间；作者/出处待核）
- CHERI/CHERIoT: cheri-cpu.org / cheriot.org
- Intel MPK: docs.kernel.org/core-api/protection-keys.html
- Arm MTE: developer.arm.com/architectures/security-architectures/memory-tagging-extension
- Capsicum: FreeBSD capsicum(4)；Landlock: docs.kernel.org/security/landlock.html
### 2.10 用户授权 → 特权级落表 → agent 自动继承

> 用户的原意（修正此前两版误读）：**用户（U 态 manager/拥有者）授权一段内存可读写；特权级（S/M）把这条授权写进页表属性；agent 运行时自动拥有这个权限**——agent 不申请、不改页表、不陷内核。

#### 2.10.1 谁做什么 + 时间线

| 角色 | 职责 |
|---|---|
| 用户（U 态 manager） | **授权者**：决定哪段内存以什么权限（R/W）给 agent，可随时改/收回 |
| 特权级（S/M 内核） | **执行者**：把授权写进页表属性（agent 可访问位 + W/NX），失效 TLB；保证用户只能授权自己的页 |
| agent（低于 U 的 A 级） | **自动继承者**：运行时硬件按 PTE 属性自动放行或 fault；不请求、不改页表、不陷内核 |

时间线示例：

1. 用户申请一段给 agent（如 1GB 区域）→ 特权级在 PTE 上置 `AG=1`（agent 可访问）、`W=1`（可写）、`NX` 按需；必要时把页映射进 agent 的页表根，失效 TLB；
2. 用户切到 agent 级运行（进入 agent 态；形态 B 还要换根/换 ASID）；
3. agent 直接读写该段：硬件按 PTE 自动放行——**没有 syscall、没有 trap、agent 不需要知道授权存在**；
4. 用户收回或改只读：特权级改 PTE + 失效 TLB → agent 下一次访问立即按新权限（或 fault）。

#### 2.10.2 硬件上要加什么

| 需求 | 说明 | 说明/复用 |
|---|---|---|
| 低于 U 的 agent 特权态 A | 硬件知道「当前是 agent 在跑」，才能套用更严的检查 | 第四级编码或 U+agent 子态位（见 §2.7.3） |
| PTE 的「agent 可访问」权限位 | agent 态访问时：该位=1 才可读/写/取指（W/NX 照常生效） | 复用规范 §4 的 RSV 保留位（如 bit62/bit61；bit6 已预留给 D 位），不破坏 x86 同位格式 |
| 权限位的写权限 | 只能 S/M 写；U 与 agent 都不可写（若要让用户态直接改，另设用户态可写的 agent 权限表） | 防 agent 自己提权；由特权级机制天然保证 |
| 授权/收回的接口 | 用户通过 syscall（如 `agent_grant`/`agent_revoke`）发起，内核落表 + 失效 TLB | 复用现有 ecall/CSR 机制 |
| TLB 标识 | TLB 项带 agent 权限/域标识，改权限后只需失效对应项 | 可复用 ASID 字段（把 agent 上下文编码进 ASID） |
| fault 路由 | agent 越权访问时先 trap 到 S/M 内核（A 比 U 低，不能直接到 U）；内核识别来自 A 后通过信号报给 manager（SIGAGENT 或 SIGSEGV si_code），带 agent 身份与 VA | 扩展页故障 cause / 信号常量 / siginfo 约定 |

#### 2.10.3 两种形态（共享根是基础模型，独立根是扩展）

| 形态 | 机制 | 独立地址空间 | 共享 user 页 | 说明 |
|---|---|---|---|---|
| **A. 共享根 + AG 位（基础模型）** | 同一页表；AG 位决定 agent 能访问哪些页 | 否（同 VA 布局；逻辑隔离） | 自然支持（U=1 & AG=1） | 无需切根；AG 位变更要失效 TLB；单 bit 只分 user/agent，多 agent 需 agent-ID 字段 |
| **B. 每 agent 独立根（扩展）** | gate 进入时换根+ASID；根要么内核代建（需 setup syscall/slot）、要么用户态可写（需 PA 范围检查） | 是（同 VA 可映射不同 PA） | 同一 PA 在两个根各映射一份 | 需要额外机制，不是最小模型的免费项 |

**最小模型选 A**：用户态授权 + 内核落表 + A 态按 AG 位自动检查，零切根。需要独立地址空间或多 agent 互不可见时，再考虑 B（或 A 上加 agent-ID）。

#### 2.10.4 「硬盘空间」的同一模型

页表只翻译内存地址；「用页表隔离硬盘」的准确落法是把**磁盘/文件区间映射成 agent 地址空间中的内存窗口**：用户授权一段存储范围，内核把它映射为 agent 可访问的页（文件映射/块映射），agent 读写这些页即读写该存储范围；或另发能力 fd 句柄。块级隔离最终由文件系统/存储层落实。

#### 2.10.5 为什么这个模型更稳（相对之前的两版）

- **安全边界极简**：页表只能由特权级改；U 和 agent 都无法伪造映射，不需要硬件做 PA 范围检查或句柄不可伪造证明——内核天然保证「用户只能授权自己的页」。
- **agent 零负担**：agent 不需要任何特权指令、不改页表、不陷内核；它只按 CPU 正常访存，硬件自动按 PTE 权限放行。
- **与 ABI 不冲突**：agent 仍可执行普通 U 代码（除受限指令外）；`r63==0`、栈对齐、ecall 约定都不动。
- **如要让用户态直接管理权限（免 syscall）**：把 agent 页表/权限表放在用户态可写内存，硬件在 agent 态查它；特权级只在申请/分配时介入。语义仍是「用户授权、agent 自动继承」。
- **代价**：授权/改权限若走 S 代写，要一次 syscall（低频，可接受）；形态 B 的切根若想出免陷，可后续用域句柄优化。

#### 2.10.6 与现有机制对照

- **Intel MPK/PKU**：最接近「页上带权限 + 用户态寄存器控制」，但 MPK 的权限控制寄存器用户态任何代码都能写，且不区分「manager 授权 agent」；本模型把控制权收在特权级落表上。
- **Arm MPU/PMSA**：特权软件配区域，低特权自动受限——方向相同（授权者在高特权）；本模型把授权决策放到 U 态 manager（由 S 代执行）。
- **IOMMU/GPU context**：宿主为用户/驱动把内存映射给设备上下文，设备自动按页表访问——与本模型同构；差别是 agent 是通用 CPU 代码而非外设。
- **Dune**：用户态自管页表（用户就是普通进程），不是「用户授权、agent 继承」。

#### 2.10.7 接口形态：malloc / mmap 带特殊 flag

**最自然的用户态表达**：分配时带一个“agent 可访问”的 flag。

- `mmap(NULL, len, PROT_READ|PROT_WRITE|PROT_AGENT, MAP_ANON|MAP_PRIVATE, -1, 0)`（或 `MAP_AGENT` 标志）；
- 或 `mprotect(addr, len, PROT_READ|PROT_WRITE|PROT_AGENT)` 对已有内存授权/收回；
- 或新 syscall `agent_grant(addr, len, R/W)` / `agent_revoke(addr, len)`；
- 库层：`malloc_agent(size)` / `malloc(size, FLAG_AGENT)`（flags 风格的分配器扩展，类似 jemalloc 的 `mallocx`）。

**流程（与 2.10.1 完全一致）**：用户带 flag 分配 → 内核（特权级）建页表时把对应 PTE 置 `AG=1` + `W/NX` → 返回 VA → agent 运行时自动可读写。用户带 flag 清位/收回 → 内核改 PTE + 失效 TLB → agent 下一次访问立即按新权限或 fault。

**关键：flag 必须传到内核**。页表项属性只有 S/M 能写，malloc 只是库函数；所以 flag 要透传给 mmap/mprotect/新 syscall，由特权级落表。（除非采用“用户态可写 agent 权限表”变体，库可以直接写表，内核只在申请时介入。）

**分配器需要处理的细节**：

| 问题 | 要求 |
|---|---|
| agent 页与普通页隔离 | agent 页用单独 arena；allocator 元数据（free list 等）放普通页，不能放在 agent 页里——否则 agent 可改元数据 |
| 粒度 | flag 是页/区域级属性；小对象聚合成页/区域再打 flag，不能让普通数据与 agent 数据共享同一页 |
| 多 agent | flag 可带 agent id（单 bit 只能表达“所有 agent 可访问”）；或每 agent 独立 arena/根 |
| 1GB VPN 约束 | 4KB 页独占 1GB 区域号；agent 内存最好按区域粒度批量分配（或大页），malloc 小对象用 arena 聚合 |
| fork/继承 | flag 在 PTE 上，子进程继承与否由内核策略决定（可默认继承/可清） |
| 安全 | 只有用户（U）能设置/清除 flag（内核校验地址属于该用户）；agent 不能设（不能写页表） |

**一句话**：`malloc(..., FLAG_AGENT)` 是用户态看到的语法糖，实质是用户授权 → 内核把这段的 PTE 标成 agent 可读写 → agent 运行时硬件自动继承。
### 2.11 创新性评估与 syscall 清单

#### 2.11.1 这是不是创新做法？——诚实的评估

**结论：构件几乎都有先例；但「低于 U 的 agent 特权级 + 页表 AG 位 + 用户态授权 + 1GB 可变页」这个精确组合，据检索未见完全相同的公开工作——属于组合创新/架构点创新，不是原理级首创。** 要写论文，需要先做正式查新，再进行对比评估。

**相近工作与差异点**：

| 工作 | 相同点 | 不同点 |
|---|---|---|
| **Intel MPK/PKU**（+ ERIM, USENIX Sec 2019） | 页上权限 + 用户态可控 | 只有一个特权级；per-key 全局寄存器 PKRU，不是 per-page/agent；任何 U 代码都能改 PKRU，没有「manager 授权」上下级 |
| **Donky**（USENIX Sec 2020） | PTE 保留位当 domain key；PMP 保护页表；call gate；用户态域切换；共享内存 | 无低于 U 的硬件特权级（域内代码仍 U）；面向 RISC-V/x86 而非自定义 ISA/可变页；域配置由 OS 支持 |
| **HFI**（RISC-V 硬件故障隔离，2023–24） | 用户态 fault handler；域隔离 | 不引入低于 U 的级；偏 SFI 加速 |
| **CHERI/CHERIoT** | 用户态隔离 + 能力委派 + 共享内存 | 改指针表示与 C ABI；不是页表权限位 |
| **Dune**（OSDI 2012） | 用户态管理页表、多地址空间 | 依赖 VT-x；无「用户 -> agent」授权层级 |
| **lwC**（OSDI 2016）/ **SpaceJMP**（2019） | 进程内多视图/多地址空间 | 需 OS 参与、不面向用户授权 |
| **Arm MTE** | 页/内存标签 | 防越界/UAF，不是地址空间或特权级隔离 |
| 专利 EP3504629A1（按当前特权级增强每页访问权限）、JP7327744B2（子页权限模型、OS 委托权限管理） | 与「按特权级/页的权限管理」相近 | 需正式查新核对具体权利要求 |
| 2026 预印本（Zenodo，未评审）：*Depth Permission Gate*（按 agent spawn 深度做硬件权限门控）、*Progressive Capability Delegation*（agent 框架的环状能力隔离） | AI agent 专属硬件隔离，方向相近 | 机制不同：不是页表权限位 + 子 U 特权级 |

**真正可主张的差异点（卖点）**：
1. **显式的低于 U 的 agent 执行态（A）** 作为硬件判定依据——现有 in-process 隔离多在 U 内用 key/寄存器/能力区分；硬件用 A 态（推荐先编码为 U+agent 子态位）自动区分「用户 vs agent」，agent 无需切换任何 key 寄存器。代价是扩 previous-priv/cause/gate（若做真第四级还要重排 U/S/M 编码）。
2. **用户态 manager 是授权者**：授权 = 页表段的 R/W + agent 可访问位，由 U 通过 malloc/mmap flag 或 syscall 表达、内核（特权级）落表；agent 完全被动自动继承。与 MPK「任意 U 代码可改 PKRU」不同；与 CHERI「能力委派」思路接近但用页表而非指针。
3. **共享 user 页**（U=1 & AG=1）与用户私有页（U=1 & AG=0）的 2×2 权限格——正好匹配「共享权重 + 私有状态」的常驻 agent 场景。
4. **与 1GB 可变页 MMU 结合**：一个共享大块权重 = 一条 PTE + 一个 AG 位，TLB 一项一块，没有 4KB 页表膨胀；x86/RISC-V 大页档位固定，做不到「任意 2^k 一项一块」。
5. **`malloc(flag)` 级应用接口**：把硬件机制包装成 AI agent 运行时可直接用的分配器 API。

**要发表还需做的**：正式查新（Google Scholar/Semantic Scholar/专利，对比 Donky/MPK/ERIM/HFI/CHERI/Dune/HFI）；矩阵化对比（隔离粒度、切换开销、共享、硬件改动、ABI 兼容性）；rmsim+spike-rm 原型与开销评估（切 agent、授权、malloc、TLB 行为、内存开销）；安全分析（agent 提权路径、页表保护、共享页泄漏、侧信道列为 out of scope）；明确威胁模型（U manager 可信、agent 不可信、多 agent 互不可信、内核受保护）。

#### 2.11.2 精简后的 syscall 面（按「生命周期 vs 故障」两问修正）

**结论：真正需要新增的 syscall 极少——1 个 flag 扩展，其余全部复用；不需要 agent 生命周期 syscall。**

**1. 为什么不需要 agent 生命周期 syscall**
- agent 不是内核对象/任务，而是**一种低于 U 的执行态**（降级到受限模式跑一段代码）；manager（U）在用户态自己加载代码、建栈、管理状态；
- 进入/退出 agent 级用**硬件指令**（用户态 call gate，如 `agent_call` / 返回门；U→A 降权是安全操作，无需陷内核；返回路径由硬件保护，agent 不能劫持回 U 的任意地址）；不产生内核对象，也就没有 `agent_create/wait/kill/destroy` 这些 syscall；
- 若要并发 agent，用现有 `clone`/pthread 起线程，每个线程处于 A 态即可——同样不需要新的生命周期 syscall；
- 唯一「生命周期」是 manager 自己管的内存/代码（malloc/free、加载/卸载），用户态解决。

**2. 故障路径：先到 kernel，再由 kernel 报给 manager（U）**
- agent 越权/缺页/非法指令/`ecall` → 硬件 trap 到 **S（或 M）内核**（和普通异常一样；A 比 U 低，不能直接回用户）；
- 内核识别「来自 agent 态」（previous-mode 需能表示 A，如 `sstatus.SPP` 扩为 2 位或新增位），取出 fault 信息（VA、access type、cause、agent id）→ **通过现有信号机制投递给 manager**：`SIGSEGV` / 新 `SIGAGENT`（`si_code` 标 agent fault，`siginfo` 带 va/access/agent id）；manager 用现有 `rt_sigaction`/`signalfd`/`rt_sigreturn`，**不需要新 syscall**，只加信号常量/si_code 与信号帧约定；
- manager 的 handler 决定：杀 agent（放弃/返回 U）、修映射后恢复（`rt_sigreturn` 恢复 A 上下文），或记录日志；
- `ecall`（agent 想调用 syscall）：同样 trap 到 kernel → 内核可视为 agent 越权/请示，报给 manager；**v1 建议 agent 不直接 syscall**（agent 只做计算+访存，I/O 让 manager 代理），需要时再定义 agent-syscall 策略；
- 可选：manager 想按需给页（demand paging）才需要 `userfaultfd` 风格的事件队列——v1 不需要。

**3. 真正只剩的 syscall：内存授权**
- 方案 A（推荐）：`mmap`/`mprotect` 增加 `PROT_AGENT` flag（**不新增 syscall 号**，只扩 flag 位与内核 PTE 设置）；
- 方案 B：新增一对 `agent_grant(addr, len, perms)` / `agent_revoke(addr, len)`（更清晰，可指定 agent id；但多 2 个号）；
- 配合：`munmap`/`mremap` 自动清/迁移授权；`brk` 不参与（malloc 的 agent arena 用 mmap）；
- 共享：`MAP_SHARED` + AG 即可（同一 PA 映射到多个线程/根）；多 agent 隔离用 per-agent 根/ASID（复用现有 ROOT/ASID 与 clone）。

**4. 需要新增的 ISA/ABI 定义（非 syscall）**
- 新执行态 A（低于 U）的编码与访问规则；
- 进入/退出：`agent_call`（U→A）与返回机制（门 / trap 返回）；返回 PC 由硬件保护，防 agent 劫持回 U；
- PTE 的 AG 位（与 D/G 位协调）；
- trap 原因：agent fault / ecall from A（新 cause 或扩展位）；`sstatus` previous-privilege 需能表示 A；返回指令需能回 A；A 级 CSR 访问规则（只读计数器等受控）；
- 信号帧：agent fault 上报 manager 的 siginfo 字段约定。

**5. 建议的最小集**
- ISA：A 态 + `agent_call`/返回 + PTE AG 位 + trap cause / 信号上报约定；
- 内核：`mmap`/`mprotect` 的 `PROT_AGENT` + 信号投递（SIGAGENT 或 SIGSEGV si_code）；
- ABI/musl：`mman.h` 新 flag；`arch/rm` 信号常量；`rmsim` 原型。

### 2.12 自我审计（v0.13）：之前错在哪里、修正后的统一模型

#### 2.12.1 先回答：「A 态独立于 U/S/M 吗？」

**A 是同一特权层级中的独立状态（M > S > U > A，任一时刻 hart 只处于其一），不是与 U/S/M 叠加的正交标志。** 它位于 U 之下；实现上可编码为「真第四级」或「U + agent 子态位」两种（见 §2.7.3）——两种都让 A 比 U 受限，差别在 CSR 权限语义与 previous-privilege 编码。**推荐先采用「U+agent 子态位」编码**：不动 M/S/U 编号与 CSR 权限编码，改动最小；若将来需要 A 在 CSR/指令权限上严格低于 U，再升级为真第四级。**A 不需要第四套 CSR bank/trap 入口**：A 的异常先陷 S/M，用 S/M 的 trap CSR；只需在 previous-priv 里能表示 A、并定义 `ecall` from A 的 cause 与返回 A 的路径。

#### 2.12.2 之前的错误清单（已按此修正正文）

| # | 我之前的说法 | 错在哪 / 正确说法 |
|---|---|---|
| 1 | 「agent 不是特权级，是正交的域」（§2.7/2.8 旧版） | 错。A 是低于 U 的状态；「域/共享」是实现手段，不与特权级对立。 |
| 2 | 「manager 与 agent 同在 U，同级如何区分」（§2.7.3/§2.8.3 旧版） | 错。manager 在 U、agent 在 A（更低）；同级区分是误设问题；域能力/内核域槽/`udom`/`setdom`/PA 范围检查等只是「用户态自管页表」变体的需求，不是基础模型。 |
| 3 | 「把 agent 做成特权级会出事」（§2.7.2 旧版 5 条） | 错/夸大。A<U 方向没问题；无第四套 CSR bank/trap 入口；U 的 ecall ABI 不变；编译契约（r63/栈对齐）对纯计算代码不变。真实成本是：A 态编码、previous-priv 表示 A、ecall from A cause、gate 指令与返回保护、AG 位、CSR 访问规则、信号帧约定。 |
| 4 | 「fault trap 到 manager 或内核」 | 错。trap 只能进更高特权 S/M；内核再通过信号报给 manager（U）。 |
| 5 | 「agent 生命周期 syscall（create/enter/exit/wait/kill…）」 | 过度设计。agent 是态不是内核对象；无 create/enter/exit/wait/kill；进入/退出用硬件 gate 指令；并发用现有 clone/线程；停止靠内核定时器+信号。 |
| 6 | 「manager 在用户态直接建/改映射，普通 store 即可」 | 仅是可选变体。基础模型：U 经 `mmap/mprotect(PROT_AGENT)` 授权、S 落表；用户态自管权限表/页表才需要 PA 范围检查与能力机制。 |
| 7 | 「单 AG 位可隔离多 agent」 | 错。单 bit 只能区分「用户 vs agent」；多 agent 互隔离需 per-agent ID 字段或每 agent 独立根/ASID。 |
| 8 | 「每 agent 独立根直接复用 ROOT/ASID」 | 错。从 U 切根需 gate/句柄或内核 setup；最小模型（共享根+AG 位）不切根；独立地址空间是扩展项。 |
| 9 | 「短命 agent 用进程/容器就够（隔离强，慢点无所谓）」（§2.6.1 旧表） | 自相矛盾。短命重开关/切换成本，长命重持续隔离+共享；两者都暴露进程/容器短板。 |
| 10 | 「据调研没有完全命中的公开工作」/ 引用 | 只是初步检索，非正式查新；2026 已有相近未评审预印本（Zenodo：Depth Permission Gate、Progressive Capability Delegation）。ERIM 作者应为 Vahldiek-Oberwagner 等（2019）；lwC 是 Light-weight contexts（OSDI 2016, Litton 等）而非 ASPLOS 2015；HFI/SpaceJMP 出处待核。 |

#### 2.12.3 修正后的统一模型（v0.13）

- **状态**：M > S > U > A（或 U+agent 子态位）；A 低于 U；同一时刻只处于一个状态。
- **授权**：U（manager）用 `mmap/mprotect(PROT_AGENT)`（或可选的 `agent_grant/agent_revoke`）请求；S 内核按规范 §9 写 PTE（AG 位 + W/NX）并失效 TLB。U 不直接写页表（基础模型）。
- **运行**：U 用 gate 指令进入 A（无需 syscall）；A 直接访存，硬件按 AG 位自动放行/fault；A 不改页表、不请求、不陷内核；返回 gate 回 U。
- **故障**：A fault/ecall → trap S 内核（previous-priv=A、cause 新）→ 内核发信号给 manager（SIGAGENT 或 si_code）→ manager handler 在 U 运行（altstack），可杀/修复后 `rt_sigreturn` 恢复 A 上下文。
- **生命周期**：无内核对象、无生命周期 syscall；并发用 clone/线程；取消用定时器+信号。
- **多 agent**：单 AG 位只分 user/agent；多 agent 需 agent-ID 字段或 per-agent 根/ASID（扩展）。
- **地址空间**：最小模型 = 共享根 + AG（逻辑隔离，非独立 VA→PA）；独立地址空间需 form B 扩展。
- **syscall 面**：0 个新 syscall 号（`PROT_AGENT` flag 扩展）+ 信号常量/si_code；可选 `agent_grant/revoke` 一对。
- **待定决策**：A 编码（真第四级 vs U+agent 子态位）；AG 位位置（bit61/62）；per-agent ID vs 独立根；agent ecall 政策；U 是否可直接写权限表（变体）；信号帧细节。

### 2.13 模拟器支持与仓库策略（对应「spike 类模拟器要不要支持 / 要不要单开仓库」）

#### 2.13.1 两个模拟器各自要支持什么

| 能力 | rm-spike（ISA 级参考） | rmsim（功能/Linux-ABI 级） |
|---|---|---|
| M/S/U/A 状态机、trap/CSR（previous-priv、cause、xRET） | ✅ 必须（精确） | ✅ 需要（可简化） |
| 可变页 MMU（walk、SZ/m/L/PPN/AG/W/NX/U/A/D/G）、TLB/失效 | ✅ 必须 | ✅ 需要（页表模型或等价权限层） |
| 用户态 gate 指令（U→A 进入/返回）、A 态 AG 检查 | ✅ 必须 | ✅ 需要 |
| `mmap/mprotect(PROT_AGENT)`、内核落表 + TLB 失效 | 可选（裸机/单元测试） | ✅ 必须（系统语义） |
| fault/ecall → 内核 → 信号给 manager（SIGAGENT/si_code/siginfo） | 只做 trap 侧 | ✅ 必须（信号投递、altstack、rt_sigreturn 恢复 A） |
| 线程/并发（clone）、取消（定时器+信号） | 不需要 | ✅ 复用现有线程/信号/时钟机制 |
| 交叉验证 | `_tools/spike-rm/diff-test.sh` 风格 | 与 rm-spike 对拍 ISA 行为 |

**现状**：两个模拟器都**还没有特权级与 MMU**（rmsim 是平铺内存 + syscall 仿真；rm-spike 是 flat image/HTIF + 最小 CSR/trap）。所以 agent 支持的前置是「特权级 + 可变页 MMU」，顺序应为：先把 M15 特权/MMU 做进两个模拟器，再加 A 态/AG 位/gate/PROT_AGENT/信号语义。

**分工**：rm-spike 管 ISA 精确性（A 态、gate、AG 检查、trap/CSR/previous-priv、MMU walk）；rmsim 管系统语义（PROT_AGENT、内核落表、TLB 失效、信号投递/恢复、线程/取消）。两者对拍关键的 ISA/陷阱行为。

#### 2.13.2 要不要单开仓库：分阶段

**当前事实**：`rmsim` 源码 `RM-Tools/sim/sim.cpp` 已在 `rm_isa` 仓库 tracked（二进制 gitignored）；`rm-spike` 的 RM 引擎在 `_tools/spike-rm/rm/`（tracked），但构建依赖外部 riscv-isa-sim 检出（`build-rm-spike.sh` 把 `rm/` 拷进外部树后链接）；大量 `_tools/*.sh` 硬编码 `RM-Tools/sim/rmsim` 与 `rm-spike` 路径。

| 选项 | 优点 | 缺点 | 建议 |
|---|---|---|---|
| **A. 原型期继续 monorepo（现在）** | 规格/LLVM/模拟器/测试原子改动；`accept-all` 一键跑；无版本同步成本 | 仓库变重；模拟器不能独立发布/复用 | **现在选 A**：把 agent 原型（rmsim + spec + tests）放在 `rm_isa`，与特权/MMU 一起推进 |
| **B. 只把 rm-spike fork 单开**（`miloee/rm-spike`，真正的 riscv-isa-sim fork + rm 目标 + 构建脚本 + 自有测试） | 第三方 fork 归属/许可清晰；可独立 clone/build（修掉现在依赖本地外部树的复现问题）；与 LLVM fork 的维护模式一致 | 需要把 `_tools/spike-rm/rm/` 迁过去并维护同步；跨仓改动 | 若打算对外给硬件/编译器团队用，**可优先做 B**；否则等 ISA 冻结再做 |
| **C. 拆出统一 `rm-sim` 仓库**（rmsim + rm-spike 或分立两仓） | 模拟器作为独立产品发布；版本/CI 独立 | 测试需引用固定版本（submodule/发布包/lock）；改动要跨仓同步 | ISA/ABI（含 agent 扩展）冻结、出现外部用户时再做 |

**拆仓库前必须先做的准备**（无论选 B/C）：
1. 把 `_tools/*.sh` 里硬编码的 `RMSIM=/mnt/.../rmsim`、`rm-spike` 路径改成环境变量/配置（如 `RMSIM`、`RM_SPIKE`，默认值仍指向当前路径，向后兼容）；
2. `accept-all.sh` 增加模拟器存在性检查与版本打印；
3. 明确版本对应关系（rm_isa 版本 ↔ 模拟器 commit），用 submodule 或 `tools.lock`；
4. rm-spike 仓库把「riscv-isa-sim fork + rm/ + 构建 + 测试」自包含，不再要求外部树。

**我的建议**：现在（agent 原型期）**不拆**，留在 `rm_isa` 把 M15 特权/MMU、M16 agent 最小原型、M17 信号/系统语义做完；等 ISA/ABI 冻结或要对外发布时，再把 `rm-spike`（及可选 `rmsim`）拆成独立仓库。如果现在就有外部用户诉求，则只拆 rm-spike fork（B），rmsim 继续留在 rm_isa。
### 2.14 整体 review：前后矛盾如何解决、最终建议（v0.15）

#### 2.14.1 承认矛盾
- v0.12 之前：§2.7.2/§2.8.2 说「不要新增 agent 特权级，agent 是 U 内的正交域；manager 与 agent 同在 U」。
- v0.13 之后：改成「A 是低于 U 的独立状态（M>S>U>A）」。
- **原因**：我一开始把「特权级」理解成 M/S/H 式的上层特权级，又预设 manager 与 agent 同在 U，于是把构想误判为不需要新状态；被追问后又改成 A<U。两次都没有从需求出发推导。
- **正确的推导**：需求是「硬件能区分当前是 manager 还是 agent，并对 agent 套用更严的页权限」——这个区分本身就是一个低于 U 的执行态。叫不叫「特权级」、编码成真第四级还是 U+agent 子态位，是实现选择。

#### 2.14.2 最终建议（一页）

| 项 | 结论 |
|---|---|
| 基础特权级 | M/S/U 三级保持；A 是 U 之下的 agent 执行态 |
| A 的编码 | **推荐 U + agent 子态位**（不改 M/S/U 编号与 CSR 权限编码），语义写成「低于 U 的 A 态」；将来若需 A 在 CSR/指令权限上严格低于 U，再升为真第四级 |
| 授权 | PTE 的 AG 位：U=1&AG=1 共享、U=1&AG=0 用户私有；U 经 `mmap/mprotect(PROT_AGENT)`（或 `agent_grant/revoke`）→ S 内核落表 + TLB 失效 |
| 进入/退出 | 用户态 gate 指令（`agent_call`/返回），非 syscall；返回 PC 硬件保护 |
| 故障 | A fault/ecall → trap S 内核（previous-priv=A）→ 信号给 manager（SIGAGENT/si_code）→ handler U/altstack → 杀或修复后 `rt_sigreturn` 恢复 A |
| 生命周期 | 无内核对象、无生命周期 syscall；并发用 clone/线程；取消用定时器+信号 |
| 多 agent | 单 AG 位只分 user/agent；多 agent 用 agent-ID 或每 agent 独立根（扩展） |
| 独立地址空间 | 基础模型是共享根+AG（逻辑隔离）；独立 VA→PA 用每 agent 独立根 + gate 切根（扩展） |
| 用户态自管页表 | 可选变体（udom/setdom/域表/PA 范围检查）；非基础模型 |
| 磁盘隔离 | 与页表正交：映射窗口或能力 fd |
| 模拟器 | 先做 M15 特权+MMU 进 rm-spike/rmsim，再做 M16 agent；两个模拟器对拍 |
| 仓库 | 原型期留 rm_isa；ISA/ABI 冻结后拆 rm-spike fork（或统一 rm-sim） |
| 定位 | agent 扩展是**可选扩展**，不阻塞基础 M/S/U + 可变页 MMU/Linux 路线 |

#### 2.14.3 文档清理（本轮已做）
- §1 第 8 条：「正交需求」→「A 是低于 U 的执行态（推荐 U+agent 子态位）」；
- §2.5 引言 / 2.5.1 表 / 2.5.2：多页表根标为「可选变体」，不再是「你的想法/推荐路线」；
- §2.5.5 落地建议：改为变体说明，指向 §2.10/§2.12 基础模型；
- §2.6.3 / 2.6.4 / 2.6.5：manager U / agent A；共享根+AG 为基础，独立根为扩展；
- §2.11.1 卖点 1 措辞改为「低于 U 的 agent 执行态（A，建议 U+agent 子态位）」。

## 3. 可变页 MMU 规范与特权级的关系

### 3.1 规范已经给了什么、缺什么

**可直接用**：地址划分（VA 56 / PA 52 / 区域号 26 位 / 区域内偏移 30 位）、任意 2^k 页大小（SZ 0–31 → 4KB–8TB）、变粒度 m 页表（m 6–13、最多 4 级、Σm≤26）、8B PTE（V/W/U/A/NX + L + SZ + PPN，与 x86 同位）、walk 与命中公式、F1–F9 fault 分类与上报要素、ASID（8 位，仅在 TLB）、根寄存器（PA + m_root + ASID + V）、TLB 失效语义（单页/范围/上下文/全失效）、页表修改/并发规则（8B 原子写或先非 V 后 V、屏障、失效后可见性）、软件不变量 I1–I9。

**对 CPU / 多进程而言缺的（正是特权级方案要补的）**：

1. **单地址空间、无进程切换** → 需要每进程根、ASID 扩展、全局映射、内核映射（变量规范只有一个 ROOT 寄存器，没有特权级概念）。
2. **区域粒度 1GB** → 4KB 页占整个区域号（详见 §3.2）。
3. **权限位**：只有 V/W/U/A/NX；没有 D（bit6 保留，原 x86 D 位）、没有 G（bit3 可选）、无 R/X 独立位（读=映射即可，取指由 NX 禁；与 x86 同构，可接受）。
4. **TLB 维护指令只有语义，没有编码**；谁可执行（S/M vs U）、操作数怎么给（VA/ASID/范围）、与屏障的顺序都待定。
5. **没有特权级/权限检查**：M/S/U 当前态、CSR 访问检查、M 模式访问、内核对用户页访问的 SUM/SMAP 类控制都不在规范里。
6. **fault 细分码 ↔ trap cause/tval 的映射**未定义（F1–F9 需要落到 cause 12/13/15 或 1/5/7，并保留细分信息）。
7. **中断、定时器、委托、启动、固件**——属于特权卷，不在这份 MMU 规范。

### 3.2 技术路线对比（硬约束：VPN 固定 1GB / 26 位）

**结论先行：在「VPN 不动」的前提下，技术上最好的路线是「① 原样 + CPU 侧增强」**。理由如下：

| 选项 | 做法 | 优点 | 代价/风险 | 判定 |
|---|---|---|---|---|
| **① 原样 + CPU 增强（推荐）** | 保留 1GB VPN / 26 位 / Σm≤26 / 4 层；在其上增补 D 位、G 位、ASID 16、TLB 维护指令、F1–F9→cause 映射、A/D 策略、根寄存器特权访问 | **完全不动规范的字面几何**（§1/§3/§5/§A 不改）；现成的 8B x86-同位 PTE、变粒度 walk、一项一页、TLB 失效语义都可直接使用；改动集中在「特权/CPU 外围」，风险与验证量最小；仍支持 4KB–8TB 任意页 | 4KB 页必须占满一个 1GB 区域号，密集小页场景浪费 VA；1GB 步长 TLB 下同一区域只能缓存 16 个 4KB 页（**接受为场景边界**） | ✅ **选它** |
| ② 区域粒度 → 4KB | 把 VPN 改为 `VA[55:12]`（44 位） | 4KB 页密集、TLB 利用率高 | **违反硬约束（VPN 必须 1GB）**；重写 §1/§3/§5/§A 全部规范文字；Σm 上限改 44，两套页表分配与 TLB 索引重设计 | ❌ 用户已否决 |
| ③ 双模式（原样 + 标准 4 级 9 位） | 根寄存器加 MODE 选两种 walk | 小页能用标准档位、大块用可变页 | 两套 walk/PTE/TLB/失效路径，规范与验证翻倍；MODE 切换与映射隔离复杂 | ⚠️ 过度设计，且与硬约束引入的第二套 VPN 语义冲突 |
| ④ 暂不做 MMU | 只做特权+trap，地址直通 | 最快 | 无页保护/进程隔离，mprotect/munmap 永久空实现 | ❌ 不能作为长期方案 |

**为什么①的代价可以接受**：规范 §1 明确「一个区域号最多对应一页」，所以 4KB 页天然独占 1GB 区域号——这不是缺陷，而是设计选择：拿 VA 密度换「一项一页 + 尺寸写在 PTE + 失效按页精确」的简洁性。RM 面向大块/加速器场景，页大小本来就是 512MB/1GB/8MB 这种量级，4KB 只用于描述符和控制结构，数量少。只要内核在分配 VA 时按 1GB 粒度对齐小页，就不会踩到 TLB 抖动；真正密集小页的场景（通用 Linux 用户态堆/栈）不在 v1 目标内。

**①路线上 CPU 化必须补的**（不碰规范正文，只在外围新增）：
- 根寄存器从「软件写 ROOT」变为 **S 模式 CSR（satp 风格）**，带 MODE/PPN/m_root/ASID/V；M 可读写、S 可写、U 不可访问（D1/D2）；
- PTE 的 `bit3` 启用 G（全局页）、`bit6` 启用 D（脏位），其余保留位不变（D3）；
- ASID 从 8 位扩到 16 位（规范 §12 允许 4–16），TLB 标签加宽（D5）；
- TLB 维护指令（单页/范围/上下文/全失效）编码到 SYSTEM SYS imm18 空间，S/M 可执行（D6）；
- F1–F9 fault 映射到 trap cause 12/13/15 (+ 可选细分 CSR 保存 F 码)（B7/D4）；
- A/D 位策略（A 硬件置位；D 硬件置位或写保护二选一）（D8）；
- 每进程上下文：进程根 + ASID 管理，切根按规范 §8 的屏障/失效顺序（D5/D7）。

**页大小示例（VPN 26 位不变，规范原文）**：512MB 页 → `Σm=26`（如 9+9+8），叶子覆盖 1 个区域，`SZ=17`，区域内后 512MB 不映射；1GB 页 → `Σm=13+13`，`SZ=18`，覆盖正好 1 区域；8TB 页 → 根表 `m=13`，`SZ=31`，一项覆盖 8192 区域。4KB 页 → `Σm=26`，`SZ=0`，占满一个区域号只映射开头 4KB。


### 3.3 无论选哪条，CPU 化都要补的（对应 §4 的 D/H 项）

- 根寄存器特权访问 + 每进程根 + ASID（D1/D2/D5）；
- PTE 补 D 位（bit6，与 x86 同位）、可选 G 位（bit3）；U=0 仅 S/M 可访问；NX/SUM/SMAP（D3/H2）；
- TLB 维护指令编码与特权（D6）；
- fault F1–F9 → trap cause/tval 细分（D4/B7）；
- A/D 位策略（D8：A 硬件置位 vs 不置；D 位硬件置位 vs 软件写保护）；
- 内核映射/direct map/MMIO（D9/D12）；
- 多核 TLB shootdown（G4）、SMP 内存模型确认（G3）。

## 4. 特性清单（按编号挑）

> 工作量：**S** ≤0.5 天，**M** 0.5–2 天，**L** 2–5 天，**XL** >1 周；按「规范 + LLVM + rmsim + spike-rm + 测试」估，不含 RTL 与完整内核移植。
> 建议：**P0** 最小闭环必做，**P1** 内核就绪，**P2** 增强，**P3** 远期/仅预留。「参考」是主要可借鉴的厂商做法。

### A. 特权级与系统状态

| ID | 特性 | 要点 | 参考 | 工作量 | 建议 |
|---|---|---|---|---|---|
| A1 | 三级特权 M/S/U（可裁剪） | 编码 U=0、S=1、H=2 预留、M=3；当前特权 + 遗留特权；支持 M/U 二级或仅 M 的实现裁剪（用能力位/配置暴露）；H 只留编号 | RISC-V、LoongArch、旧 XJ64 草案 | S | P0 |
| A2 | CSR 空间分区与访问规则 | 12 位 CSR=4096；`[9:8]` 最低特权、`[11:10]=11` 只读；越权或写只读 → 非法指令 trap；WARL/保留位写 0 或忽略；CSR 读写的原子/顺序语义 | RISC-V | S | P0 |
| A3 | 状态 CSR：mstatus/sstatus | MIE/SIE、MPIE/SPIE、MPP/SPP、MPRV（M 代替 S/U 访存）、SUM（S 访问 U 页）、MXR（可选）、TVM/TW/TSR（可选）；中断使能栈由硬件在 trap/xRET 维护；sstatus 是 mstatus 的受限视图 | RISC-V | M | P0 |
| A4 | 标识 CSR | mhartid、mvendorid、marchid、mimpid；多 hart 场景的 hart 编号来源 | RISC-V | S | P1 |
| A5 | 计数器与 U 可读控制 | mcycle/minstret（M 可读写）、cycle/time/instret（S/U 受 mcounteren/scounteren 控制）；已有 rdcycle/rdtime 指令接入 CSR 并加权限；mcountinhibit | RISC-V Zicntr | M | P1 |
| A6 | 能力/配置探测 | mconfigid 或 misa 风格位图：是否有 S/U/H/PMP/MMU/PMU/调试；给内核/驱动/DT 探测；也用于「实现裁剪」 | RISC-V misa + 自定义 | S | P2 |
| A7 | 预留特权编码（H、Debug、安全世界） | 在 CSR 编号、cause/中断号、SYS 操作号、编码空间里留位；v1 不实现，文档写清楚 | RISC-V H/D、ARM EL2/EL3、POWER UV | S | P3（只预留） |

### B. Trap / 异常模型

| ID | 特性 | 要点 | 参考 | 工作量 | 建议 |
|---|---|---|---|---|---|
| B1 | 同步异常 cause 编码 | 照 RISC-V：0 取指地址未对齐、1 取指访问故障、2 非法指令、3 断点、4 load 未对齐、5 load 访问故障、6 store/AMO 未对齐、7 store/AMO 访问故障、8/9/11 ecall(U/S/M)、12/13/15 取指/load/store 页故障；48+ 留自定义 | RISC-V | S | P0 |
| B2 | 中断 cause 编码 | 最高位=1 表示中断（或独立 CSR）；低位照 RISC-V：1 S 软件、3 M 软件、5 S 定时、7 M 定时、9 S 外部、11 M 外部、13 计数溢出；其余保留 | RISC-V | S | P0（编号先定） |
| B3 | 陷阱入口 CSR：mtvec/stvec | BASE 4 字节对齐（RM 指令 32 位定长）+ MODE：0 direct、1 vectored；委托后走 stvec；写 mtvec/stvec 的权限 | RISC-V | S | P0 |
| B4 | 陷阱保存 CSR | mepc/sepc、mcause/scause、mtval/stval、mscratch/sscratch；硬件只写 PC 与 CSR（不写任何 GPR）；tval 内容：非法指令=指令字、访存/页 fault=VA、ecall=0、断点=PC/0 约定 | RISC-V | M | P0 |
| B5 | 返回指令 mret/sret | 恢复特权（MPP/SPP）、中断使能（MPIE/SPIE）与 PC（mepc/sepc）；权限：mret 仅 M，sret 仅 S（M 中是否允许由实现定，默认非法）；不修改 GPR；与 trap 入口成对约定 | RISC-V、旧 XJ64 草案 | M | P0 |
| B6 | 基本同步异常 | 非法指令、ebreak、ecall、取指未对齐、未对齐 load/store；默认行为与优先级；未分配编码/越权 CSR 都落到非法指令 | RISC-V、ARM | S | P0 |
| B7 | 访问故障与页故障 | 取指/load/store 访问故障（1/5/7）与页故障（12/13/15）；可变页 F1–F9 细分（V=0、m 非法、Σm 越界、层数超限、页大小超覆盖、PPN 未对齐、表未对齐、权限、跨页/页外 F9）→ cause + tval（+ 可选细分 CSR）；walk 自身访存故障 | RISC-V + 可变页规范 §6 | M | P1 |
| B8 | 异常/中断委托 medeleg/mideleg | S 可处理 U 的异常/中断；委托后 cause、特权、tval 规则；S 不能再委托；M 保留拦截权（如 ecall from S 不委托给 S） | RISC-V | M | P1 |
| B9 | 异常/中断优先级与嵌套 | 同步异常优先；中断间优先级；进入 trap 清当前级中断使能；S 中断在 M 的抢占策略（M 是否屏蔽 S）；异常优先级表 | RISC-V、ARM | S | P1 |
| B10 | 陷阱入口与 r63 / 上下文（**RM 特有**） | RM 无硬件零寄存器：入口不得假设用户 r63=0 也不得破坏它——先保存全部 GPR（含 r63），再 `lu12i r63, 0` 进入编译内核代码；返回前恢复用户 r63；用 mscratch/sscratch 换 sp；与 ucontext/signal 帧（64 GPR + PC）一致 | RM ABI §2、§5 | M | P0 |
| B11 | ecall 语义 | U→S cause 8（syscall）；S→M cause 9（SBI）；M→M cause 11；ecall 本身不改 GPR；保持 ABI 契约「syscall 只改写 r21，其余（含 r63）与进入时相同」 | RISC-V、ABI §4 | S | P0 |
| B12 | 双陷阱/嵌套保护 | 每级 double-trap 标记（mmode/smode double trap）；二次 trap → 紧急入口/停机；防入口故障/栈溢出死循环 | RISC-V Smdbltrp/Ssdbltrp | M | P2 |
| B13 | NMI / 严重错误 | 看门狗、ECC、总线致命错误；不可屏蔽（或最高优先）；可选 | ARM Serror、RISC-V NMI | M | P2 |
| B14 | WFI 语义 | S/M 可执行；U 执行 → 非法指令（或 NOP，二选一并文档化）；唤醒条件：任意使能中断挂起；不保证一定睡下去；与 TW 位 | RISC-V WFI | S | P1 |
| B15 | fence / fence.i 特权语义 | 已存在；U 可执行 fence.i（自修改代码/加载器）或按实现限制；M/S 可用；与 TLB/取指屏障的关系 | RISC-V Zifencei | S | P1 |

### C. 物理内存保护与 M 模式约束（无 MMU 也能用）

| ID | 特性 | 要点 | 参考 | 工作量 | 建议 |
|---|---|---|---|---|---|
| C1 | PMP 风格物理内存保护 | N=16 或 64（可配；更少也行）；OFF/TOR/NA4/NAPOT；R/W/X；L 锁（锁后 M 也受限）；M 默认绕过；违规 → 访问故障（1/5/7）或独立 cause；S/U 检查 | RISC-V PMP | L | P1（MCU/二级 profile 则 P0） |
| C2 | 默认策略 | 未命中任何 PMP 区的 S/U 访问拒绝（默认拒绝）；M 模式默认放行仅 L 条目约束；取指也查 PMP | RISC-V | S | P1 |
| C3 | M 模式访问用户/监管内存：MPRV/MPP | M 固件/内核代替 S/U 执行 load/store（如 copy_from_user）；受 PMP 检查；由 mstatus.MPRV + MPP 控制 | RISC-V | S | P1 |
| C4 | PMA / 内存属性（可选） | Device vs Normal、可缓存性；MMIO 不可取指/不可投机；简单实现可按地址段静态属性；与 PTE 中 PWT/PCD 位配合 | x86 PAT/MTRR、RISC-V PMA | M | P2 |
| C5 | 缓存维护（可选） | fence.i 已有；dcache clean/flush/invalidate 指令；DMA 一致性假设（若无硬件一致性，需要软件维护） | RISC-V Zicbom 类 | M | P2 |

### D. MMU（可变页规范落地 + CPU 适配）

| ID | 特性 | 要点 | 参考 | 工作量 | 建议 |
|---|---|---|---|---|---|
| D0 | 路线决策（§3.2） | **已定：①原样（VPN 1GB 不变）+ CPU 侧增强**；②降级违反硬约束；③双模式过度设计；④暂不做是临时态 | 本文 §3.2 | — | P0（已定） |
| D1 | 根寄存器（satp 风格） | 字段：MODE + PPN（40 位，PA[51:12]）+ m_root + ASID + V；S 可写、M 可读写；切根顺序（写 PA/m_root → 屏障 → 全失效 → 置 V → 屏障）；V=0 任何访问 fault；与 TVM | 可变页规范 §8、RISC-V satp | M | P0 |
| D2 | 翻译使能与特权 | M 裸机（MPRV 时按 MPP 访问）；S 可裸/可译（satp=0 或 V=0）；U 必须翻译；S 写 satp 权限；取指/load/store 均受翻译 | RISC-V、ARM | S | P0 |
| D3 | PTE 格式与权限 | V/W/U/A/NX + L + SZ + PPN（x86 同位）；保留位检查；**加 D 位（bit6，与 x86 D 同位）**；**G 位（bit3，可选，全局页）**；U=0 仅 S/M；读=映射即可读；NX=不可取指；W=写 | 可变页规范 §4、x86 PTE | M | P0 |
| D4 | walk 引擎与 fault 映射 | 按规范 §5 的可变 m walk；层数/Σm/SZ 合法性检查；F1–F9 → cause/tval（可选细分 CSR）；页表读取本身访问故障；跨页访问 F9 与未对齐规则（软件不得产生，硬件可拆或 fault） | 可变页规范 §5/§6 | L | P0/P1 |
| D5 | 上下文 / ASID / 内核映射 | ASID 8→16 位（§12 允许 4–16）；ASID 分配与失效；G 全局页；单根（内核 U=0 映射与用户同根）vs 双根；进程切换与 ASID 复用安全 | RISC-V ASID、ARM TTBR/ASID | M | P1 |
| D6 | TLB 维护指令 | 四类：单页（ASID+VA）、范围（ASID+VA 区间）、上下文（ASID）、全失效；操作数/编码（SYSTEM SYS 或 class 7）；特权：S/M 可执行、U 越权 trap；语义：完成后新查询不命中旧项（规范 §9.3）；多核 shootdown 靠 IPI（G4） | 可变页规范 §9.3、RISC-V sfence.vma | M | P1 |
| D7 | 页表修改 / 并发 / 原子性 | 8B 项原子写；无 8B 原子写时先写非 V 字段最后置 V；写后屏障；失效后可见性；软件不变量 I1–I9；页表行与数据同缓存时的可见性 | 可变页规范 §9/§10 | S | P1 |
| D8 | A / D 位策略 | A：硬件置位 vs 永不更新（软件按已访问处理）；D：硬件写置位 vs 软件写保护（W=0 + fault）；超页 A/D 回写需校验 PPN；Linux 回收/写回需要 D | 规范 §4.5、x86 A/D、RISC-V Svadu | M | P1 |
| D9 | 页表分配器与映射规则（软件） | 页大小/对齐/整页生命周期（不改变大小、不重映射）；超页选择（512MB/8MB 等不在档位的大块）；根表 m 选择与 Σm 分解；内核 direct map/MMIO 布局；mmap/栈/堆地址策略 | 可变页规范 §10、页表方案简介 | S | P1 |
| D10 | TLB 微架构（实现层） | 组相联/组数/相联度/索引步长（**架构只定语义，不定 64×16/1GB 步长**）；大页按组复制或分离大页 TLB；ASID tag；与失效指令的配合；rmsim 可先做软件遍历的小 TLB | 规范 §A、RISC-V/ARM TLB | M | P2 |
| D11 | 硬件 walk vs 软件 walk | rmsim/spike-rm 先用软件 walk 验证规范与页表；RTL 再决定硬件 walk（推荐，Linux 友好）；两者行为一致（fault 优先级、A/D） | RISC-V 硬件 walk、MIPS 软件 refill 对比 | M | P1（实现） |
| D12 | 内存属性 / MMIO | MMIO 映射（V/W/NX、uncached、不可投机/不可取指）；PTE 中 x86 PWT/PCD/PAT 位在规范里被占用 → 用 PMA 或另定位；DMA 缓冲属性 | x86 PAT、RISC-V PMA/Svpbmt | M | P2 |
| D13 | 两阶段翻译 / H 扩展 | hgatp 风格 stage2（G-stage）+ VS/VU；hedeleg/hideleg、vstvec/vsatp、两阶段 fault 区分；v1 只预留 | RISC-V H、ARM EL2 | XL | P3 |
| D14 | IOMMU / 设备上下文 | 设备页表、PASID/上下文标识、ATS；SoC 系统级，不在核内；加速器协同时重要 | ARM SMMU、Intel VT-d、AMD-Vi | XL | P3 |

### E. 中断、定时器与平台设备

| ID | 特性 | 要点 | 参考 | 工作量 | 建议 |
|---|---|---|---|---|---|
| E1 | 本地 timer + 软件 IPI | 每 hart 的 64 位 mtime/mtimecmp + msip；CLINT 风格内存映射或 CSR；mtime 频率/位宽约定；与 rdtime 一致 | RISC-V CLINT | M | P1 |
| E2 | 外部中断控制器 | PLIC 风格：源号、优先级、使能、claim/complete、target hart；或 APLIC direct 模式；IRQ 号/路由表/设备树绑定 | RISC-V PLIC/APLIC | L | P1 |
| E3 | 中断 CSR 与委托 | mie/mip、sie/sip、mideleg；MIE/SIE 层级；挂起位语义（边沿/电平）；中断进入/退出流程；与 trap 委托配合 | RISC-V | M | P1 |
| E4 | 中断入口 / 向量 | cause 高位；mtvec/stvec vectored 模式（中断号 → 偏移）；direct + 软件分派（Linux 风格） | RISC-V | S | P1 |
| E5 | S 模式定时器（Sstc 风格） | stimecmp：S 直接设定时器不陷 M（减少 SBI 往返）；或只走 SBI 代理 | RISC-V Sstc | M | P2 |
| E6 | AIA 风格扩展 | APLIC + IMSIC（MSI 直接进 hart 的中断文件）、虚拟中断；AIA 对 Linux 可选 | RISC-V AIA | L | P3 |
| E7 | 中断亲和 / 路由 | 多 hart：外部中断指定目标 hart；PLIC target/优先级；IPI 目标选择；网关 | PLIC/GIC | S | P2 |
| E8 | 平台最小设备 | UART（16550 或简单 MMIO，配 SBI console）、timer、IPI、poweroff/reboot；rmsim/spike 的 HTIF/syscall 模式保留 | RISC-V virt、ARM virt | M | P1 |
| E9 | 设备树 / 平台描述 | DTB 节点：cpus、memory、interrupt-controller、timer、serial；compatible 字符串；DTB 放哪/怎么传；也可先自定义 boot info | Linux RISC-V DT | M | P2 |
| E10 | 时间基准 / 墙钟 | timebase 频率（如 10MHz）；mtime 固定频率；墙钟（RTC/固件）；没有 vDSO 时 time 走 syscall | RISC-V timebase | S | P2 |

### F. 固件、启动与 SBI

| ID | 特性 | 要点 | 参考 | 工作量 | 建议 |
|---|---|---|---|---|---|
| F1 | 复位与启动约定 | 复位向量/ROM 位置；boot hart（如 hart0）从复位走，其余 hart 自旋等 IPI；入口参数 a0=hartid、a1=DTB/固件信息（或自定义）；复位特权级=M | RISC-V、ARM | S | P1 |
| F2 | M 模式固件职责 + SBI 最小集 | timer 设置、IPI 发送、console 读写、关机/重启、hart 状态、远程 fence（可选）；S 用 ecall（cause 9）进 M；M 固件也可做 PMP 配置与委托设置 | RISC-V SBI | M | P1 |
| F3 | SBI 调用约定 | EID/FID/参数/返回值/错误码；寄存器分配需明确（例如 r28=EID、r27=FID、r21–r26 参数、r21/r22 返回；或完全复用 syscall 的 r28/r21–r26，r21 返回），与用户态 syscall 约定分开写清；扩展号空间与版本 | RISC-V SBI | S | P1 |
| F4 | 启动流程与模式选择 | M 固件 → S 内核 → U 程序；没有 M 固件时支持「直接 S 模式启动」的自包含内核（省 SBI，S 直管中断）；复位默认模式写清楚 | ARM Linux、RISC-V | S | P1 |
| F5 | 启动信息 / DTB 传递与校验 | DTB 地址/大小/magic；无 DTB 时的最小平台描述；与 E9 配合；可选 ACPI（远期） | Linux RISC-V | S | P2 |
| F6 | 电源管理 / 关机重启 | SBI shutdown/reset；WFI 深度；多核停机（hart 停止/启动协议） | SBI、PSCI | S | P2 |
| F7 | 固件/内核 ABI 版本与能力协商 | SBI 版本探测；固件能力位；e_flags 可加「特权/ABI 版本」位（现在 bit10–31 保留） | SBI、ABI §7 | S | P2 |

### G. 多核与同步

| ID | 特性 | 要点 | 参考 | 工作量 | 建议 |
|---|---|---|---|---|---|
| G1 | 多 hart 与 hartid | mhartid；hart 数量来自 DTB/固件；hart 启动/停止状态 | RISC-V | S | P1 |
| G2 | IPI（软件中断）接口 | 硬件源在 E1；本条指发送/接收接口：SBI send_ipi 或 S 直写 msip；目标 hart 集合 | RISC-V | S | P1 |
| G3 | 多核内存模型确认 | 现有 AMO/CAS + fence（ABI §8.5）在 SMP 下是否足够；release/acquire/seq_cst 语义；LR/SC 不做，CAS 可用；文档明确「SMP 假设」 | RISC-V A 扩展、ABI §8.5 | S | P1 |
| G4 | TLB shootdown 协议 | 修改映射后：写 PTE → fence → 本地 tlbi → 发 IPI 给其他 hart → 对端执行 tlbi/fence；ASID 复用安全；内核文档 + 测试 | Linux shootdown | S | P1 |
| G5 | 缓存一致性假设 | I/D cache、DMA、MMIO 的假设；fence.i 与 I-cache；可选 cache 维护指令（C5）；无硬件一致性时的软件责任 | RISC-V Zicbom、ARM | M | P2 |

### H. 安全 / 隔离

| ID | 特性 | 要点 | 参考 | 工作量 | 建议 |
|---|---|---|---|---|---|
| H1 | 页级隔离（基本） | U=0 仅 S/M 可访问；U 页不可被 S 执行（若做 SMEP）；NX 禁取指；写保护；由 D3 权限检查统一实现 | RISC-V/ARM/x86 | S | P1（随 D3） |
| H2 | SMEP / SMAP 类控制 | 内核态执行用户页/访问用户页的控制位（sstatus 位）；copy_from_user 打开 SMAP 的窗口；x86 CR4.SMEP/SMAP、RISC-V SUM 的演进版 | x86、RISC-V | M | P2 |
| H3 | 内核访问用户内存的安全路径 | access_ok 检查 + 显式 user load/store 或 MPRV/SUM；缺页/越权处理；与 B7 配合 | Linux x86/RISC-V | M | P2 |
| H4 | PMP 锁定 / 固件保护 | L 位锁条目；M 固件代码/数据不可被 S/U 改写；PMP 配置后锁定（与 C1 同实现） | RISC-V PMP | M | P2 |
| H5 | 调试访问控制 | 仅 Debug/M 可访问调试 CSR；外部调试认证/安全生命周期（可选）；不暴露内核内存给非授权调试 | ARM/RISC-V Debug | M | P2 |
| H6 | 高阶安全（远期） | 内存标记（MTE）、指针认证（PAC）、内存加密/TME、可信执行（TDX/SEV/RME 类）、RAS | ARM/x86/IBM | XL | P3 |

### I. 调试、追踪与性能

| ID | 特性 | 要点 | 参考 | 工作量 | 建议 |
|---|---|---|---|---|---|
| I1 | Debug 模式最小集 | debug 特权；dcsr/dpc/dscratch 等；ebreak 进 debug（或 trap）；单步；halt/resume；外部调试器经抽象命令接口（可选） | RISC-V Debug、ARM | L | P2 |
| I2 | 硬件断点/观察点 | 2–4 个地址/范围匹配；取指/读/写触发；与 I1 配合 | ARM/RISC-V | M | P3 |
| I3 | PMU | mhpmcounter/mhpmevent；事件：cycles/instret/cache/TLB miss/分支；mcountinhibit；S/U 可读控制（mcounteren） | RISC-V PMU、ARM PMU | M | P2 |
| I4 | 追踪（trace） | trace encoder / ETrace / 指令流追踪；可选，成本高 | ARM ETM、RISC-V E-Trace | XL | P3 |

### J. 工具链、模拟器、验证与文档

| ID | 特性 | 要点 | 工作量 | 建议 |
|---|---|---|---|---|
| J1 | LLVM 编码与汇编 | 新指令：mret/sret、TLB 维护（tlbi/sfence 类）、可选 cache 指令；CSR 助记符与特权 CSR 名（可先用编号）；汇编/反汇编/编码表更新；内联汇编可用（内核/C 代码用）；**编码建议**：沿用 SYSTEM class 4 SYS（funct3=2）的 imm18=8.. 给 mret/sret/tlbi 等（示例：8 mret、9 sret、10–13 tlbi 四种、14+ cache/预留），或启用 funct3=3..；保留 funct3 3–7 给更大的系统族，由编码规范拍板；CSR 指令已支持，只需加 CSR 名表与权限语义 | M | P1 |
| J2 | rmsim 特权 + MMU | 特权状态机（M/S/U、MPP/SPP）、CSR 权限、trap/委托/返回、walk/TLB、timer/IPI/PLIC、MPRV、SBI stub；保持现有 syscall 仿真与已有 30 项验收兼容（默认仍按 M/U 直跑模式工作） | L | P1 |
| J3 | spike-rm（rm-spike）对齐 | 同上；独立实现交叉验证（diff-test 思路已有）；`cfg.priv=MSU` 已设置但无权限语义，需补 | L | P1 |
| J4 | 验收 M15+ | trap 闭环（ecall→handler→mret）、CSR 越权/只读 trap、委托、异常优先级、timer/IPI/PLIC、页表 walk/F1–F9/超页（4KB/2MB/512MB/1GB/8TB）/ASID/TLB 失效、SBI 调用、多核 IPI；新增 accept-all 阶段与独立用例 | M | P1 |
| J5 | 文档 | 《RM 特权架构手册》（或 RM-ISA-Manual 卷 II）；编码规范/预留表更新；ABI 更新（ecall 进 S、e_flags 特权位、内核保留 r63/信号帧状态）；可变页 MMU 规范 CPU 化修订或双模式说明；README/对比文档 | M | P1 |
| J6 | 最小固件 + 最小内核 | M 固件（启动/中断/SBI）+ S 内核（启动、trap、委托、简单页表、syscall 转发到 musl ABI、信号/线程以 rmsim 模拟为先）；能跑 hello/printf/malloc/pthread；这是「自有内核」，不是 Linux | L–XL | P2 |
| J7 | Linux 移植（远期） | `arch/rm` 全套（boot/trap/MMU/TLB/irq/timer/console/驱动/DTS/上下文切换/信号/原子）；内核构建工具链；周期级；与本清单分开估 | XL | P3 |
| J8 | 随机/差分验证 | 随机特权状态机（CSR/委托/异常/trap 组合）与随机页表 walker fuzz；rmsim vs spike-rm 差分；可选形式化；防止边界 bug | M | P2 |

### K. 加速器 / 单地址空间轻量 profile（若目标其实是加速器）

> 这份可变页 MMU 规范的原生场景是加速器的单地址空间 MMU：没有进程切换、块级生命周期；此时「特权级」不需要 M/S/U，核心是角色隔离 + 配置锁定 + 上下文/fault 隔离。若要做「加速器特权方案」，建议只做下面 4 项（0.5–1 天）：

| ID | 特性 | 要点 | 工作量 |
|---|---|---|---|
| K1 | 阶段与配置锁 | firmware 初始化阶段可写 MMU/根/权限配置，进入 runtime 后只读锁定（类似 PMP L 位）；可加安全启动校验（可选） | S |
| K2 | 上下文隔离与 fault 上报 | 上下文/ASID 标识 + 页权限（V/W/U/NX）+ 越权 fault（类型/VA/ASID/访问类型）；fault 队列/中断；任务间上下文切换（ASID/根切换） | S–M |
| K3 | 单地址空间 / 整页生命周期 | 保持规范：无换页、无进程切换；整页分配/释放、页生命周期内不改大小/不重映射（I7）；TLB 失效按 ASID/范围/全局 | S |
| K4 | SoC 层隔离（系统级） | 设备/主机/加速器之间的防火墙、IOMMU/SMMU 类隔离；MMU 只做翻译；设备源 ID/过滤；DMA 范围限制 | M（系统级） |

> 若加速器内部还带控制 CPU（RISC-V/RM 核），CPU 核本身照 M/S/U 走；MMU 用哪条路线取决于它是 CPU 核的 MMU 还是设备侧 MMU。

## 5. 组合方案与建议顺序

### 5.1 如果按推荐路线，v1 基线长这样

- **级**：U=0、S=1、H=2 预留、M=3；v1 实现 M/S/U，可裁剪（M/U 或仅 M）。
- **CSR**：12 位，RISC-V 分区与主要编号；mstatus/medeleg/mideleg/mtvec/mepc/mcause/mtval/mscratch/mie/mip/mcounteren/mcycle/minstret/mhartid/mvendorid/marchid/mimpid；S 模式 sstatus/stvec/sepc/scause/stval/sscratch/sie/sip/scounteren/satp/stimecmp（可选）。
- **Trap**：cause 照 RISC-V；mtvec/stvec direct/vectored；mret/sret；tval 语义；不自动保存 GPR；入口先保存全部 GPR（含 r63）再清 r63。
- **中断**：本地 timer + IPI（CLINT 风格）+ PLIC 风格外部控制器；M 固件 + SBI 最小集（Linux 路线）；S 直管作为无固件选项。
- **MMU**：可变页规范原样（VPN 1GB 固定）+ CPU 侧增强：D 位（bit6）与 G 位（bit3）+ ASID 16 + TLB 维护指令；根寄存器在 S 模式；M 裸机/MPRV。
- **先不做**：H 虚拟化、PMP（可选后加）、Debug、PMU、高阶安全。

### 5.2 组合包（按「做完能解锁什么」分）

| 包 | 包含特性 | 解锁什么 | 粗略估算 | 依赖/前提 |
|---|---|---|---|---|
| **包 0：最小特权闭环** | A1–A3、B1–B6、B10、B11、J1（mret/sret/CSR 名）、J2/J3（模式+CSR+trap）、J4（基本用例） | ecall→内核→mret/sret 跑通；CSR 越权/只读 trap；M/S/U 切换；给后续中断/MMU 一个可验证底座 | **约 2–3 天** | 无；不依赖 MMU |
| **包 1：内核就绪** | 包 0 + B8、B9、B14、E1–E4、F1–F4、A4/A5（可选 C1/C2） | 定时器/外部中断/委托可用；M 固件 + S 内核最小骨架；能写「单地址空间小内核」 | **再 2–3 天** | 包 0；PLIC 是 L 项可先简化 |
| **包 2：Linux 风格 MMU** | 包 1 + D1–D9、D11、G3/G4、J4 的 MMU 用例 | 页表 walk/TLB/页故障/超页/ASID/TLB 失效生效；进程地址空间可模拟；配合 J6 可跑用户态页保护 | **再 4–6 天** | D0 先拍板选 ②/③；改动较大 |
| **包 3：最小内核跑 musl** | 包 2 + J6 + E8（+ F5/D9） | S 内核 + 页表 + SBI + syscall 转发，能跑静态 musl hello/printf/malloc/线程；**不是 Linux** | **再 1–2 周** | 包 2；工作量大在天数级 |
| **包 4：增强（选做）** | H2/H3、I1–I3、C1、E5、E7、E9、D10、D12、J8、A6 | 安全隔离、调试、性能计数、更完整平台 | 每项 0.5–5 天 | 相应前置 |
| **包 K：加速器轻量** | K1–K4 | 加速器角色隔离/配置锁/fault 上报（若目标为加速器） | **0.5–1 天** | 保持可变页规范原样（路线①） |

### 5.3 如果只做一天，做哪个

优先 **包 0 的骨架**：A1–A3 + B1–B5 + B6 + B10 + B11 + J1（先只加 mret/sret 两条编码，其余用 `.word`）+ J2（rmsim 的 M/S/U/CSR/trap 模式）+ J4（最小 M15 用例）。理由：trap/CSR/特权模型是所有后续特性（中断委托、MMU fault、SBI、调试）的共同底座；而且现有 LLVM 已经支持 CSR 指令与 ecall，rmsim/spike-rm 已有 CSR 数组与 mepc/mcause/mtvec 雏形，改动最集中、最快见效。**MMU 是第二个独立的大块，等 D0 拍板后再动。**

## 6. 明天要拍板的问题

| 编号 | 问题 | 选项 | 我的建议 | 影响 |
|---|---|---|---|---|
| Q1 | 目标对象？ | RM CPU（Linux 路线）/ 加速器单地址空间 / 两者 | **RM CPU**；如果两者，加速器 K 另花半天 | 决定 §3.2 路线与是否做 §4.K |
| Q2 | 特权级数？ | M/S/U（+H 预留）/ M+U（最简）/ 4 级（+H） | **M/S/U，H 只预留**；MCU 级可裁剪 M/U | 决定 A1/A7 与 CSR 编号 |
| Q3 | MMU 形态？ | ① 原样 1GB / ② 区域粒度 4KB / ③ 双模式 / ④ 暂不做 | **①已定（VPN 固定 1GB）**：规范正文不改，只补 D/G/ASID/TLB 指令/fault 映射等 CPU 外围 | 决定 D0 及 D1–D12 |
| Q4 | 中断与固件？ | S 直管（无 M 固件）/ M 固件 + SBI | Linux 路线用 **M 固件 + SBI**；小内核可 S 直管 | 决定 F2/F4/E3 的复杂度 |
| Q5 | 中断控制器？ | CLINT + PLIC 最小 / 仅本地 timer+IPI / AIA | **CLINT + PLIC**（先最小、Linux 兼容） | PLIC 是 L 项，可后补 |
| Q6 | 安全/PMU/调试/H？ | 这轮做 / 只预留 | **只预留**；PMP 放 P1 可选，SUM/SMAP 与调试放 P2 | 控制范围 |
| Q7 | D/G 位与 A/D？ | 加 D/G（x86 同位）/ 保持规范原样（无 D/G） | CPU 路线加 **D=bit6、G=bit3**；A 硬件置位、D 硬件置位（或写保护）二选一 | 影响 PTE 语义与 Linux 回收 |
| Q8 | 第一刀？ | 包 0 / 包 0+1 / 直接 MMU / 加速器 K / 自选 ID | **包 0（2–3 天）**，做完接包 1 或包 2 | 决定明天的任务拆分 |
| **Q9** | **Agent 隔离域**（新需求） | ①保护键 / ②多页表根 / ③CHERI / ④能力fd / ⑤SFI | 内存用**②多页表根+PA 范围检查**，磁盘用**④能力 fd**；两者正交，独立做；CHERI 远期。见 §2.5 | 决定是否立 M16 验收，不依赖包 0 |

## 7. 参考

**本地**：
- [RM-ISA-Manual.adoc](../RM-ISA-Manual.adoc)（标量卷 v1.3.1，class 4 SYSTEM 编码与预留）
- [RM-ABI-v1.md](RM-ABI-v1.md)（M/S/U 三级预留、syscall 契约、r63、信号帧、ELF 标记）
- [RM-编码规范-v1.md](RM-编码规范-v1.md)、[RM-编码预留规划.md](RM-编码预留规划.md)（class 4 / class 7 与 64 位空间预留）
- 可变页大小 MMU 规范与配套文章：`C:\Users\Administrator\Doubao\chats\2026-12-13\new-chat\{可变页大小MMU规范,页表方案简介,知乎-页表几何推到极限,公众号-页大小不该只有三档,公众号-为什么我把页大小做成了可变}.md`
- 旧 XJ64 特权草案（已撤回，仅参考）：`_t/out-of-scope/XJ64-Privilege-Manual.adoc`

**外部**（按调研日 2026-12-17；细节以各手册最新版为准）：
- RISC-V 特权架构（Volume II，Release 2025-05-19）与 SBI：https://github.com/riscv/riscv-isa-manual/releases 、https://github.com/riscv-non-isa/riscv-sbi-doc
- RISC-V AIA（APLIC/IMSIC）：https://github.com/riscv/riscv-aia ；PLIC：https://github.com/riscv/riscv-plic-spec
- Arm A-profile 架构参考手册（DDI 0487）：https://developer.arm.com/documentation/ddi0487/latest ；Armv7-M（DDI 0403）：https://developer.arm.com/documentation/ddi0403/latest
- Intel SDM：https://www.intel.com/sdm ；AMD APM：https://developer.amd.com/resources/developer-guides-manuals/
- LoongArch 参考手册：https://loongson.github.io/LoongArch-Documentation/
- MIPS 架构手册：https://www.mips.com/products/architectures/
- Power ISA：https://openpowerfoundation.org/specifications/isa/ ；Linux ultravisor：https://docs.kernel.org/arch/powerpc/ultravisor.html
- IBM z/Architecture Principles of Operation（SA22-7832，DAT/storage keys/PSW）：https://www.ibm.com/docs/en/zos
- 可变页 MMU 规范涉及的 x86 PTE 布局、A/D 位、PCID、SMEP/SMAP、LA57 见 Intel SDM Vol.3；ARM 两阶段/ASID/GIC 见 DDI 0487；RISC-V PMP/Sv39/H 见特权手册

> 备注：本文是选型调研稿，不是规范正文；选中特性后再写《RM 特权架构手册》草案并同步编码规范/ABI/工具链/模拟器/验收。
