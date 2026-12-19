# RM 特权级方案：调研与特性清单

> 状态：调研稿 v0.19（2026-12-18）。**硬约束：VPN 固定 1GB 粒度（26 位）不改。**
>
>
> v0.19 相对 v0.18 的变化（**agent 隔离对 ISA 零改动**）：
> - **`Ag` 态整体删除**。agent 就是 U 态，唯一的区别是 `satp` 指向另一棵根；进出由 S 在 `ecall` 里换根。「现在是不是 agent」由 S **比较 `satp` 与 ctx 里存的 manager 根**判定——每棵根一个独立 ASID，agent 写不了 `satp`、manager 根存在内核 ctx，判据伪造不了（§4.4.1）。
> - **硬件成本归零**：新增 CSR 0 个（`agent_root` 删除，根就是 `satp`）、新增指令 0 条、新增 cause 0 个、当前态位 0 位。原来说「1 个 CSR + 2 个状态位」是为「硬件自己挑根」即免陷进门服务的；进门也陷 S 之后，那个硬件选择器没有存在理由（§4.4.9）。
> - **威胁模型改为 LLM 驱动的编排器**：manager 不可信（模型驱动、会被注入、会漂移），S 内核是唯一可信锚；agent 是一棵**衰减式授权树**上的节点，父节点派生子节点，S 强制「子 ⊆ 父」与**级联收回**；人在环压缩到「给编排器的一次初始授权」（§4.1、§4.4.4）。
> - **agent 获得 syscall 能力（查掩码）**：号 0 = 退出 agent，掩码内 = 直接执行，掩码外 = 反射。**这是消灭人类在环的关键**——没有它 agent 的 I/O 只能由 LLM 编排器代做，而 LLM 可能停下来问人（§4.4.5）。
> - **resume 升为 v1 主路径**，abort 降为兜底：数天无人值守的 agent 不能因一次越权丢掉三天状态。S 在反射前把 trap 帧里的 64 个 GPR 与向量状态存进 ctx，`agent_resume` 时装回——零新硬件（§4.4.6）。
> - **计量配额**：CPU/内存走软件（PMU 边界采样 + 页表即账），DRAM 带宽用现有 PMU overflow 中断。**不需要 per-agent 硬件计数器**（§4.4.5）。
> - **特权级整块照抄 RISC-V**：M/S/U、委托、trap/CSR、`ecall`/`sret`、SBI 一行不改。RM 相对 RISC-V 的全部差异只剩 MMU（可变页几何、x86 同位 PTE、ASID 16、G 位必选、D 位软件置位 + D=0 独立 fault 码）。
> v0.18 相对 v0.17 的变化（gate 指令取消 + D 位定案）：
> - **取消 `agent_call` / `agent_ret` 专用指令**，进出 agent 统一走 `ecall`（§4.4.3）。专用指令要在硬件里原子完成「存返回 PC / 存 SP / 切 SP / 切根」，这四个值就必须放在 agent 写不到的地方 → 一整组受保护 CSR + 译码期合法性检查；走 `ecall` 后这些全部消失，保护来自页表（agent 的根不映射内核页）。代价是往返 300–500 拍（vs 专用指令 140 拍）。
> - **D 位定为软件置位**（Q7）：A 硬件置位、D 走写保护 fault 由 S 置位。连带必须在 S 里开一个分支——**agent 的 D=0 首次写 fault 置 D 后 `sret` 重试、不反射**，否则 agent 写自己私有页的第一笔就被杀死（§4.4.6、K9）。这要求 MMU 规范给 D=0 一个独立于 F8 的 fault 码（Linux 脏页追踪也需要它，不是 agent 专属）。
> - **Q1 定案**：RM 是 **Linux 风格 CPU，主要负载是 AI 推理**。M/S/U + 委托 + SBI 照 Linux 路线；§5.K 加速器轻量 profile 降为可选，不进主线。
> v0.17 相对 v0.16 的变化（agent 隔离的基础模型换了）：
> - **基础模型由「共享根 + 4 位 `AGK` + 掩码」改为「每 agent 独立根 + gate 换根 + 句柄」**（§4.4.2）。理由：独立根把三条安全性质从约定变成结构——agent 改不了自己的根、看不到 manager 私有页、不需要 TLB 命中按当前态重判权限；而对 MMU 规范只改 ASID 宽度（8→16）。`AGK` + 掩码降为**组根内部的可选细化层**（§4.7）。
> - **异常路径由「内核信号投递给 manager」改为「S 轻量反射」**：所有异常仍进 S，agent 的 fault 一律不补映射，S 写 fault block 后直接 `sret` 到 manager 入口，不用信号帧 / `rt_sigreturn` / altstack（§4.4.6）。讨论中提过的「权限 fault 直接陷 U、不进 S」已撤回。（v0.19：判定条件由 `previous-priv == Ag` 改为 `satp ≠ ctx.manager_satp`。）
> - **补独立根的页表几何与 TLB 代价**（§4.5）：私有页 < 1 GB 时 `Σm` 必须 = 26（规范 I4），最小配置是 4 层 `6+6+7+7` = **每 agent 3 KB**、walk 4 拍但每张表只有 512 B/512 B/1 KB/1 KB；私有页 ≥ 1 GB 时叶子可直接放根表（`m_root=10` → 8 KB/agent、walk 1 拍、区域号 64 TB 对齐、上限 ~1024 agent）。进入 agent 后 refill 3–6 项 ≈ 60–120 拍；共享页打 G 后 0 miss；真正的约束是 TLB set 索引（`VA[35:30]`），不是 ASID。
> - **补跨 agent 隔离与显式共享**（现 §4.4.7）：默认互不可达；共享只能靠同一 PA 映射进两棵根；同一页可给不同 agent 不同权限（共享根做不到）；信箱每 agent 一份私有页。
> - **补硬要求不变量**（现 §4.4.11）：硬件 7 条 / 内核 8 条 / manager 约定 8 条 / 明确不做 6 条。（v0.19 改为硬件 5 条 / 内核 12 条 / manager 8 条 / 明确不做 5 条——硬件项减少是因为 agent 不再需要新 CSR。）
> - **修正「两个切换被混用」**：生命周期（建立/撤销成本）与调用频率（进出受限态的固定成本值不值）是两个维度，v0.16 的 §2.6 表把它们合成一个「切换」（§4.1、§4.6 第 21 条）。
> - **生命周期改为 4 个慢路径 syscall**（`agent_create/map/unmap/destroy`），v0.16 的「0 个新 syscall、无内核对象」不再成立（现 §4.4.4；v0.19 改为 `agent_spawn/map/unmap/destroy/enter/resume` 六个号）。
> - 引用订正保留：SpaceJMP 是 ASPLOS 2016；补 LightZone（ASPLOS 2024）、MicroGuards；专利号与 2026 预印本仍标注待核。
>
> 输入：
> - 现有 RM：标量卷 v1.3.1（class 4 SYSTEM：CSR 12 位 + SYS imm18 0–7；funct3 3–7 预留；class 7 整类 1024 槽预留；64 位空间预留）；ABI v1（已按 M/S/U 三级模型设计，`ecall`、r28/r21–r26 系统调用，r63 为软件零寄存器）。
> - 可变页大小 MMU 规范（2026-12-13）：56 位 VA / 52 位 PA / 4KB–8TB 任意 2^k 页 / 变粒度 m 页表 / x86 同位 PTE / ASID / TLB 失效语义；其原生场景是云端 3D DRAM 推理加速器的单地址空间 MMU。
> - RISC-V、Arm A-profile 与 M-profile、x86-64、LoongArch、MIPS、POWER、s390x 的特权模型，以及若干 RISC-V 厂商核的实际取舍。
>
> 读法：只想要结论看 §1；agent 方案看 §4；明天要拍板看 §7；挑特性看 §5（按编号）；想直接照做看 §6。§2/§3 是调研依据。

## 1. 结论摘要

1. **级数**：主流是 2–4 级。对「能跑 Linux」的 RM，**M/S/U 三级 + RISC-V 兼容的 CSR 分区与 trap 编码**是成本最低、可借鉴代码最多的选择。2 级（M+U 或 S+U）足够 MCU / 加速器 / 自制小内核。4 级（+H 虚拟化、+安全世界）建议**只预留编码与 CSR 编号，v1 不实现**。
2. **硬约束：VPN 保持 26 位 / 1GB 粒度不变**。可变页 MMU 的独有价值在「页大小写进 PTE + 每层项数可变（m 6–13）+ 一项一页 + x86 同位 PTE」，对大块映射很好。代价是 **4KB 页要独占一个 1GB 区域号**：VA 密度上限 6700 万页（全 4KB 映射 ≤ 256 GB），分配器必须按 1GB 区域对齐小页。**接受它**——RM 面向加速器/大块场景。TLB 侧不额外变差：小页按区域号低 6 位散到 64 组，1024 项仍是 4MB 覆盖，与常规 4KB TLB 同级（§4.5）。
3. **技术上最好的路线（VPN 不变）**：§3.2 的**①原样 + CPU 增强**。不动可变页规范的字面几何（规范 §1/§3/§5/§A 全部不改），只新增特权侧与 CPU 侧外围：D 位（bit6）、G 位（bit3）、ASID 8→16、TLB 维护指令编码与特权、F1–F9→trap cause 映射、A/D 位策略。
4. **建议第一批**（「最小特权闭环」，约 2–3 天）：A1–A3 + B1–B6、B10、B11 + J1–J4。跑通「ecall → 内核 → 返回」与权限检查，不依赖 MMU。
5. **第二批**（「内核就绪」，再约 2–3 天）：B8 委托 + E1–E4 + F1–F3 + C1（PMP，可选）。
6. **第三批**（「Linux 风格 MMU」，再约 4–6 天）：D1–D9、D11 落到 rmsim/spike-rm + A5 + J4 的 MMU 用例。「最小内核跑 musl」（J6）是另一个量级（+1–2 周）；真正的 Linux 移植（J7）是周–月级，应与「特权规范」分开估。
7. **Agent 隔离（§4）**：**agent 就是 U 态，唯一的区别是 `satp` 指向另一棵根**——对 ISA 零改动。基础模型 = **每 agent 一棵内核建的独立根 + 16 位 ASID + `ecall` 进出（S 换 `satp`）+ S 轻量反射**。硬件新增 **0 个 CSR、0 条指令、0 个 cause、0 个状态位**；返回 PC / SP / 入口 / 反射入口 / fault block / 句柄表 / 授权树 / 掩码表全在内核内存，agent 的根不映射。「现在是不是 agent」由 S 比较 `satp` 与 ctx 里存的 manager 根判定（§4.4.1）。权限是一棵**衰减式授权树**：父派生子的 spec 必须 ⊆ 父的能力，销毁节点级联销毁子树（§4.4.4）。agent 有 **syscall 掩码**（号 0 = 退出，掩码内直接执行，掩码外反射），这是消灭人类在环的关键（§4.4.5）。共享页打 G 跨根复用 TLB，私有页靠 ASID 隔离。**不需要**第四级特权级、U 子态位、`agent_root` CSR、专用 gate 指令、第四套 CSR bank、独立 trap 入口、per-page owner 标签、PA 范围检查、TLB 命中按当前态重判。
8. **agent 扩展是可选扩展**，不阻塞基础 M/S/U + 可变页 MMU 路线。顺序：先 M15 特权+MMU 进两个模拟器，再做 M16 agent 最小原型（§6 包 5）。
9. **Q1 已定**：Linux 风格 CPU（主要负载 AI 推理），按 §2.4 的三级 + 委托方案；§5.K 加速器轻量 profile 降为可选，不进主线。MMU 两种目标都按①原样。
10. **本轮已定**：① 目标对象 = **Linux 风格 CPU，主要负载 AI 推理**（Q1）；② **A 硬件置位 + D 软件置位**（Q7）；③ **agent 隔离对 ISA 零改动**——不做第四级、不做 U 子态位、不做 `agent_root` CSR、不做专用 gate 指令，且不留升级路径（Q10、§4.4.8）；④ 独立根作为基础模型，组根 + `AGK` 细化层默认不启用（Q9）；⑤ agent 有 syscall 掩码（Q11）。**仍缺**：agent 调用粒度的实测数字（Q13）——它决定要不要加免陷硬件。见 §7。

## 2. 各家特权模型调研

### 2.1 总表

| 架构（代表厂商） | 特权级 | 当前态 / 切换 | 控制寄存器 | 陷阱入口 / 返回 | 内存保护 / MMU | 中断 | 虚拟化 / 安全 |
|---|---|---|---|---|---|---|---|
| **RISC-V**（SiFive、T-Head、Andes、Nuclei、StarFive、香山等） | M / S / U（+ H 可选、D 调试） | CSR 隐式当前态；MPP/SPP 记录遗留态；`mret`/`sret` | 12 位 CSR：`[9:8]` 最低特权、`[11:10]=11` 只读；mstatus/medeleg/mideleg/mtvec/mepc/mcause/mtval/mscratch/… | `mtvec`/`stvec`（direct/vectored），trap 写 epc/cause/tval+状态，不写 GPR；xRET 返回 | PMP（16/64 区，TOR/NA4/NAPOT，L 锁，M 绕过）；Sv32/39/48/57 页表（R/W/X/U:G/A/D/V，satp：MODE+ASID 16+PPN）；Svpbmt/Svnapot/Svadu/Svukte/Svvptc | CLINT（timer+IPI）+ PLIC；或 AIA（APLIC+IMSIC）；mip/mie/mideleg；SBI 由 M 固件代理 | H 扩展（VS/VU、hgatp 两阶段）；Smstateen、Smepmp、Smdbltrp/Ssdbltrp、Sstc、Zicntr；SBI 固件接口 |
| **Arm A-profile**（Arm、高通、苹果、飞腾/鲲鹏等） | EL0 / EL1 / EL2 / EL3 | PSTATE.CurrentEL；SPSR_ELx 记录遗留；`ERET` | 系统寄存器（S3_… 编码）；VBAR_ELx、ELR_ELx、SPSR_ELx、ESR_ELx、FAR_ELx、SCR_EL3、HCR_EL2、TTBR0/1_EL1、TCR_EL1、MAIR_EL1、ASID | 异常向量表（VBAR + 偏移）；同步/中断/Serror；ERET 恢复 PSTATE | 4K/16K/64K 粒度；TTBR0/TTBR1 双根 + ASID；EL1&0 两阶段（stage1+stage2）；48/52 位 VA、52 位 PA；AP[2:1]、UXN/PXN、AF、nG、contiguous；硬件 A/D | GICv3/v4 + generic timer；DAIF 屏蔽位；中断路由到 EL；FIQ/IRQ/Serror | TrustZone（Secure/Non-secure）；RME（Root/Realm 世界）；MTE/PAC/BTI；PMU；RAS；调试/追踪 |
| **Arm M-profile**（Cortex-M 等 MCU） | Thread（特权 / 非特权）+ Handler，共 2 级 | CONTROL.nPRIV；MSP/PSP；EXC_RETURN | 系统寄存器（xPSR、PRIMASK/FAULTMASK/BASEPRI、CONTROL、VTOR、SHPR…） | 向量表（VTOR + 偏移）；异常/中断自动压栈 + EXC_RETURN 返回 | 无 MMU；MPU（PMSA v7/v8，区域可配）；TrustZone-M（SAU/IDAU，Secure/Non-secure） | NVIC + SysTick；优先级/抢占 | TrustZone-M；可选 FPU 惰性压栈 |
| **x86-64**（Intel、AMD、兆芯、海光） | ring 0–3（CPL = CS.RPL；门描述符 DPL 检查） | CS.RPL / CPL；SYSCALL/SYSRET、SYSENTER/SYSEXIT、中断门/陷阱门 | MSR（STAR/LSTAR/CSTAR/FMASK、EFER、GS_BASE/KERNEL_GS_BASE、CR0/CR3/CR4）；IDT；TSS/IST | IDT + 门；硬件压栈（SS/RSP/RFLAGS/CS/RIP，可切栈）；IRET；SYSCALL 不换栈、破坏 rcx/r11 | 4 级（PM L4）或 5 级（LA57）页表；4K/2M/1G；CR3 + PCID；PTE：P/RW/US/PWT/PCD/A/D/PAT/G/全局/NX/**PK（bit62:59）**；硬件置 A/D；SMEP/SMAP/UMIP/PKU/CET | APIC/x2APIC（LAPIC + IOAPIC/MSI）；IDT；优先级；NMI/SMI/MCE | VMX/SVM（root/non-root + EPT/NPT）；SMM（ring −2）；TDX、SEV-SNP 机密 VM/TME 内存加密；IOMMU（VT-d/AMD-Vi） |
| **LoongArch**（龙芯） | PLV0–PLV3（Linux 用 PLV0 内核 / PLV3 用户；PLV1/2 常规几乎不用） | CRMD.PLV / PRMD.PPLV；ERTN 返回 | CSR（CRMD、PRMD、ECFG、EENTRY、ERA、BADV、ASID、TLBIDX/TLBEHI/TLBELO0/1、PGDL/PGDH、DMW0–3…） | 异常入口（EENTRY）+ 每异常偏移；ERTN | TLB 式 MMU + **软件 refill**；TLB 项带 PS/页大小（大页）；ASID；DMW 直接映射窗；G 位 | 本地定时器、IPI、外部中断控制器（如 extioi/PCIe MSI） | LVZ 虚拟化（root/guest 模式、GSTAT 等） |
| **MIPS**（MIPS / 龙芯早期） | Kernel / Supervisor / User（Status.KSU 2 位） | KSU + Status 的 UM/EXL/ERL；CP0 | CP0：Status、Cause、EPC、BadVAddr、EntryHi/Lo、Context/XContext、PageMask、Wired、Count/Compare… | 异常向量（BEV + 偏移，带偏移槽）；ERET | TLB 式 MMU，**软件 refill**；PageMask 可变页（4KB–256MB+）；TLB 项 G 位；ASID 8 位；无硬件 walk | CP0 Cause/Status 中断位；外部中断控制器（依 SoC） | VZ 虚拟化 |
| **POWER**（IBM） | Problem state（MSR.PR=1）/ Privileged（含 Supervisor）/ Hypervisor（HV）/ Ultravisor（UV，POWER9+） | MSR.PR/HV/UV；SRR0/1 | SPR（MSR、SRR0/1、DAR、DSISR、HID、LPCR、PID、PTCR、…） | 异常向量（按中断类）；rfid 返回 | 哈希页表（HPT）或 radix 树 MMU（POWER9+）；段表/SLB；LPAR 分区 | XIVE（POWER9+）；IPI；timer | LPAR、PEF/ultravisor（安全 VM） |
| **s390x**（IBM Z） | Problem state / Supervisor state（PSW 位） | PSW.problem bit；PSW 新/旧；LOAD PSW 类指令 | 控制寄存器 CR0–CR15（CR1=ASCE）、PSW、前缀寄存器、前缀区、访问寄存器 | PSW 新值（含中断码）+ 新 PSW 装载；SVC/Program 等中断 | DAT：region 3/2/1 表 + segment 表 + page 表（4KB 页、1MB/2GB 大页）；**storage keys**（4KB 块 4 位访问键 + fetch-protection + R/C 位）；访问寄存器/home space | 中断子类（I/O、外部、SVC、program、machine check…）；PSW 屏蔽位 | PR/SM、SIE（解释执行）；LPAR |
| **加速器 / GPU**（NVIDIA、AMD、Intel、自研） | 无 M/S/U；firmware / host / workload（context）角色 | 配置阶段 → 运行阶段；context/stream 切换 | 控制寄存器 + 上下文页表指针；配置锁 | fault 上报（类型/VA/ASID/访问类型）→ 中断/消息队列 | 每 context 页表 + IOMMU/PASID + ATS；设备侧翻译缓存；权限位少（V/W/U/NX 类） | MSI/MSI-X、fault 中断 | SoC 防火墙/IOMMU；安全启动；机密计算（可选） |

### 2.2 逐家要点与可借鉴处

- **RISC-V**：把「CSR 地址自带最低特权和只读属性」做到最简洁，内核处理 CSR 越权只需查地址位；trap cause 编号与 Linux 映射成熟（0 取指未对齐、1 取指访问故障、2 非法指令、3 断点、4/6 未对齐、5/7 访问故障、8/9/11 ecall(U/S/M)、12/13/15 页故障；中断高位=1：1/3 软件、5/7 定时、9/11 外部、13 计数溢出）；`medeleg/mideleg` 委托是 Linux 的命脉。PMP 是 M 固件与 S 内核隔离的标准答案。近年扩展提醒我们哪些是「后补」的坑：A/D 位软件/硬件策略（Svadu）、Sstc、Smstateen（CSR 访问细粒度开关）、Smepmp（PMP 加强）、Smdbltrp/Ssdbltrp（双陷阱）。厂商核多数实现 M/S/U 子集 + PMP + PLIC/CLINT；MCU 级只做 M(+U)+PMP。
- **Arm A-profile**：EL0–EL3 四级，但 Linux 只用 EL0/EL1；**TTBR0/TTBR1 双根**把用户/内核高半区天然分开，ASID 在 TTBR 里——对 RM「单根 + U 位」是一个替代设计；硬件 A/D 位 + AF；GIC 与 generic timer；TrustZone/RME 说明「安全世界」是独立一级，不适合塞进 M/S/U 三级里。
- **Arm M-profile**：证明 2 级也能构成完整 OS 模型（RTOS）；MPU 是低成本保护；自动压栈/EXC_RETURN 对 Linux 意义不大（Linux 期望软件保存上下文）。
- **x86-64**：4 个 ring 里 1/2 无人用 → **少设级数不是问题**；IDT + 硬件压栈/切栈、SYSCALL/SYSRET 的无栈切换 + per-CPU scratch、swapgs 是性能妥协，RM 的 ABI 已选择「syscall 不改寄存器」（比 x86 好）；PTE 位布局（A/D 硬件置位、U/S、NX、PCID、SMEP/SMAP）是 RM 可变页规范 PTE 的直接来源；**protection key 就在 PTE[62:59]**（§4.7 的可选 `AGK` 细化层借用这个位置）；5 级页表与 52 位 PA 证明可以扩到 56 位 VA。
- **LoongArch**：PLV0–3 但 Linux 实际只用 0/3；TLB 式 + 软件 refill 是 MIPS 路线的延续，页表格式自由度大，但每个 TLB miss 都要进异常；DMW（直接映射窗）用于内核高半区固定映射——RM 的 direct map 可参考；LVZ 用独立 guest/root 模式承载虚拟化。
- **MIPS**：PageMask 是「TLB 内可变页大小」的鼻祖；软件 TLB refill 证明可变页可行，但也说明**硬件 walk + 规范定义覆盖/对齐**更适合 Linux 风格内核。
- **POWER**：problem/privileged 二分 + hypervisor/ultravisor 叠加；radix 树替代哈希页表说明「页表几何可以换代，但进程/地址空间接口要稳」；ultravisor 说明将来如需机密计算，应新增一级而非改 M/S/U 语义。
- **s390x**：只有 problem/supervisor 两态，却支撑成熟多任务 OS；**storage keys** 按 4KB 块给访问键 + fetch-protection + reference/change 位，是在页表之外的第二层保护；访问寄存器/home space 是多地址空间切换的一种做法。
- **加速器/GPU**：没有特权环，靠 context 页表 + IOMMU/PASID + fault 上报 + 固件/主机分工 + 配置只读锁做隔离。**可变页 MMU 规范的原生世界就是这里**；若给加速器设计「特权」，本质是角色/上下文隔离，而不是 M/S/U 三级。

### 2.3 对 RM 的借鉴结论

1. 实现 **M/S/U 三级**，编号沿用旧草案与 RISC-V：U=0、S=1、H=2（预留）、M=3；允许裁剪为 M/U 或只 M（用 `mstatus` 能力位或单独 `mconfigid` 暴露）。
2. 系统寄存器用 **12 位 CSR 地址 + RISC-V 分区**（0x000–0x0FF U、0x100–0x1FF S、0x200–0x2FF H、0x300–0x3FF M、0x800–0xBFF 自定义、0xC00–0xFFF 只读）；`[9:8]` 最低特权、`[11:10]=11` 只读；主要 CSR 编号照抄 RISC-V（mstatus=0x300、mtvec=0x305、mepc=0x341、mcause=0x342、mtval=0x343、medeleg=0x302、mideleg=0x303、mscratch=0x340、mip/mie=0x344/0x304、sstatus=0x100、stvec=0x105、sepc=0x141、scause=0x142、stval=0x143、sscratch=0x140、satp=0x180、mhartid=0xF14 等），便于对照 RISC-V 文档与 Linux 移植经验。
3. trap cause 照抄 RISC-V 编号；trap 入口 `mtvec`/`stvec` 支持 direct/vectored；返回指令 `mret`/`sret` 放 SYSTEM 类（见 §5.J1）。
4. 中断走「本地 timer + IPI + 外部控制器」的 RISC-V 路线（CLINT 风格 + PLIC 风格）；Linux 路线保留 **M 固件 + SBI**，小内核路线允许 S 直管。
5. MMU 选可变页规范（或 CPU 化变体），不必重造字段风格；x86 同位 PTE 已足够 Linux 内核使用。
6. 旧 XJ64 特权草案（`_t/out-of-scope/XJ64-Privilege-Manual.adoc`）里的 M/S/U、CSR 编号、cause、mret/sret 思路仍可参考；但其 Sv39 页表与旧编码（major 0x04 等）已过时，本次以 v1.3.1 编码 + 可变页规范为准。

### 2.4 特权级到底怎么选：各方案的优劣势

**特权级的本质**：硬件给软件分层，规定「谁可以执行什么指令、访问哪些内存」。层数不是越多越好——**每一层都要多一套 CSR、多一条陷阱路径、多一份验证工作**。失配的层数反而增加 bug 和开销。x86 的 ring1/ring2 几乎没人用、LoongArch 的 PLV1/PLV2 在 Linux 里也不用。

**先纠正一个常见误解**：各家编号方向不一致，不能按数字对照。RISC-V 是 U=0、S=1、M=3（**数字越大越特权**）；Arm 是 EL0→EL3（同样越大越特权）；x86 是 ring0 最特权（**反过来的**）；LoongArch 是 PLV0 最特权（又反过来）。真正要比较的是「有几层、谁管谁」。

| 方案 | 本质 | 优点 | 缺点 | 什么时候选 |
|---|---|---|---|---|
| **无特权级**（加速器/GPU 的配置态→运行态） | 没有陷阱；上电/配置阶段能写寄存器，进入运行态后锁定；靠 IOMMU/防火墙隔离 | 硬件最简单、无陷阱开销、无软件上下文切换 | 没有硬件强制的「内核/应用」隔离；出错只能复位；不能跑通用 OS | 设备侧 MMU、单地址空间推理芯片（对应 §5.K） |
| **两级：U + S**（x86 ring0/3、MIPS kernel/user、s390x problem/supervisor、RTOS） | 应用 U，OS 内核 S；ecall/syscall 直接进 S，中断由 S 直管 | 最少层数；无固件层、无 SBI 往返；性能和验证成本最低；概念最好懂 | 内核必须与固件合一：没有独立的可信固件层，无法用 PMP 保护固件；没有标准的虚拟化/安全世界落点；Linux 生态里没有 SBI 抽象 | 自包含小内核、MCU、加速器控制 CPU、不需要 Linux 移植的项目 |
| **三级：M + S + U**（RISC-V Linux 主流） | M 是最底层固件（启动、PMP、timer/IPI、关机），S 是内核，U 是应用 | ① M 可用 PMP 保护固件自身，形成可信根；② SBI 把固件能力标准化；③ **委托机制**让 U 的 syscall/缺页直接进 S，性能接近两级；④ 机器级错误有确定落点；⑤ Linux 移植路径成熟 | 多一套 M 态 CSR/trap 状态与 mret 路径；没有 Sstc 时必须经 SBI 设定时器；需要额外维护一个固件二进制 | **RM 的目标既然是 Linux 风格，三级是正解**（本清单的推荐） |
| **四级：+H 虚拟化 / +安全世界**（Arm EL0–EL3、RISC-V H、x86 VMX/SMM） | 多一层 hypervisor 或安全世界 | 能跑虚拟机/可信执行环境 | 两阶段地址翻译、更多 CSR、验证成本翻倍；单 OS 场景纯属负担 | 云虚拟化、TEE；**RM v1 只预留编号与 CSR 空间，不实现** |

**两个关键概念**：
- **委托（delegation）**：没有委托时，U 的一次 syscall 要先陷入 M，M 再软件转发给 S，返回时再走一遍。有了 `medeleg/mideleg`，硬件直接把 U 的陷阱送到 S。**这是三级方案性能不比两级差的原因。**
- **mstatus 里的 MPP/SPP（previous privilege）**：陷阱发生时硬件记住「我是从哪一级进来的」，`mret/sret` 按这个记录返回原级。

**对 RM 的具体建议**：如果第一目标是「自有内核 + musl 程序」而不是立刻 Linux，可以先用两级（M+U）省掉 SBI；但 ABI v1 已经按 `ecall` 从 U 进 S 写死，且未来要接 Linux，所以**仍建议直接做三级 M/S/U，把 SBI 压到最小集（timer/IPI/console/shutdown 5 个）**，用委托把常规陷阱直接送给 S。若 RM 的真实目标只是加速器，则不走任何 M/S/U，用 §5.K。

## 3. 可变页 MMU 规范与特权级的关系

### 3.1 规范已经给了什么、缺什么

**可直接用**：地址划分（VA 56 / PA 52 / 区域号 26 位 / 区域内偏移 30 位）、任意 2^k 页大小（SZ 0–31 → 4KB–8TB）、变粒度 m 页表（m 6–13、最多 4 级、Σm≤26）、8B PTE（V/W/U/A/NX + L + SZ + PPN，与 x86 同位）、walk 与命中公式、F1–F9 fault 分类与上报要素、ASID（8 位，仅在 TLB）、根寄存器（PA + m_root + ASID + V）、TLB 失效语义（单页/范围/上下文/全失效）、页表修改/并发规则（8B 原子写或先非 V 后 V、屏障、失效后可见性）、软件不变量 I1–I9。

**对 CPU / 多进程而言缺的（正是特权级方案要补的）**：

1. **单地址空间、无进程切换** → 需要每进程根、ASID 扩展、全局映射、内核映射（规范只有一个 ROOT 寄存器，没有特权级概念）。
2. **区域粒度 1GB** → 4KB 页占整个区域号（代价见 §4.5，不是 TLB 变差）。
3. **权限位**：只有 V/W/U/A/NX；没有 D（bit6 保留，原 x86 D 位）、没有 G（bit3，**v1 必选**——独立根下共享页跨根复用 TLB 的前提，见 §4.5）、无 R/X 独立位（读=映射即可，取指由 NX 禁；与 x86 同构，可接受）。**`62:57` 六位空闲**——agent 基础模型不占用（独立根不需要 key 位）；只有启用组根 + `AGK` 细化层时才取其中 4 位（§4.7）。
4. **TLB 维护指令只有语义，没有编码**；谁可执行（S/M vs U）、操作数怎么给（VA/ASID/范围）、与屏障的顺序都待定。
5. **没有特权级/权限检查**：M/S/U 当前态、CSR 访问检查、M 模式访问、内核对用户页访问的 SUM/SMAP 类控制都不在规范里。
6. **fault 细分码 ↔ trap cause/tval 的映射**未定义（F1–F9 需要落到 cause 12/13/15 或 1/5/7，并保留细分信息）。
7. **TLB 命中判定只比 TAG + 掩码**，不含权限位与当前态的联合判定——agent 基础模型（独立根）**不需要**补这条，权限完全来自 agent 自己的根；只有启用组根 + `AGK` 细化层时才必须补（§4.7）。但 **G 位需要一条新不变量**：G=1 只允许用于所有根中 VA→PA、权限、SZ 完全一致的页（§4.4.2）。
8. 中断、定时器、委托、启动、固件——属于特权卷，不在这份 MMU 规范。

### 3.2 技术路线对比（硬约束：VPN 固定 1GB / 26 位）

**结论先行：在「VPN 不动」的前提下，技术上最好的路线是「① 原样 + CPU 侧增强」。**

| 选项 | 做法 | 优点 | 代价/风险 | 判定 |
|---|---|---|---|---|
| **① 原样 + CPU 增强（推荐）** | 保留 1GB VPN / 26 位 / Σm≤26 / 4 层；在其上增补 D 位、G 位、ASID 16、**D=0 独立 fault 码**、TLB 维护指令、F1–F9→cause 映射、A/D 策略、根寄存器特权访问（`AGK` 与 TLB 权限/态判定只在启用细化层时才要） | **完全不动可变页规范的字面几何**（规范 §1/§3/§5/§A 不改）；现成的 8B x86-同位 PTE、变粒度 walk、一项一页、TLB 失效语义都可直接使用；改动集中在「特权/CPU 外围」，风险与验证量最小；仍支持 4KB–8TB 任意页；**agent 隔离不需要任何新 CSR**（根就是 `satp`） | 4KB 页必须占满一个 1GB 区域号：VA 密度上限 256 GB，分配器要按区域对齐（**接受为场景边界**） | ✅ **选它** |
| ② 区域粒度 → 4KB | 把 VPN 改为 `VA[55:12]`（44 位） | 4KB 页密集 | **违反硬约束**；重写规范 §1/§3/§5/§A 全部文字；Σm 上限改 44，两套页表分配与 TLB 索引重设计 | ❌ 已否决 |
| ③ 双模式（原样 + 标准 4 级 9 位） | 根寄存器加 MODE 选两种 walk | 小页能用标准档位、大块用可变页 | 两套 walk/PTE/TLB/失效路径，规范与验证翻倍；MODE 切换与映射隔离复杂 | ⚠️ 过度设计 |
| ④ 暂不做 MMU | 只做特权+trap，地址直通 | 最快 | 无页保护/进程隔离，mprotect/munmap 永久空实现 | ❌ 不能作为长期方案 |

**为什么①的代价可以接受**：规范 §1 明确「一个区域号最多对应一页」，所以 4KB 页天然独占 1GB 区域号——这不是缺陷，是拿 VA 密度换「一项一页 + 尺寸写在 PTE + 失效按页精确」的简洁性。RM 面向大块/加速器场景，页大小本来就是 512MB/1GB/8MB 这种量级，4KB 只用于描述符和控制结构，数量少。只要内核在分配 VA 时按 1GB 粒度对齐小页、且不把大块按 64GB 步长摆放（§4.5 的 TLB 组别名坑），就不会踩到抖动；真正密集小页的场景（通用 Linux 用户态堆/栈）不在 v1 目标内。

**①路线上 CPU 化必须补的**（不碰规范正文，只在外围新增）：

- 根寄存器从「软件写 ROOT」变为 **S 模式 CSR（satp 风格）**，带 MODE/PPN/m_root/ASID/V；M 可读写、S 可写、U 不可访问（D1/D2）；
- PTE 的 `bit3` 启用 G（全局页，**必选**）、`bit6` 启用 D（脏位），其余保留位不变（D3）；`62:59` 留给可选的 `AGK` 细化层（§4.7）；
- ASID 从 8 位扩到 16 位（规范 §12 允许 4–16），TLB 标签加宽（D5）；
- TLB 维护指令（单页/范围/上下文/全失效）编码到 SYSTEM SYS imm18 空间，S/M 可执行（D6）；
- **agent 不需要任何新 CSR**：根就是 `satp`，S 在 `agent_enter` 里写它、退出时写回 ctx 里存的 manager 根；句柄表与授权树是内核内存里的普通表（L2/L3）；
- **TLB 命中判定加入权限位与当前态**（条目存原始权限位，D4/D10）——**只在启用组根 + `AGK` 细化层时才需要**；基础模型（独立根）不需要；
- F1–F9 fault 映射到 trap cause 12/13/15（+ 可选细分 CSR 保存 F 码）（B7/D4）；
- **A/D 位策略已定：A 硬件置位 + D 软件置位**（D 走写保护 fault，由 S 置位；agent 的 D=0 fault 置 D 重试、不反射，见 §4.4.6）（D8）；
- 每进程上下文：进程根 + ASID 管理，切根按规范 §8 的屏障/失效顺序（D5/D7）；agent 独立根按 §4.5 的页表几何建（私有页 < 1 GB 走 4 层 `6+6+7+7`，每 agent 3 KB；≥ 1 GB 走 `m_root=10` 根表叶子，8 KB）；

**页大小示例（VPN 26 位不变，规范原文）**：512MB 页 → `Σm=26`（如 9+9+8），叶子覆盖 1 个区域，`SZ=17`，区域内后 512MB 不映射；1GB 页 → `Σm=13+13`，`SZ=18`，覆盖正好 1 区域；8TB 页 → 根表 `m=13`，`SZ=31`，一项覆盖 8192 区域。4KB 页 → `Σm=26`，`SZ=0`，占满一个区域号只映射开头 4KB。

### 3.3 无论选哪条，CPU 化都要补的（对应 §5 的 D/H 项）

- 根寄存器特权访问 + 每进程根 + ASID 16 位（D1/D2/D5）；agent 复用同一个 `satp`，句柄表与授权树在内核内存（L2/L3）；
- PTE 补 D 位（bit6，与 x86 D 同位）、G 位（bit3，agent 共享页跨根复用 TLB 必需）+ **G 位不变量**（G=1 只用于所有根中 VA→PA、权限、SZ 完全一致的页）；U=0 仅 S/M 可访问；NX/SUM/SMAP（D3/H2/L3）；
- TLB 维护指令编码与特权（D6）；
- TLB 命中的权限/态联合判定（D4/D10）——**只在启用 `AGK` 细化层时需要**；
- fault F1–F9 → trap cause/tval 细分（D4/B7）；
- **A/D 位策略：A 硬件置位 + D 软件置位**（D8）；
- 内核映射/direct map/MMIO（D9/D12）；
- 多核 TLB shootdown（G4）、SMP 内存模型确认（G3）。

## 4. Agent 隔离：需求、机制与方案

### 4.1 威胁模型与判据

**场景**：一个宿主进程（manager，跑在 U）里驻留多个不可信 agent。agent 共享大块只读资产（模型权重），各有私有状态（KV cache / 上下文 / 临时激活）。**manager 本身是 LLM 驱动的编排器**，会派生自己的子 agent，子 agent 再派孙 agent；整棵树无人值守连续运行数天。

**威胁模型（先写死，后面所有设计都由它推出）**：

- **S 内核是可信基**（唯一的可信锚）；M 固件在 S 之下，同属可信基。
- **manager（编排器）不可信**：它是模型驱动的，行为不可预判、会被注入、会漂移。「可信」在这里不是一个能从代码推出的性质。
- **agent 不可信**；agent 之间互不可信；整棵授权树上任意节点都不可信。
- **人在环只在最顶层一次**：给编排器的初始授权由人定；往下每一层由父节点衰减式派生，全自动。
- **多租户平台（平台方与租户分离、S 也不可信）不在本模型内**——那需要硬件可信根与内存加密，属另一条路线。
- **侧信道（共享 LLC、内存控制器、3D DRAM bank 与时序）不在本模型内**——任何进程内/进程间隔离都挡不住，要靠调度隔离或时间分区。

**必须成立的六条性质**：

| # | 性质 | 靠什么保证 |
|---|---|---|
| P1 | agent 只碰授权过的内存 | 独立页表根（MMU） |
| P2 | agent 不能改自己的授权 | `satp` 只有 S/M 能写；授权树与掩码表在内核内存，agent 的根不映射内核页 |
| P3 | agent 不能带着自己选的控制状态回 manager | 返回 PC / SP 存在内核 ctx，agent 写不到 |
| P4 | 越权被检出、报给 manager、且不可伪造 | 异常进 S；S 靠比较 `satp` 判定在不在 agent 里；fault block 在 manager 私有页 |
| P5 | manager 一定能收回控制 | 定时器中断（S 级）→ 强制返回 |
| P6 | agent 之间互不可达；子 agent 的权限不超过父 agent | 每 agent 一棵根；派生时 S 检查「子 ⊆ 父」 |

**两个维度要分开看**（v0.16 的表把它们混成一个「切换」）：

| 维度 | 决定什么 | 判据 |
|---|---|---|
| **生命周期**（短命 / 常驻 / 数天） | 隔离的**建立/撤销**成本重不重要 | 短命 → 建立成本要低；数天常驻 → resume 是主路径，abort 降为兜底 |
| **调用频率**（一次推理调用 agent 多少次） | 进出受限态的固定成本值不值 | 每次调用 ≥ 10^5 拍 → `ecall` 往返（400–600 拍）够用；< 10^4 拍 → 先加大粒度，再考虑免陷指令 |

### 4.2 相关机制盘点（五类）

| 类别 | 代表 | 隔离的是什么 | 用户态能建映射吗 | 切换要陷内核吗 | 独立地址空间 | 硬件成本 |
|---|---|---|---|---|---|---|
| **① 保护键（key per page）** | Intel MPK/PKU（`WRPKRU`）、Donky（RISC-V PTE 高位 + PMP） | 同一张页表上叠加访问权限 | 不能，映射仍由内核建 | 不陷（一条用户指令） | ❌ 只有一张 VA→PA，键只管权限 | 极低：PTE 几位 + 一个用户寄存器 |
| **② 切换页表根** | LightZone（TTBR0 切换）、lwC、SpaceJMP | 整套 VA→PA 映射 | 看实现（用户态自管则要 PA 范围检查） | 不陷（call gate / `lc_set`） | ✅ 同 VA 可映射不同 PA | 中：根寄存器 + 句柄/域表 |
| **③ 能力指针** | CHERI（128b capability）、CHERIoT | 每个指针的边界与权限 | 能，能力可派生子能力 | 不陷（纯用户态委派） | ✅ 能力就是边界 | 高：指针变宽、工具链/ABI 大改 |
| **④ 能力句柄（fd/令牌）** | Capsicum、Landlock | 文件/对象级权限，不是页级 | 不涉及页表 | 不涉及 | ❌ 管不了内存页 | 低：复用 fd 表 |
| **⑤ 软件沙箱（SFI）** | WebAssembly、Native Client、LFI | 纯软件检查每次访存 | 不适用 | 不陷 | ✅（独立线性内存） | 无硬件，但每次访存加边界检查 |

**RM 的位置**：落在 ② 与 ① 的交叉处——**根由内核建，agent 只能通过 `ecall` 让 S 换根**。所以不需要 ② 原本配套的「用户态自管页表 + PA 范围检查 + owner 标签」（那套东西的唯一目的是防止用户态自己建表时映射到别人的物理页，而 agent 根本没有写页表/切根的能力，前提消失）。① 最大的洞是 MPK 的 PKRU 是**任意 U 代码都能写**的寄存器，所以 ERIM 这类系统必须靠二进制改写/SFI 防止不可信代码执行 `WRPKRU`——把安全寄托在工具链上。RM 不走这条路：agent 的根由 S 换、agent 写不了 `satp`，**不需要 SFI、不需要改编译器、不需要新特权级**。

**磁盘隔离与页表正交**：MMU 规范明确「无换页、无进程切换」，页表管不了磁盘。磁盘隔离走能力式 fd（Capsicum/Landlock），或把存储区间映射成 agent 地址空间里的内存窗口（文件映射/块映射）。强行让页表隔离磁盘 = 实现 mmap/swap，与「无换页」前提冲突。

### 4.3 现有工作的位置

| 工作 | 年份/venue | 机制 | 用户态建表 | 切换免陷 | 独立地址空间 | 部分共享 | 与 RM 方案的差别 |
|---|---|---|---|---|---|---|---|
| **Intel MPK / PKU**（+ ERIM, USENIX Sec 2019） | 2016–2019 | PTE[62:59] 4 位 key + 用户可写 PKRU | 否 | 是（`WRPKRU`） | 否 | 权限隔离 | PKRU 任意 U 代码可写；无「manager 授权 agent」的上下级；ERIM 靠二进制改写兜 |
| **Donky**（Schrammel 等） | USENIX Sec 2020 | RISC-V PTE 高位存 domain key + PMP 护页表 + call gate | 否（内核建表） | 是 call gate | 否 | 权限隔离 | 不可信域仍在 U、靠 PMP 护页表；RM 不用 key，靠「一棵它写不到的根」——页表本身在 agent 的根里不可见 |
| **HFI**（Hardware Fault Isolation，RISC-V 提案） | 2023–24 | 用户态可配置 fault handler，多 domain | 部分 | 是 | 否 | 权限隔离 | 定位是 SFI 加速，不引入低于 U 的态 |
| **Dune**（Belay 等，MIT） | OSDI 2012 | 用 VT-x 让进程直接管自己的 EPT | 是 | 是（VMFUNC） | 是 | 是 | 依赖 VT-x、x86-only、重 |
| **lwC**（Litton 等） | OSDI 2016 | 进程内多 compartment，`lc_set` 切换 | 是 | 是 | 是（独立 arena） | 是 | 切 compartment 仍需内核建表；不面向 agent 授权 |
| **SpaceJMP**（El Hajj 等） | **ASPLOS 2016** | VA 与地址空间解耦，线程在多个 VAS 间切换 | 是 | 部分（需内核切换） | 是 | 是 | OS/库方案，不是硬件原语；原型在 DragonFly BSD 与 Barrelfish |
| **LightZone** | ASPLOS 2024 | ARM64 进程内隔离：跑在 EL1，用 secure call gate + TTBR0 或 PAN 做域切换 | 部分 | 是（call gate） | 是（多 stage-1 页表） | 是 | **最接近 RM**；差别是它把隔离域抬到 EL1（要改内核），RM 两边都留在 U、只换 `satp`，内核不用改 |
| **MicroGuards** | arXiv 2306.14202 | 内存标签 + 内核虚拟内存标签层，多线程进程内特权分离 | 部分 | 是 | 部分 | 是 | 面向嵌入式/移动，用 MTE/MD 标签；RM 用独立根 |
| **CHERI / CHERIoT** | 2014–今 | 128 位能力指针，sealed capability 做 compartment switch | 是 | 是（门调用） | 是 | 是 | 最优雅，但改指针表示、C ABI、工具链全栈 |
| **LFI / WASM / NaCl** | — | 纯软件 SFI，机器码校验 | 不适用 | 不陷 | 是（独立线性内存） | 是 | 无硬件改动但每次访存有边界检查开销 |

**结论**：「内核建的独立根 + S 在 `ecall` 里换根 + 衰减式授权树 + syscall 掩码 + 共享页靠 G 位跨根复用 TLB」这个精确组合，**初步检索（非正式查新）**未见完全命中。可主张的差异点：

1. **信任方与不可信方都在 U，区别只是根不同**——现有 in-process 隔离要么把不可信域留在 U、靠 key 寄存器/SFI 兜（MPK/ERIM/Donky），要么把隔离域抬到内核态/虚拟化（LightZone/Dune）；RM 不需要新特权级，ISA 一行不改。
2. **换根由 S 在 `ecall` 里完成**，不引入新指令、不引入新 CSR；agent 拿不到别人的根（`satp` 只有 S/M 能写、句柄表与授权树在内核内存、衰减规则保证子 ⊆ 父）。
3. **共享页靠 G 位跨根复用 TLB，私有页靠 ASID 隔离**，不需要把 agent 编进权限判定逻辑。
4. **与可变页 MMU 结合**：独立根的页表成本被大页摊薄到每 agent 约 3 KB（§4.5），这是固定 4KB 页的机器上做不到的。
5. **agent 有 syscall 掩码**，能自己跑 I/O 而不经过 manager——现有工作里不可信域要么没有 syscall、要么与可信域共用同一套。

**要发表还需做的**：正式查新（Scholar/Semantic Scholar/专利）；矩阵化对比（隔离粒度、切换开销、共享、硬件改动、ABI 兼容性）；rmsim + spike-rm 原型与开销评估；安全分析（agent 提权路径、页表保护、共享页泄漏、侧信道列为 out of scope）。

**引用待核**：专利 EP3504629A1、JP7327744B2（按特权级增强每页访问权限 / 子页权限模型）以及 2026 年两篇 Zenodo 预印本（Depth Permission Gate、Progressive Capability Delegation）——**未核实**，正式引用前须逐个验号。另外 LITE（ASPLOS 2018，进程内隔离 + 页表标签）方向高度相关，我未核到原文，应纳入对比。

### 4.4 RM 的方案：S 换根 + 授权树（ISA 零改动）

一句话：**agent 就是 U 态，唯一的区别是 `satp` 指向另一棵根；进出由 S 在 `ecall` 里完成；权限是一棵衰减式授权树，树在内核里。**

**ISA 相对 RISC-V 零改动**：不新增特权级、不新增状态位、不新增 CSR、不新增指令、不新增 trap cause。M/S/U、委托、trap/CSR、`ecall`/`sret`、SBI 全部照 RISC-V。agent 隔离是这套 MMU 之上的一层 S 软件。

三层结构，每层各有一个「agent 写不到」的东西：

| 层 | 机制 | agent 写不到的东西 |
|---|---|---|
| **域**（能碰哪些内存） | 每 agent 一棵独立根 + 16 位 ASID；共享页打 G | `satp`（U 态写 S 级 CSR → 非法指令，现成规则） |
| **门**（怎么进、怎么出） | `ecall` 双向，S 换根；v1 深度 1（**内核策略**，硬件无上限） | 内核 per-thread ctx（返回 PC、SP、入口、反射入口）——agent 的根不映射内核页 |
| **身份与授权**（谁、凭什么） | 单调不复用 ID + 父指针 + syscall 掩码 + 配额 | 授权树与掩码表在内核内存，agent 的根不映射 |

**载体**：manager 进程里的**同一个线程**——S 在 `agent_enter` 里给这个线程换根，所以 agent 不是线程，是同一线程上的一段受限执行期。推论：没有调度器参与、没有独立调度实体。

#### 4.4.1 判据：靠比较 `satp`，不需要状态位

任一时刻 hart 处于 M / S / U 之一——**没有第四个态**。S 判断「当前是不是 agent」的方法：

```
当前 satp ≠ ctx.manager_satp  →  在 agent 里
当前 satp == ctx.manager_satp →  在 manager 里
```

每棵根一个独立 ASID（16 位），比较必然可靠。为什么这个判据伪造不了：

- agent 写不了 `satp`（U 态写 S 级 CSR → 非法指令，cause 2，**现有规则**）；
- manager 的根存在内核 ctx，agent 的根不映射内核页；
- ASID 由 S 分配，不会撞。

**原本设想的 `AG` 态位、`previous-agent` 位、`agent_root` CSR 都是为「硬件自己挑根」服务的**——即免陷进门。一旦接受进门也要陷 S，硬件那个选择器就没有存在理由：S 本来就有能力写 `satp`。

**trap**：agent 的异常/中断进 S（委托后）或 M，用 S/M 的 trap CSR，不需要第四套 CSR bank、不需要独立入口。

**agent 与 manager 的差别只有两行**：根不同；`ecall` 与 fault 的解释不同。其余（指令集、CSR 权限、栈对齐、`r63 == 0` 约定、编译契约）完全相同。

#### 4.4.2 域：每 agent 一棵独立根

| 项 | 做法 |
|---|---|
| 根从哪来 | **内核建**。`agent_spawn(spec)` 分配一棵根表，返回句柄；`agent_map(handle, va, pa, perms, size)` 填映射 |
| 句柄表 | 内核建，句柄是索引；表项 = 根 PA + m_root + ASID + V + `entry_pc` + `entry_sp`。**就是内核内存里的一张普通表，不需要 CSR** |
| 当前根 | **就是 `satp`**。S 在 `agent_enter` 里把 agent 的根写进 `satp`，退出时写回 manager 的根（存在 ctx 里） |
| 谁能写根 | **只有 S/M**（现有 `satp` 权限规则）。agent 改不了自己的根，这是结构性的 |
| 句柄校验 | `agent_enter` 里 S 查表失败（越界 / V=0 / 本线程已在 agent 内）→ **返回错误码**，不换根 |
| ASID | **必须 16 位**。8 位在 >256 个 agent 时要回收，回收要刷 TLB，那才是真正的「每次都重新取」 |
| 共享页 | 全 agent 共享、同 VA→PA→权限→SZ 的页（权重、代码）**打 G**（全局页，不带 ASID 标签），跨根复用同一条 TLB 项 |
| 部分 agent 共享 | **不能打 G**。要么复制映射（接受 N 份 TLB 项），要么把共享的那几个 agent 放进同一棵根（组根） |

**G 位不变量（MMU 规范侧要加）**：G=1 只允许用于**在所有根中 VA→PA、权限、SZ 完全一致**的页。否则会出现「agent 3 命中一条它自己根里根本没有的映射」——那就是越权。共享但权限不同的页（agent 1 读写、agent 2 只读）不能打 G；需要时用 VA 别名（agent 用只读别名的 G 页，manager 用可写别名的非 G 页）。**配套的失效规则**：G 页不带 ASID 标签，所以**按 ASID（上下文）失效对 G 页无效**——G 页只能按 VA 或全失效清除（与 RISC-V `sfence.vma` 带 asid 版本不影响 global 页同义）。内核在 unmap 一个 G 页时必须按 VA 失效或全失效，否则其他根会继续命中已撤销的映射。

**每棵 agent 根必须映射内核（U=0）**：否则 agent 一 fault，S 的 trap 入口取指就二次故障。Linux 本来就把内核映射在每个地址空间里，所以这不是负担，但必须写成不变量（K3）。

#### 4.4.3 门：双向 `ecall`，S 换 `satp`

**进入**（manager → agent）：

```
manager（U）：ecall，syscall 号 = agent_enter(handle)
S：
    校验句柄（越界 / V=0 / 本线程已在 agent 内）→ 失败返回错误码，不换根
    内核 per-thread ctx ← { manager 返回 PC（sepc+4）、manager SP、manager 的 satp、句柄 }
    satp ← 表项（根 PA + m_root + ASID）        # ASID 切换不刷 TLB
    SP   ← 表项.entry_sp                        # 切到 agent 自己的栈
    sepc ← 表项.entry_pc
    sret
```

**退出**（agent → manager）：

```
agent（U，satp = agent 的根）：ecall，syscall 号 = 0
S：satp ≠ ctx.manager_satp  →  在 agent 里
    查 syscall 号：0 → 退出 agent
    satp ← ctx.manager_satp
    SP   ← ctx.manager_sp
    sepc ← ctx.manager_pc
    sret
```

**硬件一个新东西都没有**：`satp` 是现成的 S 级 CSR，`ecall`/`sret` 是现成指令，句柄表与 ctx 是内核内存里的一张表和一块结构体。

- **为什么不用专用指令**：专用指令要在硬件里原子完成「存返回 PC / 存 SP / 切 SP / 切根」，这四个值就必须放在 agent 写不到的地方 → 一整组受保护 CSR（`agent_ret_pc` 带 valid 位、`agent_saved_sp`、`agent_entry_sp`）+ 译码期合法性检查（agent 态执行进入门非法、manager 态执行返回门非法、valid=0 非法）。走 `ecall` 后这些全部消失：**8 个 CSR → 0 个，2 条指令 → 0 条**。保护来自页表（agent 的根不映射内核页），不是来自一条新的「CSR 在 agent 态只读」规则。
- **为什么不需要 `agent_root` CSR**：那个 CSR 的唯一用途是让硬件在 `AG` 位为 1 时改用它当根。既然进门也陷 S，S 直接写 `satp` 就行——**「当前根」这个硬件选择器没有存在理由**。
- **代价**：进出各一次 trap，往返约 300–500 拍（trap 入口存 GPR + S 校验/读写 ctx + 写 `satp` + `sret`），而专用指令往返约 140 拍。差出来的 200–350 拍是删指令的唯一代价，按 §4.7 第 1 条的设计假设（每次调用 ≥ 10^5 拍）占 0.3–0.5%。若实测掉到 10^4 拍以下，才值得重新考虑免陷——**那时加回来是纯优化，状态机一个字不改**（进入/退出的语义、ctx 字段、异常路径全部不变，只是把「S 做」换成「硬件做」）。
- **为什么必须切 SP**：不切 SP 就等于 agent 继承 manager 的栈，而 manager 的栈在 agent 的根里没映射，agent 一压栈就 fault；反之若让 manager 先自己切 SP，旧 SP 又没有安全的地方存。所以 SP 的保存与切换必须由 S 做，且保存位置（内核 ctx）agent 不可达。
- **返回 PC 保护**保证 agent 不能劫持回 manager 的任意 PC（否则等于直接提权）。存在内核 ctx 里，agent 写不到。
- **不新增 cause**：agent 的 `ecall` 就是 U 的 `ecall`（cause 8），S 靠比较 `satp` 区分语义。
- **`sret` 不清 GPR**：agent 继承 manager 的全部寄存器（只换 SP），所以 manager 必须在 `agent_enter` 前清敏感寄存器；返回时 agent 可污染 manager 的寄存器，manager 不得假设任何 callee-saved 语义。
- **嵌套深度**：**硬件上无上限**——S 把返回 PC / SP / `satp` 存进内核内存的 ctx，ctx 完全可以是一个栈，和内核嵌套 trap 是同一回事（硬件也只有一套 `sepc` / `sstatus.SPP`，嵌套 trap 照样任意深）。v0.18 说的「ctx 只有一套」是**硬件约束**（`agent_ret_pc` / `agent_saved_sp` / `agent_root` 都是单槽寄存器），那三个寄存器 v0.19 已经删了，约束跟着消失。**v1 仍然限到 1，但理由换成内核策略**：abort 与反射在深度 1 时语义无歧义（强制返回就是回 manager，反射就是报给 manager）；多层要先定义「退到哪一层」——退到直接父 agent（授权上的上一级）还是退到顶层 manager，两者在「跑数天无人值守」下行为不同。深层用「每层一个线程」表达，代价见 §4.4.4 衰减规则第 4 条。

#### 4.4.4 授权树与生命周期

| 角色 | 职责 |
|---|---|
| 人 | **一次初始授权**：给编排器的根能力边界（能碰哪些文件、多少带宽、能派多少子 agent） |
| manager / 编排器（U） | **派生者**：给子 agent 出 spec；可随时收回 |
| 内核（S/M） | **执行者与裁判**：建根、填映射、失效 TLB、**检查「子 ⊆ 父」**、级联收回、强制返回 |
| agent（U，换了根） | **自动继承者**：运行时 MMU 按它自己的根自动放行或 fault；不申请、不改页表 |

**生命周期（六个 syscall 号）**：

| syscall | 作用 |
|---|---|
| `agent_spawn(spec)` | 分配 ID + 根表 + 句柄槽；**检查 spec ⊆ 调用者自己的能力**（可映射的 PA 集合、掩码、配额都是调用者的子集）；记父节点。调用者只能是**自己的根**（agent 在自己里面派生子 agent）或 manager 的根（顶层编排器） |
| `agent_map(handle, va, pa, perms, size)` / `agent_unmap` | 在该根里填/删映射；**归属校验**：`handle` 必须是调用者自己或它的后代，且 `pa` 必须在**调用者自己根的已映射集合**内（不能把祖先的私有页映射进自己的根） |
| `agent_destroy(handle)` | **级联销毁整棵子树**（递归），释放根表与句柄槽，按 ASID 失效；**归属校验**：`handle` 必须是调用者自己或它的后代——agent 不能销毁祖先或兄弟（否则授权树失效） |
| `agent_enter(handle)` | **进出路径**（不是慢路径）：S 校验句柄、存 manager 返回 PC/SP 与 manager 的 `satp` 到内核 ctx、写 `satp`、切 SP、`sret` 到 `entry_pc`；已在 agent 内再调 → 错误码 |
| `agent_resume(handle)` | 反射后恢复：S 把 ctx 里存的 agent GPR / 向量状态与 `satp` 装回，`sret` 回 agent（§4.4.6） |

**衰减规则**（S 在 `agent_spawn` 里强制，四条全过才建）：

1. 子的根里能映射的 PA 集合 ⊆ 父的根里已映射的 PA 集合（或父有权限的范围）；
2. 子的 syscall 掩码 ⊆ 父的掩码；
3. 子的配额 ≤ 父的**剩余**配额（父的配额是整棵子树的总量，不逐层叠加）；
4. 树深度 ≤ 配置上限（v1 建议 8–16）——防止无限派生。**注意这是「授权树」的深度，不是「进入」的深度**：`agent_enter` 的嵌套深度 v1 限为 1（§4.4.3；这是**内核策略，不是硬件约束**——S 的 ctx 做成栈即可任意深，ISA 零改动），所以树深 > 1 时每一层要跑在自己的线程上（`clone`/pthread）。**代价要说清**：每层一个线程时，反射与强制返回一律回到**顶层 manager 的根**，不经过中间层的 agent——授权树在 spawn 时由 S 强制衰减与级联收回，但运行时监督是平的。要让中间层 agent 收到子 agent 的 fault，就得支持 ctx 栈（纯内核软件）。

**级联收回**：销毁一个节点时递归销毁整棵子树。S 走一遍子树，对每个节点按 ASID 失效 TLB；涉及 G 页的映射要按 VA 或全失效（G 页不带 ASID 标签，见 §4.4.2）。**这一条是「人定一次策略、然后走开」能成立的前提**——收回一个编排器必须能连带收回它派生的一切。

**与 v0.16 的「0 个新 syscall、无内核对象」不同**：有内核对象（ID + 根 + 句柄槽 + per-thread ctx + 授权树节点），但它仍不是进程——没有调度实体、没有内核栈、没有独立的信号/文件上下文。并发仍然用现有 `clone`/pthread：每个线程各自处于 agent 态，`satp` 随线程上下文保存（ctx 在内核内存里，本来就跟着线程走）。

#### 4.4.5 能力 = 根 + syscall 掩码 + 配额

`agent_spawn(spec)` 时 S 落三样，构成这个 agent 的全部能力：

| 组成 | 限制什么 | 谁执行 | 什么时候查 |
|---|---|---|---|
| **根** | 能访问哪些内存 | 硬件 MMU | 每次访存——walk 本来就要做，**零额外成本** |
| **syscall 掩码** | 能调哪几号 syscall | S 查一张表 | 每次 `ecall` |
| **配额** | 能用多少资源 | S 读 PMU 累加，超限杀 | 进出边界采样 + 定时器中断 |

**根是能力，稳态下不查权限。** 授权在 spawn 时一次性完成，之后 agent 的每一次访存只被 MMU 查——而那个 walk 本来就要做。所以「权限检查」在稳态下的成本是零。这是能力模型相对 ACL 的全部优势，也正是「bypass 权限检查」能成立的原因。

**agent 的 `ecall` 语义**（S 靠比较 `satp` 判定在 agent 里之后）：

| syscall 号 | 处理 |
|---|---|
| 0 | **退出 agent**，返回 manager |
| 在掩码内 | 直接执行（无人、无 manager 参与） |
| 不在掩码内 | 反射给 manager |

**掩码只管「能不能调这一号」，不管「能对哪个 handle 操作」**——后者由**归属校验**保证（K13）：`agent_spawn/map/unmap/destroy` 的 `handle` 必须是调用者自己或它的后代，`agent_map` 的 `pa` 必须在调用者自己根的已映射集合内。没有这一条，agent 只要掩码里有 `agent_destroy` 就能把父节点和兄弟一起销毁，授权树当场失效。

**为什么要给 agent syscall 能力**：如果 agent 一条 syscall 都没有，它想读写文件只能写信箱页 → `ecall` 回 manager → manager（LLM 驱动）代做。而 LLM 可能停下来问人、可能判断错、可能自己卡住——**人类在环就是从这里进来的**。给掩码之后 agent 自己调，S 查表放行，全程无人。

配额的具体做法：

| 资源 | 计量方式 |
|---|---|
| CPU 周期 / 指令 | 进出边界读 PMU 累加；定时器中断里再采一次 |
| 内存 | 页表本身就是精确账（根里映射了多少页） |
| DRAM 带宽 | PMU 事件 + overflow 中断（RISC-V 现成机制），超限进中断 → S 杀 |

**带宽是 3D DRAM 推理芯片上真正的稀缺资源**，也是这个场景里唯一软件做不细的一项——软件只能在 agent 进出边界采样，一个连跑三小时的 agent 只得到一个累计值。配额本来就是累计量，够用；若要更细才需要 per-agent 硬件计数器（§4.7 开放项）。

#### 4.4.6 异常、取消与 resume

**所有异常都进 S**（保持 trap 模型统一，S 保留限流/记账/兜底的策略权）。S 判定「在 agent 里」之后走一条**轻量专用反射路径**，不走信号机制：

```
agent fault（越权 / 缺页 / D=0 首次写 / 非法指令 / 未对齐）
  → trap S，cause 照常（页故障 12/13/15、非法指令 2…）
S: satp ≠ ctx.manager_satp  →  在 agent 里
   ├─ D=0 首次写，且 PTE 的 V/W/U 已满足该 agent 的授权
   │     → 置 D、按 VA 失效该 ASID 的 TLB 项、`sret` 回原 PC 重试
   │       （不反射、不通知 manager —— 否则 agent 写自己私有页的第一笔就被杀死）
   └─ 其余一律不补映射：
         satp ← ctx.manager_satp        # 先切回 manager 的根才能写 manager 私有页
         写 fault block（va / cause / 访问类型 / 句柄 / agent 根）到 ctx 指向的 manager 私有页
         PC ← ctx.fault_entry,  SP ← ctx.fault_sp
         sret
manager handler（U，manager 私有栈）→ 决定：补授权后 `agent_resume` / 重新 `agent_enter` / 杀 / 记录
```

- **不用信号帧、不用 `rt_sigreturn`、不用 altstack**：省掉两次内核进入（trap + sigreturn）与帧构造/校验，约 100–200 拍，比完整信号往返便宜一个量级。
- **fault info 对 agent 侧统一报「访问被拒」**，不区分 `V=0` 与授权不匹配——否则 agent 可以用 fault 码探测 manager 的映射布局。manager 想知道是「漏授权」还是「野指针」，自己访问一下就知道（它在自己的根里）。
- **fault block 与 handler 栈都在 manager 私有页**，agent 的根里没有映射，所以 agent 看不到也改不了——**这是结构性安全，不依赖谁记得写对**。
- **反射路径上多一次 `satp` 写**：写 fault block 之前必须先切回 manager 的根（agent 的根里不映射 manager 私有页）。ASID 切换不刷 TLB，这次写几乎免费。

**resume 是 v1 主路径，abort 降为兜底**。数天无人值守的 agent 不能因为一次越权就丢掉三天的状态：

```
resume：S 在反射前把 trap 帧里的 64 个 GPR（含 r63）与向量状态存进 ctx
        → manager 补授权 / 修好 → `agent_resume(handle)`
        → S 恢复 agent 的 `satp` 与 GPR、`sret` 回 agent
abort： 不存 GPR，反射即杀死；重新 `agent_enter` 即重入
```

两者**零新硬件**——trap 入口本来就保存全部 GPR（B10），只是多一份拷贝进 ctx。代价是 RM-VD 向量状态的快照（视寄存器宽度，几十到几百字节），只在 fault 时付。

**取消/超时**：定时器中断到内核 → 内核**直接执行强制返回**（`PC ← ctx.manager_pc`、`SP ← ctx.manager_sp`、`satp ← ctx.manager_satp`）。返回状态在内核 ctx 里、agent 不可达，所以这条路径既简单又不可伪造，比走信号帧更干净。**不做 GPR 保存 = 杀死，不是暂停**；共享页上的可写结构可能处于半更新状态，manager 必须自己处理（这也是「共享页只放只读权重 + 信箱」的原因）。

**异步信号投到 agent 线程**：S 先把 `satp` 切回 manager 的根，写信号帧到 manager 的私有 altstack，再 `sret` 到 manager 的 handler；`rt_sigreturn` 时若仍在 agent 里则恢复 agent 的 `satp`。agent 的根没映射 altstack，所以这条路径天然安全。

#### 4.4.7 跨 agent 隔离与显式共享

**默认互不可达**：agent 1 的根里没有 agent 2 私有页的映射，访问即 `V=0` fault → S → 反射给 manager。**没有隐式通道**——要共享只有一个办法：内核把同一个 PA 显式映射进两棵根。

agent 拿不到别人的根，三条都是结构性的：`satp` 只有 S/M 能写；授权树与句柄表是内核内存、agent 的根不映射它；衰减规则保证子 agent 的能力不超过父 agent。

**与「共享根 + key」方案的两处差别**：

| | 共享根 + `AGK` | 独立根（本方案） |
|---|---|---|
| 两个 agent 能否互访 | 只要掩码都含该页的 key 就能；**共用同一个 key 的 agent 之间无法隔离** | 只有显式映射了同一 PA 才能 |
| 同一页给不同 agent 不同权限 | **做不到**——一页一条 PTE、一个 key，`W`/`NX` 对所有持有者相同 | **可以**——同一 PA 在两棵根里是两条独立 PTE |
| 越权探测 | agent 用 fault 码能探测出「这页存在但没授权」（要靠统一 fault 码堵） | 统一都是「访问被拒」，agent 的根里根本没有 |

**为此必须写死的三条**：

1. **物理页归属完全靠分配器**。页表里没有 owner 标签（我们明确不要），所以「同一个 PA 不会被映射进两棵根」是分配器的责任，不是硬件保证。分配器写错就是跨 agent 泄漏。
2. **信箱/控制块每个 agent 一份私有页**：manager 的根映射全部信箱页，每个 agent 的根里**只映射自己那一份**。否则共享信箱页（打 G）会让 agent 1 冒充 agent 2 给 manager 发消息——这是协议层的身份伪造，硬件挡不住。
3. **多 agent 并发**：不同 hart 上同时跑两个 agent，各有自己的根、ASID 和 ctx，互不干扰；manager 线程在第三个 hart 上用 manager 的根。上下文切换要保存/恢复的硬件状态只有 **`satp`**（ctx 在内核内存里，本来就跟着线程走），和普通线程的上下文同量级。

#### 4.4.8 为什么不需要任何特权级改动

**判据**：硬件必须新增特权级，当且仅当**被隔离的一方自己需要执行特权操作**（建自己的页表、装自己的 trap 入口、处理自己的异常），或者**没有双方都信任的第三方可以仲裁**。

虚拟化命中了这条：guest OS 本身是特权实体，要写 CR3、写 IDT/MSR、`IRET`、处理自己的缺页；而且没有双方都信任的第三方——guest 不信任 hypervisor，hypervisor 也不能让 guest 自己管自己。所以 x86 才有了 root/non-root。

| 判据 | agent |
|---|---|
| 两个互不信任的实体 | ✅ 编排器不可信、agent 不可信、agent 之间互不可信 |
| **两者都需要执行特权操作** | ❌ agent 一条都不需要：页表由 S 建、trap 入口照 U 的、异常由 S 反射、不需要被单独调度 |
| 没有可信第三方仲裁 | ❌ S 内核双方都信任，而且 S 本来就是可信基 |

**agent 的能力集 = U ∩ （根里映射的东西）**，没有任何一个维度超出了「U + 一棵根」能表达的范围。所以硬件不需要知道「现在是不是 agent」——S 比较 `satp` 就够了。

**什么时候才需要特权级（可证伪的判据）**：

1. agent 要有自己的特权机器（自管页表、自处理 fault、自调度子 agent）——那时它就是 guest OS，就是虚拟化；
2. S 也不可信（多租户）——S 不再是可信锚，硬件必须自己仲裁；
3. 免陷是硬需求（实测单次调用 < 10^4 拍）——需要硬件原子完成「存返回状态 + 换根」，这是**性能**逼出来的，不是能力逼出来的；
4. 要在不改根的前提下限制 agent 的指令集——那需要一个态位让译码期区分。

现在四条都不成立。**不做第四级、不做 U 子态位、不留升级路径**——留着只会让后来人以为这是过渡设计。

**代价要说清**：安全关键从「译码期硬件检查」搬到了「S 的几段代码必须写对」（反射路径、强制返回不信任 agent 的 SP、衰减检查、每棵根必须映射内核）。这是真实的代价转移，但它换来的是 ISA 不增加任何状态，而这几段代码本来无论如何都要写。

#### 4.4.9 硬件成本清单

| 项 | 成本 |
|---|---|
| 特权级 | **零改动**。M/S/U + 委托 + trap/CSR + `ecall`/`sret` + SBI 全部照 RISC-V |
| 新增 CSR | **0 个**。根就是 `satp`；返回 PC / SP / 入口 / 反射入口 / fault block / 句柄表 / 授权树 / 掩码表全部在**内核 per-thread ctx 与内核内存** |
| 新增指令 | **0 条**。进出都走 `ecall` |
| 新增 cause | **0 个** |
| 当前态位 | **0 位**。S 靠比较 `satp` 判定 |
| PTE | 基础模型不改（不需要 key 位）；G 位（bit3）与 D 位（bit6）已在 CPU 化清单里 |
| TLB | 条目 ASID 8 → **16 位**；不需要「命中后按当前态重判权限」——权限完全来自 agent 自己的根 |
| MMU 侧新增 | ASID 16 位、D=0 独立 fault 码（Linux 脏页追踪也需要）、G 位不变量与失效规则 |
| 内核软件 | `agent_spawn/map/unmap/destroy/enter/resume` 六个 syscall；授权树与衰减检查；掩码表；配额记账；反射路径（含 D=0 重试分支）；强制返回；resume 的 GPR/向量快照 |

**不需要**：第四套 CSR bank、独立 trap 入口、U 子态位、`agent_root` CSR、per-page owner 标签、PA 范围检查、用户态自管页表、TLB 权限按态重判、受保护 CSR 组、专用 gate 指令。

#### 4.4.10 软件面

- **生命周期**：见 §4.4.4。agent 是执行域不是调度实体；进入/退出用 `ecall`（`agent_enter` / agent 内 0 号 `ecall`）；并发用现有 `clone`/pthread；停止靠定时器 + 强制返回；恢复靠 resume。
- **信号**：agent 的 fault 不走信号（走 §4.4.6 的反射路径）；异步信号仍走信号机制，帧写在 manager 私有 altstack 上。
- **syscall 面**：6 个新号（`agent_spawn/map/unmap/destroy/enter/resume`）；U 的 syscall ABI 不变。
- **编译契约**：agent 代码是普通 U 代码，`r63 == 0`、栈对齐、调用约定都不变；**没有任何「agent 态下非法」的指令**。`ecall` 是合法的。
- **ABI/musl**：`agent_*` 六个系统调用 + spec 结构 + 反射入口约定（entry / fault block 布局）；`arch/rm` 信号常量；rmsim 原型。

#### 4.4.11 硬要求（不变量）

**A. 硬件必须保证（全部是现有 MMU / 特权规则，无新增）**

| # | 要求 | 不这样做会怎样 |
|---|---|---|
| H1 | `satp` 只有 S/M 可写，U 态写 → 非法指令（cause 2） | agent 改自己的根 → 提权 |
| H2 | 每棵根一个独立 ASID；同一 PA 映射进多棵根时 ASID 不复用 | 「比较 `satp`」这个判据失效，S 分不清在不在 agent 里 |
| H3 | 权限不通过时**不得 refill TLB** | agent 用越权访问反复冲刷共享 TLB → DoS |
| H4 | fault info 对 agent 侧不区分 `V=0` 与授权不匹配 | agent 用 fault 码探测 manager 的映射布局 |
| H5 | **D=0 有独立 fault 码**（与权限 fault 区分） | S 分不开「首次写」与「越权」，K9 无法实现 |

**B. 内核必须保证**

| # | 要求 | 不这样做会怎样 |
|---|---|---|
| K1 | S 判定「在 agent 里」= `satp ≠ ctx.manager_satp`；此状态下的 fault **一律不补映射**，直接反射 | 内核把 agent 的越权当普通缺页补上 → 提权 |
| K2 | 进出 / 强制返回一律用 ctx 里的 PC/SP，**不信任 agent 的 SP** | agent 把 SP 指到 manager 私有页，返回后以 U 身份写它 |
| K3 | **每棵 agent 根必须映射内核（U=0）** | agent 一 fault，S 的 trap 入口取指就二次故障，整机挂死 |
| K4 | `agent_spawn` 必须检查「子 ⊆ 父」四条衰减规则 | 子 agent 拿到比父更多的权限 → 授权树失效 |
| K5 | 级联收回：销毁一个节点时递归销毁整棵子树；涉及 G 页的映射按 VA 或全失效 | 收回编排器后，它派生的 agent 还在跑 |
| K6 | agent ID 单调递增、**永不复用** | 数天审计里「agent 7 干了 X」不再唯一指向一个实体，审计失去意义 |
| K7 | 配额超限立即杀；本地 timer（E1）是**硬前置**，不是可选 | 跑飞的 agent 无法回收，整个进程被拖死 |
| K8 | 异步信号投到 agent 线程时，S **先把 `satp` 切回 manager 的根**再写信号帧到 manager 私有 altstack | agent 改信号帧 → `rt_sigreturn` 提权 |
| K9 | **agent 的 D=0 首次写 fault 不得反射**：确认 PTE 的 V/W/U 已满足授权后，置 D、按 VA 失效该 ASID 的 TLB 项、`sret` 回原 PC 重试 | D 位软件置位后，agent 写自己私有页的第一笔就被当成越权杀死 |
| K10 | 分配器保证不同 agent 组的页不共享同一 PA（除非显式共享），并维护 **PA 引用计数**（别名需要） | 页表无 owner 标签，这是唯一防线；写错即跨 agent 泄漏 |
| K11 | G=1 只用于所有根中 VA→PA、权限、SZ 完全一致的页 | agent 命中一条它自己根里没有的映射 → 越权 |
| K12 | 对 fault 限流（恶意 agent 可高频 fault），建议首次越权即杀 | agent 消耗 manager / 内核时间片做 DoS |
| K13 | **归属校验**：`agent_spawn/map/unmap/destroy` 的 `handle` 必须是调用者自己或它的后代；`agent_map` 的 `pa` 必须在调用者自己根的已映射集合内。**掩码只管 syscall 号，不管 handle 范围** | agent 用 `agent_destroy` 销毁父节点或兄弟，或把祖先的私有页映射进自己的根 → 授权树失效、跨 agent 泄漏 |

**C. manager / 编排器侧软件约定（写进 ABI 说明）**

| # | 要求 | 不这样做会怎样 |
|---|---|---|
| S1 | 进门（`agent_enter`）前清敏感寄存器（`sret` 不清 GPR，agent 继承全部） | agent 读到 manager 的指针/密钥 |
| S2 | 不得假设 agent 保留任何寄存器（agent 返回时可污染全部） | manager 拿到被篡改的 callee-saved 值 |
| S3 | fault handler 栈与 fault block 都在 manager 私有页 | handler 的返回地址/帧被 agent 可写 → 提权 |
| S4 | 共享可写页一律视为 agent 可写，manager 的可信元数据不得放入 | agent 改元数据 → manager 分配器被操控 |
| S5 | agent 栈独占至少一个 1GB 区域号；私有区按 §4.5 的几何摆放（4 层 `6+6+7+7`，每 agent 3 KB）；私有区域号按 `VA[35:30]` 错开 | 与其他映射挤在一个区域 / 页表膨胀 / TLB 同组抖动 |
| S6 | 信箱每个 agent 一份私有页，不共享 | agent 冒充另一个 agent 发消息 |
| S7 | 强制返回 / abort **不保证原子性**：共享页上的可写结构可能半更新 | manager 读到半更新的结构 |
| S8 | 编排器给子 agent 的 spec 必须比自己小——S 会检查，但越权意图本身是异常信号，应记入审计 | 编排器被注入后反复试探提权而无人察觉 |

**D. 明确不做（写进「非目标」，避免以后被当成缺项）**

- 不做真第四级、不做 U 子态位、不做 `agent_root` CSR、不做专用 gate 指令，**且不留升级路径**。
- 不做 per-page owner 标签、不做 PA 范围检查、不做用户态自管页表。
- 基础模型不做 key/掩码机制（`AGK` 降为组根内部的细化层，见 §4.7）。
- 侧信道（共享 LLC、内存控制器、3D DRAM bank 与时序）不在范围内。
- S 也不可信的多租户场景不在范围内（那需要硬件可信根与内存加密，属另一条路线）。

### 4.5 独立根的页表几何与 TLB 代价

**核心结论：可变页 MMU 让「独立根」很便宜**——「一个区域号最多一页 + 任意 2^k 页大小」把 TLB 压到几条项、页表压到几 KB。但几何必须按规范 I4 分两种情况算：**页小于 1 GB 时沿路径 `Σm` 必须等于 26**（叶子正好覆盖 1 个区域），页不小于 1 GB 时 `Σm ≤ 26`（叶子可以放在高层）。这两种情况的成本差一个量级，不能混。

**页表成本**：

| 私有页大小 | 几何 | 每 agent 页表 | 区域号对齐 | agent 上限 | walk |
|---|---|---|---|---|---|
| **< 1 GB**（4 KB 栈 / 4 MB 工作区 / 8 MB 代码） | 4 层 `6+6+7+7` | **3 KB**（512 B + 512 B + 1 KB + 1 KB） | 1 GB（I1 天然满足） | 不受对齐限制 | 4 拍 |
| < 1 GB | 3 层 `6+7+13` | 66 KB | 1 GB | 同上 | 3 拍 |
| < 1 GB | 2 层 `13+13` | 128 KB | 1 GB | 同上 | 2 拍 |
| **≥ 1 GB**（整块权重 / 大工作区） | 根 `m_root=10`，叶子直接在根表 | **8 KB** | 64 TB | ~1024 | **1 拍** |

- **小页走 4 层 `6+6+7+7`**：`Σm = 26` 是硬约束（I4），所以不能用「`m=6` 两层」那种省法——`Σm=12` 的叶子覆盖 2^14 个区域，只能表达 ≥ 1 GB 的页。最小内存配置是 4 层，每张表都极小（512 B / 512 B / 1 KB / 1 KB）；agent 的几个私有区聚在同一个 128 区域块（128 GB）内时共用这一套表 → **每 agent 3 KB**。1000 个 agent ≈ 3 MB，全部常驻 L2，热点 agent 的表在 L1；4 拍 walk 全部 cache 命中，**每次 miss 约 20 拍**。
- **大页走根表叶子**：`m_root=10` 时根项覆盖 2^16 个区域（64 TB），1 GB 叶子直接放根表，**walk 只有 1 拍**；代价是区域号要 64 TB 对齐，只有 1024 个对齐位置，所以这条路只适合「agent 私有区本身就是整块 1 GB」的场景，且 agent 数 ≤ 1024。
- **不要为了省页表把 4 KB 栈映射成 1 GB 页**：1 GB 页要 1 GB 连续物理内存，而栈只用几 KB，纯浪费。栈和小工作区就用小页 + 4 层几何。

**TLB 成本**（与私有工作集的**项数**成正比，与层数无关）：

| 页面 | 进入 agent 后是否 miss |
|---|---|
| 共享页（权重、代码、信箱）打 G | **0 miss**——G 不带 ASID 标签，跨根复用 |
| agent 私有页 | 首次碰要 miss，每项一次 walk |

大页下 agent 的私有工作集是 3–6 项（栈 1、代码 1–2、工作区 1–3），所以**进入 agent 后的 refill ≈ 60–120 拍**（4 层几何，每 miss 约 20 拍）。进出各一次 trap（`agent_enter` 校验句柄 + 写 ctx + 写 `satp` + `sret`；返回时 S 读 ctx + 写回 `satp` + `sret`）往返约 300–500 拍，**外加同样的 refill**。**总开销由 refill 与 trap 共同主导**——换成免陷硬件只省 200–350 拍，按设计假设（每次调用 ≥ 10^5 拍）不到 0.5%，不值得为它引入一组受保护 CSR、两条新指令和一个状态位（§4.4.3）。

**「manager 预热」不构成共享根的优势**：manager 在 gate 前写 agent 的输入区，共享根下这些 TLB 项对 agent 是热的；但只要该页在两棵根里映射完全一致，独立根直接给它打 G，效果相同；权限不同（manager 写、agent 只读）就开两个 VA 别名（agent 用只读别名的 G 页，manager 用可写别名的非 G 页）。**别名在规范里是允许的**——I2「一个区域号只对应一个页表项」只约束 VA 侧，不禁止同一个 PA 出现在两个不同 VA 的项里；代价是分配器必须维护 **PA 引用计数**（页表没有 owner 标签），否则释放一个别名会连带释放另一个还在用的物理页。

**共享根方案唯一真正赢的场景**：agent 的私有工作集是**几百个 4 KB 小页**、且 manager 预热过。这时独立根每次 gate 要付几百次 miss。**对策不是换方案，而是改内存布局**——可变页 MMU 的全部意义就是让「一个区域号 = 一条 TLB 项」，agent 私有区没理由用 4 KB 页。

**TLB set 索引是真正的约束**：TLB 索引用区域号低 6 位 `VA[35:30]`，64 组 × 16 路（规范 §12 默认步长 1 GB）。如果所有 agent 用同一套 VA 布局，它们的同类私有项（栈、代码、工作区）会**全部落进同一组**，16 路住满就开始抖。ASID 解决不了这个——ASID 只管「能不能共存」，不管「落在哪一组」。所以**不管选哪种方案，私有区域的区域号都必须按 set 索引错开分配**。

**G 位从「可选」升为「必选」**：独立根下共享权重跨根复用 TLB 完全依赖它。不做 G，共享权重每个 ASID 各存一条——100 个 agent × 5 项 = 500 项（有 G 时是 1 + 400 = 401 项），进入 agent 后 refill 从 3–6 项涨到 6–10 项。所以 G 位不是可选项，是独立根方案的性能前提。

**设计约束（写进分配器要求）**：

> agent 私有区用大页组织（一个区域号一条 TLB 项）；小页走 4 层 `6+6+7+7` 几何（每 agent 3 KB），整块 1 GB 私有区才走 `m_root=10` 根表叶子（8 KB、walk 1 拍、上限 1024 agent）。私有区域号按 TLB set 索引（`VA[35:30]`）错开。共享页一律打 G；权限不同的共享页用 VA 别名 + G，分配器维护 PA 引用计数。

**其他与 1GB VPN 相关的代价**（不变）：

1. **VA 密度**：4KB 页独占一个 1GB 区域号，区域号只有 2^26 ≈ 6700 万个，全 4KB 映射的地址空间不超过 256 GB。大块为主的负载不在乎。
2. **分配器必须按 1GB 区域对齐**小页，普通数据与 agent 数据不能共享同一区域。
3. **TLB 组别名坑**：若大块按 **64GB 步长**摆放（区域号 ≡ 同一值 mod 64），会全部撞进同一组，只剩 16 条可用。
4. ~~「1GB 步长 TLB 下同一区域只缓存 16 个 4KB 页」~~ —— **旧模型残留，已删**：一个区域号最多一页，不存在这种情况。

**不适用的场景**：大量 4KB 随机小对象的 agent（VA 密度与区域对齐都不划算）；agent 之间完全无共享、或生命周期极短、或数量极少（≤2）时，用进程更简单。

### 4.6 自我审计：v0.12 → v0.17 改了什么

| # | 之前的说法 | 错在哪 / 现在的说法 |
|---|---|---|
| 1 | 「agent 不是特权级，是正交的域」 | **方向对，v0.17 的理由错**。v0.17 说「错，Ag 是低于 U 的执行态」——v0.19 把 Ag 删了。正确说法：agent 就是 U，特殊在「同一个线程里并存两个信任级别，靠 `satp` 指向哪棵根区分」（§4.4.1）。 |
| 2 | 「manager 与 agent 同在 U，同级如何区分」 | 当时的顾虑成立，但结论错了：区分**不需要新态**。S 比较 `satp` 与 ctx 里存的 manager 根即可——agent 写不了 `satp`、manager 根存在内核内存，判据伪造不了（§4.4.1）。 |
| 3 | 「把 agent 做成特权级会出事」（5 条） | 错/夸大。方向没问题；无第四套 CSR bank/trap 入口；U 的 ecall ABI 不变；编译契约不变。真实成本见 §4.4.8。 |
| 4 | 「fault trap 到 manager 或内核」 | 错。trap 只能进更高特权 S/M。但 v0.17 也修正了「内核用信号报 manager」——改走轻量反射路径（§4.4.6）。 |
| 5 | 「agent 生命周期 syscall（create/enter/exit/wait/kill…）」 | 部分对。v0.16 说「无内核对象」是错的：独立根需要内核建根，所以有 `agent_create/map/unmap/destroy` 四个慢路径 syscall；但 agent 仍不是调度实体，没有内核栈与独立上下文。 |
| 6 | 「manager 在用户态直接建/改映射，普通 store 即可」 | 降为历史方案。根由内核建，manager 只能申请。 |
| 7 | 「单 AG 位可隔离多 agent」 | 错。单 bit 只能分 user/agent。多 agent 隔离靠**独立根**，不靠 key 组。 |
| 8 | 「每 agent 独立根直接复用 ROOT/ASID」 | 错。切根要 gate；且独立根**不需要** PA 范围检查（agent 写不了根）。 |
| 9 | 「短命 agent 用进程/容器就够」 | 自相矛盾。v0.17 拆成两个维度：生命周期决定建立成本，调用频率决定 gate 值不值（§4.1）。 |
| 10 | 「据调研没有完全命中的公开工作」 | 只是初步检索，非正式查新。 |
| 11 | SpaceJMP 记为 2019；HFI/SpaceJMP 出处待核 | **SpaceJMP 是 ASPLOS 2016**（El Hajj 等，pp. 353–368）。补 LightZone（ASPLOS 2024）、MicroGuards（arXiv 2306.14202）。专利号与 2026 预印本仍待核。 |
| 12 | 「1GB 步长 TLB 下同一区域只缓存 16 个 4KB 页」 | **旧地址模型残留**。一个区域号最多一页，不存在这种情况；真实代价是 VA 密度与区域对齐（§4.5）。 |
| 13 | 「换根只换根/PC、不换 GPR」 | 与「agent 跑自己的栈」冲突。S 必须保存并切换 SP，返回时恢复；保存位置在内核 ctx，agent 不可达（§4.4.3）。 |
| 14 | 「`ecall` from A 需新 cause；v1 建议禁止或报给 manager」 | 两轮都错。v0.17 禁掉 `ecall`，v0.19 改成**查掩码**：号 0 = 退出 agent，掩码内直接执行，掩码外反射。**禁掉 `ecall` 才是人类在环的来源**——agent 的 I/O 只能由 LLM 编排器代做（§4.4.5）。 |
| 15 | 「TLB 标识可复用 ASID（把 agent 编进 ASID）」 | v0.16 判为「与共享根冲突」。v0.17 反过来：**独立根下每个 agent 一个 ASID 正是设计**（16 位），共享页靠 G 位。 |
| 16 | 「A 态编码：真第四级 vs 子态位，待定」 | **两个都不要**。硬件不需要知道「现在是不是 agent」——S 比较 `satp` 与 ctx 里存的 manager 根就够（§4.4.1、§4.4.8）。 |
| 17 | v0.16：基础模型 = 共享根 + 4 位 `AGK` + 掩码 | **改为独立根 + gate + 句柄**（v0.17）。理由：独立根把三条安全性质从约定变成结构（agent 改不了自己的根、看不到 manager 私有页、不需要 TLB 按当前态重判权限），对 MMU 规范只改 ASID 宽度；`AGK` 降为组根内部的细化层（§4.7）。 |
| 18 | v0.16：「TLB 命中必须与当前态联合判定」（安全关键） | **基础模型不再需要**。权限完全来自 agent 自己的根，命中判定就是普通页表检查。只有启用组根 + `AGK` 细化层时才需要（§4.7）。 |
| 19 | 讨论中提出「权限 fault 直接陷 U，不进 S」 | **撤回**。破坏 trap 模型统一性、失去内核兜底与限流。改为「进 S + 轻量反射」（§4.4.6）。 |
| 20 | 讨论中提出「独立根太重，TLB 每次都要重新取」 | 量化后不成立：每 agent 页表 3 KB（4 层 `6+6+7+7`，`Σm=26` 是 I4 硬约束），进入 agent 后 refill 3–6 项 ≈ 60–120 拍；共享页打 G 后 0 miss；真正的约束是 TLB set 索引，不是 ASID（§4.5）。 |
| 21 | v0.16：§2.6「常驻 agent 切换开销不重要」与 §4 的进出受限态开销 | 表面矛盾，实为**两个「切换」被混用**：§2.6 说的是隔离的建立/撤销（低频，可以做重），§4 说的是每次调用进出受限态（高频，要便宜）。前提对，结论（所以进程/容器够用）不对（§4.1）。 |
| 22 | v0.17 初稿把页表几何算成「`m=6` 两层、每 agent 1–1.5 KB、16 TB 对齐」 | 错在漏了规范 I4「页小于 1 GB 时 `Σm` 必须 = 26」：`Σm=12` 的叶子覆盖 2^14 个区域，只能表达 ≥ 1 GB 的页。改为按页大小分两种情况——小页 4 层 `6+6+7+7`（3 KB、4 拍），大页 `m_root=10` 根表叶子（8 KB、1 拍、64 TB 对齐、上限 1024 agent）（§4.5）。 |
| 23 | v0.17：「进出 agent 要有专用 `agent_call` / `agent_ret` 指令」 | **不需要**。专用指令要在硬件里原子完成「存返回 PC / 存 SP / 切 SP / 切根」，这四个值就必须放在 agent 写不到的地方 → 一整组受保护 CSR（`agent_ret_pc` 带 valid 位、`agent_saved_sp`、`agent_entry_sp`）+ 译码期合法性检查。改走 `ecall` 后这些全部消失：**8 个 CSR → 0 个，2 条指令 → 0 条**，保护来自页表而不是新的硬件规则。代价是往返 300–500 拍（vs 专用指令 140 拍），占设计假设下 0.3–0.5%；真要加回来是纯优化，状态机不改（§4.4.3）。 |
| 24 | v0.18：保留 `AG` 态位 + `previous-agent` 位 + `agent_root` CSR（1 个 CSR + 2 个状态位） | **全部删除**。这三个东西是为「硬件自己挑根」即免陷进门服务的；进门也陷 S 之后，S 本来就有能力写 `satp`，硬件那个选择器没有存在理由。**硬件成本归零**（§4.4.1、§4.4.9）。 |
| 25 | v0.18：「agent 一条 syscall 都没有，I/O 由 manager 代做」 | **错，而且这是人类在环的来源**。agent 的 I/O 只能写信箱 → `ecall` 回 manager → LLM 编排器代做，而 LLM 可能停下来问人、可能判断错。改为 **syscall 掩码**：号 0 = 退出，掩码内直接执行，掩码外反射（§4.4.5）。 |
| 26 | v0.18：「agent 的权限是一把尺子（比 U 低一档）」 | **错**。LLM 编排器会派生子 agent，权限是**一棵树**：父派生子的 spec 必须 ⊆ 父的能力（PA 集合、掩码、配额），销毁节点级联销毁子树。尺子表达不了派生与收回（§4.4.4）。 |
| 27 | v0.18：「v1 不保存 GPR，反射即 abort」 | **在数天无人值守场景下不成立**。一次越权丢掉三天状态不可接受。resume 升为 v1 主路径、abort 降为兜底——S 在反射前把 trap 帧里的 64 个 GPR 与向量状态存进 ctx，零新硬件（§4.4.6）。 |
| 28 | 「agent 隔离需要 per-agent 硬件带宽计数器」 | **不需要**。现有 PMU 在 agent 进出边界采样 + overflow 中断就够；配额本来就是累计量。只有实测发现边界采样粒度太粗时才加，那是**计量精度**问题不是隔离问题（§4.4.5）。 |
| 29 | v0.19：agent 有 syscall 掩码之后，`agent_destroy` / `agent_map` 只需查掩码即可 | **漏了归属校验**。掩码只管「能不能调这一号」，不管「能对哪个 handle 操作」——agent 用 `agent_destroy(父节点)` 就能把整条授权链拆掉。必须加 K13：`handle` 只能是调用者自己或后代，`pa` 只能在调用者自己根的已映射集合内（§4.4.4、§4.4.5）。 |
| 30 | v0.19：进入深度限 1 是因为「ctx 只有一套」 | **理由过期**。「ctx 只有一套」是 v0.18 的硬件约束（`agent_ret_pc` / `agent_saved_sp` / `agent_root` 都是单槽寄存器），这三个寄存器 v0.19 已删。S 把 PC/SP/`satp` 存内核内存，ctx 做成栈即可任意深，与嵌套 trap 同理，ISA 零改动。v1 仍限 1，但理由是**语义**（abort / 反射退到哪一层要先定义），不是硬件。另需补记：「每层一个线程」时反射与强制返回回到顶层 manager，不经过中间层 agent（§4.4.3、§4.4.4、§4.4.9）。 |

### 4.7 开放项与可选细化层

**可选细化层：组根 + `AGK` + 掩码**

当「部分 agent 共享且共享面大」时，把共享的那几个 agent 放进同一棵根（组根），组内再用 key 细分权限：

| 项 | 做法 |
|---|---|
| `AGK` | PTE `62:59` 4 位 key（与 x86 protection key 同位），`AGK=0` 约定为公共组 |
| `agent_mask` | 独立 CSR，16 位，**只有 S 写**，manager 段与 agent 段都只读 |
| 访存判定 | manager 段 `V=1 && U=1`（忽略 `AGK`）；agent 段 `V=1 && U=1 && AGK ∈ agent_mask` |
| 代价 | **TLB 命中必须按当前态重判权限**（条目存原始权限位，STATE 8 → 10~12 位）；改掩码要失效该 ASID 的 TLB 项；key 组上限 16（扩到 6 位 key + 64 位掩码是天花板） |
| 收益 | 一页一个 key、掩码区分，任意共享模式只需一条 TLB 项；省掉组内多棵根 |

**这一层不是基础模型**：只有出现大面积「部分 agent 共享」且共享页数量大到 TLB 吃紧时才开。开了就要接受「TLB 按态重判」这条新的提权路径。

**本轮拍板（v0.17 定案）**：

1. **agent 调用粒度**：按「一次推理调用 agent ≥ 10 次、每次调用 ≥ 10^5 拍」作为设计假设，`ecall` 往返 + refill 共 400–600 拍，占比 < 0.6%。这个数字是**假设不是实测**，包 5 在 rmsim 上跑通后回填；若实测显示单次调用 < 10^4 拍（占比升到 4–6%），应先加大调用粒度（一次 `agent_enter` 多做点事），再考虑免陷硬件——**那时加硬件是纯优化，状态机一个字不改**。
2. **反射入口多层**：v1 **不做**，深度 1，与 `agent_enter` 嵌套深度 1 一致。**理由不是硬件**——要支持只需在 ctx 里放一个栈（内核内存，ISA 零改动），和嵌套 trap 同理；v0.18 的「ctx 只有一套」随 `agent_ret_pc` / `agent_saved_sp` / `agent_root` 一起删掉了。v1 不做的理由是**语义**：多层要先定义 fault 退到哪一层（直接父 agent 还是顶层 manager），以及 manager 的 fault handler 里再调 `agent_enter` 时如何区分「这是第几层」。
3. **「agent 私有但 manager 不可见」的页**：v1 **不做**。这要给 manager 加限制，与「manager 是派生的父节点、权限比子大」矛盾。
4. **agent 探测自己根内的映射布局**：**可接受**。agent 只能探测自己根里映射了什么——那本来就是授权给它的；探测不到别人的布局，因为 fault info 对 agent 侧统一报「访问被拒」（H4）。不构成信息泄漏。
5. **resume**：**v1 主路径**（不是 v2）。数天无人值守下 abort 不可用——一次越权丢三天状态。S 在反射前把 trap 帧里的 64 个 GPR（含 r63）与向量状态存进 ctx，`agent_resume` 时装回、`sret`。零新硬件，代价是向量状态快照（只在 fault 时付）。
6. **正式查新与专利核验**：立项时做，不阻塞设计定型。§4.3 的差异点已降级为「初步检索、非查新结论」，不会过度主张；待核的专利号（EP3504629A1、JP7327744B2）与 2026 Zenodo 两篇预印本已在文中标注待核。
7. **agent 目标数量**：按**几千**设计。16 位 ASID（65536）留足余量，页表侧不构成瓶颈（每 agent 3 KB，几千个 agent 十几 MB）。**agent 上限由 ASID 决定，不由页表几何决定**。
8. **VA 别名**：**允许**。规范 I2「一个区域号只对应一个页表项」只约束 VA 侧，不禁止同一个 PA 出现在两个不同 VA 的项里；权限不同的共享页就用别名 + G。代价是分配器必须维护 **PA 引用计数**（页表没有 owner 标签）。
9. **fault block**：**每线程一份**，固定 64 B 布局：`va`(8 B) / `cause`(4 B) / `access`(4 B) / `handle`(4 B) / `reserved`(4 B) / `agent 的 satp`(8 B) / `reserved`(32 B)。S 以 8 B 原子写逐字段写入，全部写完再 `sret`——`sret` 本身是同步点，manager 看到 block 时内容已完整。并发上不构成问题：不同线程写各自的 block，同一线程不会并发 fault。
10. **授权树深度上限**：v1 建议 8–16（配置项），防止无限派生。衰减规则四条见 §4.4.4。**与进入深度是两件事**：进入深度 v1 限为 1，但这是**内核策略不是硬件约束**——ctx 做成栈即可任意深，ISA 零改动（§4.4.3）。树深靠「每层一个线程」实现，此时反射与强制返回回到顶层 manager、不经过中间层。v1 若不做多线程深层树，就把树深也限到 1，等于只有一层派生。**v2 备选**：ctx 栈 + 深度计数器（内核内存，agent 不可写），换来实现树形监督——中间层 agent 能收到子 agent 的 fault；届时 K1 的判据从「比较 `satp`」改为「读深度计数器」，因为 `satp` 比较只对单层有意义。
11. **per-agent 硬件计数器**：v1 **不做**，用现有 PMU 在进出边界采样 + overflow 中断。若实测发现「一个 agent 连跑数小时、边界采样粒度太粗」，再加 per-agent 计数器——那是**计量精度**问题，不是隔离问题。

## 5. 特性清单（按编号挑）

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
| A6 | 能力/配置探测 | mconfigid 或 misa 风格位图：是否有 S/U/H/PMP/MMU/PMU/调试/agent 扩展；给内核/驱动/DT 探测；也用于「实现裁剪」 | RISC-V misa + 自定义 | S | P2 |
| A7 | 预留特权编码（H、Debug、安全世界） | 在 CSR 编号、cause/中断号、SYS 操作号、编码空间里留位；v1 不实现，文档写清楚 | RISC-V H/D、ARM EL2/EL3、POWER UV | S | P3（只预留） |

### B. Trap / 异常模型

| ID | 特性 | 要点 | 参考 | 工作量 | 建议 |
|---|---|---|---|---|---|
| B1 | 同步异常 cause 编码 | 照 RISC-V：0 取指地址未对齐、1 取指访问故障、2 非法指令、3 断点、4 load 未对齐、5 load 访问故障、6 store/AMO 未对齐、7 store/AMO 访问故障、8/9/11 ecall(U/S/M)、12/13/15 取指/load/store 页故障；48+ 留自定义 | RISC-V | S | P0 |
| B2 | 中断 cause 编码 | 最高位=1 表示中断（或独立 CSR）；低位照 RISC-V：1 S 软件、3 M 软件、5 S 定时、7 M 定时、9 S 外部、11 M 外部、13 计数溢出；其余保留 | RISC-V | S | P0（编号先定） |
| B3 | 陷阱入口 CSR：mtvec/stvec | BASE 4 字节对齐（RM 指令 32 位定长）+ MODE：0 direct、1 vectored；委托后走 stvec；写 mtvec/stvec 的权限 | RISC-V | S | P0 |
| B4 | 陷阱保存 CSR | mepc/sepc、mcause/scause、mtval/stval、mscratch/sscratch；硬件只写 PC 与 CSR（不写任何 GPR）；tval 内容：非法指令=指令字、访存/页 fault=VA、ecall=0、断点=PC/0 约定 | RISC-V | M | P0 |
| B5 | 返回指令 mret/sret | 恢复特权（MPP/SPP）、中断使能（MPIE/SPIE）与 PC（mepc/sepc）；权限：mret 仅 M，sret 仅 S；不修改 GPR；与 trap 入口成对约定 | RISC-V、旧 XJ64 草案 | M | P0 |
| B6 | 基本同步异常 | 非法指令、ebreak、ecall、取指未对齐、未对齐 load/store；默认行为与优先级；未分配编码/越权 CSR 都落到非法指令 | RISC-V、ARM | S | P0 |
| B7 | 访问故障与页故障 | 取指/load/store 访问故障（1/5/7）与页故障（12/13/15）；可变页 F1–F9 细分（V=0、m 非法、Σm 越界、层数超限、页大小超覆盖、PPN 未对齐、表未对齐、权限、跨页/页外 F9）→ cause + tval（+ 可选细分 CSR）；walk 自身访存故障 | RISC-V + 可变页规范 §6 | M | P1 |
| B8 | 异常/中断委托 medeleg/mideleg | S 可处理 U 的异常/中断；委托后 cause、特权、tval 规则；S 不能再委托；M 保留拦截权 | RISC-V | M | P1 |
| B9 | 异常/中断优先级与嵌套 | 同步异常优先；中断间优先级；进入 trap 清当前级中断使能；S 中断在 M 的抢占策略；异常优先级表 | RISC-V、ARM | S | P1 |
| B10 | 陷阱入口与 r63 / 上下文（**RM 特有**） | RM 无硬件零寄存器：入口不得假设用户 r63=0 也不得破坏它——先保存全部 GPR（含 r63），再 `lu12i r63, 0` 进入编译内核代码；返回前恢复用户 r63；用 mscratch/sscratch 换 sp；与 ucontext/signal 帧（64 GPR + PC）一致 | RM ABI §2、§5 | M | P0 |
| B11 | ecall 语义 | U→S cause 8（syscall）；S→M cause 9（SBI）；M→M cause 11；ecall 本身不改 GPR；保持 ABI 契约「syscall 只改写 r21，其余（含 r63）与进入时相同」 | RISC-V、ABI §4 | S | P0 |
| B12 | 双陷阱/嵌套保护 | 每级 double-trap 标记；二次 trap → 紧急入口/停机；防入口故障/栈溢出死循环 | RISC-V Smdbltrp/Ssdbltrp | M | P2 |
| B13 | NMI / 严重错误 | 看门狗、ECC、总线致命错误；不可屏蔽（或最高优先）；可选 | ARM SError、RISC-V NMI | M | P2 |
| B14 | WFI 语义 | S/M 可执行；U 执行 → 非法指令（或 NOP，二选一并文档化）；唤醒条件：任意使能中断挂起；与 TW 位 | RISC-V WFI | S | P1 |
| B15 | fence / fence.i 特权语义 | 已存在；U 可执行 fence.i 或按实现限制；与 TLB/取指屏障的关系 | RISC-V Zifencei | S | P1 |

### C. 物理内存保护与 M 模式约束（无 MMU 也能用）

| ID | 特性 | 要点 | 参考 | 工作量 | 建议 |
|---|---|---|---|---|---|
| C1 | PMP 风格物理内存保护 | N=16 或 64（可配）；OFF/TOR/NA4/NAPOT；R/W/X；L 锁（锁后 M 也受限）；M 默认绕过；违规 → 访问故障（1/5/7）或独立 cause；S/U 检查 | RISC-V PMP | L | P1（MCU/二级 profile 则 P0） |
| C2 | 默认策略 | 未命中任何 PMP 区的 S/U 访问拒绝（默认拒绝）；M 模式默认放行仅 L 条目约束；取指也查 PMP | RISC-V | S | P1 |
| C3 | M 模式访问用户/监管内存：MPRV/MPP | M 固件/内核代替 S/U 执行 load/store；受 PMP 检查；由 mstatus.MPRV + MPP 控制 | RISC-V | S | P1 |
| C4 | PMA / 内存属性（可选） | Device vs Normal、可缓存性；MMIO 不可取指/不可投机；简单实现可按地址段静态属性 | x86 PAT/MTRR、RISC-V PMA | M | P2 |
| C5 | 缓存维护（可选） | fence.i 已有；dcache clean/flush/invalidate；DMA 一致性假设 | RISC-V Zicbom 类 | M | P2 |

### D. MMU（可变页规范落地 + CPU 适配）

| ID | 特性 | 要点 | 参考 | 工作量 | 建议 |
|---|---|---|---|---|---|
| D0 | 路线决策（§3.2） | **已定：①原样（VPN 1GB 不变）+ CPU 侧增强**；②违反硬约束；③双模式过度设计；④暂不做是临时态 | 本文 §3.2 | — | P0（已定） |
| D1 | 根寄存器（satp 风格） | 字段：MODE + PPN（40 位，PA[51:12]）+ m_root + ASID + V；S 可写、M 可读写；切根顺序（写 PA/m_root → 屏障 → 全失效 → 置 V → 屏障）；V=0 任何访问 fault；与 TVM | 可变页规范 §8、RISC-V satp | M | P0 |
| D2 | 翻译使能与特权 | M 裸机（MPRV 时按 MPP 访问）；S 可裸/可译；U 必须翻译；S 写 satp 权限；取指/load/store 均受翻译 | RISC-V、ARM | S | P0 |
| D3 | PTE 格式与权限 | V/W/U/A/NX + L + SZ + PPN（x86 同位）；保留位检查；**加 D 位（bit6，与 x86 D 同位）**；**G 位（bit3，全局页；v1 必选，agent 共享页跨根复用 TLB 的前提）+ G 位不变量（G=1 只用于所有根中 VA→PA、权限、SZ 完全一致的页，§4.4.2）+ 失效规则（按 ASID 失效对 G 页无效，G 页只能按 VA 或全失效清除）**；`62:59` 留给可选 `AGK` 细化层（§4.7）；U=0 仅 S/M；读=映射即可读；NX=不可取指；W=写 | 可变页规范 §4、x86 PTE | M | P0 |
| D4 | walk 引擎与 fault 映射 | 按规范 §5 的可变 m walk；层数/Σm/SZ 合法性检查；F1–F9 → cause/tval（可选细分 CSR）；页表读取本身访问故障；跨页访问 F9 与未对齐规则 | 可变页规范 §5/§6 | L | P0/P1 |
| D5 | 上下文 / ASID / 内核映射 | **ASID 8→16 位**（§12 允许 4–16；**agent 独立根下 8 位是硬瓶颈**——超过 256 个 agent 要回收、回收要刷 TLB）；ASID 分配与失效；G 全局页 + G 位不变量；单根 vs 双根；agent 复用同一个 `satp`，句柄表与授权树在内核内存；进程切换与 ASID 复用安全 | RISC-V ASID、ARM TTBR/ASID | M | P1 |
| D6 | TLB 维护指令 | 四类：单页（ASID+VA）、范围（ASID+VA 区间）、上下文（ASID）、全失效；操作数/编码（SYSTEM SYS 或 class 7）；特权：S/M 可执行、U 越权 trap；语义：完成后新查询不命中旧项（规范 §9.3）；**按 ASID（上下文）失效不影响 G 页——G 页只能按 VA 或全失效清除**（§4.4.2）；多核 shootdown 靠 IPI（G4） | 可变页规范 §9.3、RISC-V sfence.vma | M | P1 |
| D7 | 页表修改 / 并发 / 原子性 | 8B 项原子写；无 8B 原子写时先写非 V 字段最后置 V；写后屏障；失效后可见性；软件不变量 I1–I9；页表行与数据同缓存时的可见性 | 可变页规范 §9/§10 | S | P1 |
| D8 | A / D 位策略 | A：硬件置位 vs 永不更新；D：硬件写置位 vs 软件写保护（W=0 + fault）；超页 A/D 回写需校验 PPN；Linux 回收/写回需要 D | 规范 §4.5、x86 A/D、RISC-V Svadu | M | P1 |
| D9 | 页表分配器与映射规则（软件） | 页大小/对齐/整页生命周期；超页选择（512MB/8MB 等不在档位的大块）；根表 m 选择与 Σm 分解；内核 direct map/MMIO 布局；mmap/栈/堆地址策略；**小页按 1GB 区域对齐；大块避免 64GB 步长摆放** | 可变页规范 §10、页表方案简介 | S | P1 |
| D10 | TLB 微架构（实现层） | 组相联/组数/相联度/索引步长（**架构只定语义，不定 64×16/1GB 步长**）；大页按组复制或分离大页 TLB；ASID tag；与失效指令的配合；rmsim 可先做软件遍历的小 TLB | 规范 §A、RISC-V/ARM TLB | M | P2 |
| D11 | 硬件 walk vs 软件 walk | rmsim/spike-rm 先用软件 walk 验证规范与页表；RTL 再决定硬件 walk（推荐）；两者行为一致（fault 优先级、A/D） | RISC-V 硬件 walk、MIPS 软件 refill 对比 | M | P1（实现） |
| D12 | 内存属性 / MMIO | MMIO 映射（V/W/NX、uncached、不可投机/不可取指）；PTE 中 x86 PWT/PCD/PAT 位在规范里被占用 → 用 PMA 或另定位；DMA 缓冲属性 | x86 PAT、RISC-V PMA/Svpbmt | M | P2 |
| D13 | 两阶段翻译 / H 扩展 | hgatp 风格 stage2 + VS/VU；hedeleg/hideleg、vstvec/vsatp、两阶段 fault 区分；v1 只预留 | RISC-V H、ARM EL2 | XL | P3 |
| D14 | IOMMU / 设备上下文 | 设备页表、PASID/上下文标识、ATS；SoC 系统级，不在核内；加速器协同时重要 | ARM SMMU、Intel VT-d、AMD-Vi | XL | P3 |

### E. 中断、定时器与平台设备

| ID | 特性 | 要点 | 参考 | 工作量 | 建议 |
|---|---|---|---|---|---|
| E1 | 本地 timer + 软件 IPI | 每 hart 的 64 位 mtime/mtimecmp + msip；CLINT 风格内存映射或 CSR；mtime 频率/位宽约定；与 rdtime 一致 | RISC-V CLINT | M | P1 |
| E2 | 外部中断控制器 | PLIC 风格：源号、优先级、使能、claim/complete、target hart；或 APLIC direct 模式；IRQ 号/路由表/设备树绑定 | RISC-V PLIC/APLIC | L | P1 |
| E3 | 中断 CSR 与委托 | mie/mip、sie/sip、mideleg；MIE/SIE 层级；挂起位语义；中断进入/退出流程；与 trap 委托配合 | RISC-V | M | P1 |
| E4 | 中断入口 / 向量 | cause 高位；mtvec/stvec vectored 模式；direct + 软件分派（Linux 风格） | RISC-V | S | P1 |
| E5 | S 模式定时器（Sstc 风格） | stimecmp：S 直接设定时器不陷 M；或只走 SBI 代理 | RISC-V Sstc | M | P2 |
| E6 | AIA 风格扩展 | APLIC + IMSIC、虚拟中断；对 Linux 可选 | RISC-V AIA | L | P3 |
| E7 | 中断亲和 / 路由 | 多 hart：外部中断指定目标 hart；PLIC target/优先级；IPI 目标选择 | PLIC/GIC | S | P2 |
| E8 | 平台最小设备 | UART（16550 或简单 MMIO，配 SBI console）、timer、IPI、poweroff/reboot；rmsim/spike 的 HTIF/syscall 模式保留 | RISC-V virt、ARM virt | M | P1 |
| E9 | 设备树 / 平台描述 | DTB 节点：cpus、memory、interrupt-controller、timer、serial；compatible 字符串；DTB 放哪/怎么传 | Linux RISC-V DT | M | P2 |
| E10 | 时间基准 / 墙钟 | timebase 频率（如 10MHz）；mtime 固定频率；墙钟（RTC/固件） | RISC-V timebase | S | P2 |

### F. 固件、启动与 SBI

| ID | 特性 | 要点 | 参考 | 工作量 | 建议 |
|---|---|---|---|---|---|
| F1 | 复位与启动约定 | 复位向量/ROM 位置；boot hart 从复位走，其余 hart 自旋等 IPI；入口参数 a0=hartid、a1=DTB；复位特权级=M | RISC-V、ARM | S | P1 |
| F2 | M 模式固件职责 + SBI 最小集 | timer 设置、IPI 发送、console 读写、关机/重启、hart 状态、远程 fence（可选）；S 用 ecall（cause 9）进 M；M 固件也可做 PMP 配置与委托设置 | RISC-V SBI | M | P1 |
| F3 | SBI 调用约定 | EID/FID/参数/返回值/错误码；寄存器分配需明确（与用户态 syscall 约定分开写清）；扩展号空间与版本 | RISC-V SBI | S | P1 |
| F4 | 启动流程与模式选择 | M 固件 → S 内核 → U 程序；没有 M 固件时支持「直接 S 模式启动」的自包含内核；复位默认模式写清楚 | ARM Linux、RISC-V | S | P1 |
| F5 | 启动信息 / DTB 传递与校验 | DTB 地址/大小/magic；无 DTB 时的最小平台描述 | Linux RISC-V | S | P2 |
| F6 | 电源管理 / 关机重启 | SBI shutdown/reset；WFI 深度；多核停机协议 | SBI、PSCI | S | P2 |
| F7 | 固件/内核 ABI 版本与能力协商 | SBI 版本探测；固件能力位；e_flags 可加「特权/ABI 版本」位（现在 bit10–31 保留） | SBI、ABI §7 | S | P2 |

### G. 多核与同步

| ID | 特性 | 要点 | 参考 | 工作量 | 建议 |
|---|---|---|---|---|---|
| G1 | 多 hart 与 hartid | mhartid；hart 数量来自 DTB/固件；hart 启动/停止状态 | RISC-V | S | P1 |
| G2 | IPI（软件中断）接口 | 硬件源在 E1；本条指发送/接收接口：SBI send_ipi 或 S 直写 msip | RISC-V | S | P1 |
| G3 | 多核内存模型确认 | 现有 AMO/CAS + fence（ABI §8.5）在 SMP 下是否足够；release/acquire/seq_cst 语义；LR/SC 不做，CAS 可用 | RISC-V A 扩展、ABI §8.5 | S | P1 |
| G4 | TLB shootdown 协议 | 修改映射后：写 PTE → fence → 本地 tlbi → IPI → 对端 tlbi/fence；ASID 复用安全 | Linux shootdown | S | P1 |
| G5 | 缓存一致性假设 | I/D cache、DMA、MMIO 的假设；fence.i 与 I-cache；无硬件一致性时的软件责任 | RISC-V Zicbom、ARM | M | P2 |

### H. 安全 / 隔离

| ID | 特性 | 要点 | 参考 | 工作量 | 建议 |
|---|---|---|---|---|---|
| H1 | 页级隔离（基本） | U=0 仅 S/M 可访问；U 页不可被 S 执行（若做 SMEP）；NX 禁取指；写保护；由 D3 权限检查统一实现 | RISC-V/ARM/x86 | S | P1（随 D3） |
| H2 | SMEP / SMAP 类控制 | 内核态执行用户页/访问用户页的控制位；copy_from_user 打开 SMAP 的窗口 | x86、RISC-V SUM | M | P2 |
| H3 | 内核访问用户内存的安全路径 | access_ok 检查 + 显式 user load/store 或 MPRV/SUM；缺页/越权处理；与 B7 配合 | Linux x86/RISC-V | M | P2 |
| H4 | PMP 锁定 / 固件保护 | L 位锁条目；M 固件代码/数据不可被 S/U 改写 | RISC-V PMP | M | P2 |
| H5 | 调试访问控制 | 仅 Debug/M 可访问调试 CSR；外部调试认证 | ARM/RISC-V Debug | M | P2 |
| H6 | 高阶安全（远期） | 内存标记（MTE）、指针认证（PAC）、内存加密/TME、可信执行、RAS | ARM/x86/IBM | XL | P3 |

### I. 调试、追踪与性能

| ID | 特性 | 要点 | 参考 | 工作量 | 建议 |
|---|---|---|---|---|---|
| I1 | Debug 模式最小集 | debug 特权；dcsr/dpc/dscratch 等；ebreak 进 debug；单步；halt/resume | RISC-V Debug、ARM | L | P2 |
| I2 | 硬件断点/观察点 | 2–4 个地址/范围匹配；取指/读/写触发 | ARM/RISC-V | M | P3 |
| I3 | PMU | mhpmcounter/mhpmevent；事件：cycles/instret/cache/TLB miss/分支；mcountinhibit；S/U 可读控制 | RISC-V PMU、ARM PMU | M | P2 |
| I4 | 追踪（trace） | trace encoder / ETrace / 指令流追踪；可选，成本高 | ARM ETM、RISC-V E-Trace | XL | P3 |

### J. 工具链、模拟器、验证与文档

| ID | 特性 | 要点 | 工作量 | 建议 |
|---|---|---|---|---|
| J1 | LLVM 编码与汇编 | 新指令：mret/sret、TLB 维护（tlbi/sfence 类）、可选 cache 指令；CSR 助记符与特权 CSR 名；汇编/反汇编/编码表更新；**编码建议**：沿用 SYSTEM class 4 SYS（funct3=2）的 imm18=8.. 给 mret/sret/tlbi（示例：8 mret、9 sret、10–13 tlbi 四种、14+ cache/预留），或启用 funct3=3..；保留 funct3 3–7 给更大的系统族。**agent 不占用任何编码、任何 CSR、任何状态位**（进出走 `ecall`，根就是 `satp`） | M | P1 |
| J2 | rmsim 特权 + MMU | 特权状态机（M/S/U、MPP/SPP）、CSR 权限、trap/委托/返回、walk/TLB（ASID 16 + G 位；权限/态判定只在细化层需要）、agent 的换根 / 反射 / resume / 强制返回（**全部在 S 软件层，硬件状态只有 `satp`**）、timer/IPI/PLIC、MPRV、SBI stub；保持现有 syscall 仿真与已有 30 项验收兼容（默认仍按 M/U 直跑模式工作） | L | P1 |
| J3 | spike-rm（rm-spike）对齐 | 同上；独立实现交叉验证（diff-test 思路已有）；`cfg.priv=MSU` 已设置但无权限语义，需补 | L | P1 |
| J4 | 验收 M15+ | trap 闭环（ecall→handler→mret）、CSR 越权/只读 trap、委托、异常优先级、timer/IPI/PLIC、页表 walk/F1–F9/超页（4KB/2MB/512MB/1GB/8TB）/ASID/TLB 失效、SBI 调用、多核 IPI；新增 accept-all 阶段与独立用例 | M | P1 |
| J5 | 文档 | 《RM 特权架构手册》（或 RM-ISA-Manual 卷 II）；编码规范/预留表更新；ABI 更新（ecall 进 S、e_flags 特权位、内核保留 r63/信号帧状态、agent 的 `agent_*` 六个系统调用 + spec 结构 + 反射入口约定）；**可变页 MMU 规范 CPU 化修订（ASID 8→16、G 位从可选改必选 + §10 加 G 位不变量与失效规则、bit6 保留位改 D 位 + §6 给 D=0 独立 fault 码、修 §7 与 §9.3 关于 G 页失效范围的自相矛盾）**；README/对比文档 | M | P1 |
| J6 | 最小固件 + 最小内核 | M 固件（启动/中断/SBI）+ S 内核（启动、trap、委托、简单页表、syscall 转发到 musl ABI、信号/线程以 rmsim 模拟为先）；能跑 hello/printf/malloc/pthread；这是「自有内核」，不是 Linux | L–XL | P2 |
| J7 | Linux 移植（远期） | `arch/rm` 全套（boot/trap/MMU/TLB/irq/timer/console/驱动/DTS/上下文切换/信号/原子）；内核构建工具链；周期级；与本清单分开估 | XL | P3 |
| J8 | 随机/差分验证 | 随机特权状态机（CSR/委托/异常/trap/agent 态组合）与随机页表 walker fuzz；rmsim vs spike-rm 差分；可选形式化 | M | P2 |

### K. 加速器 / 单地址空间轻量 profile（若目标其实是加速器）

> 可变页 MMU 规范的原生场景：没有进程切换、块级生命周期；此时「特权级」不需要 M/S/U，核心是角色隔离 + 配置锁定 + 上下文/fault 隔离。只做下面 4 项（0.5–1 天）：

| ID | 特性 | 要点 | 工作量 |
|---|---|---|---|
| K1 | 阶段与配置锁 | firmware 初始化阶段可写 MMU/根/权限配置，进入 runtime 后只读锁定（类似 PMP L 位）；可加安全启动校验 | S |
| K2 | 上下文隔离与 fault 上报 | 上下文/ASID 标识 + 页权限（V/W/U/NX）+ 越权 fault（类型/VA/ASID/访问类型）；fault 队列/中断；任务间上下文切换 | S–M |
| K3 | 单地址空间 / 整页生命周期 | 保持规范：无换页、无进程切换；整页分配/释放、页生命周期内不改大小/不重映射（I7）；TLB 失效按 ASID/范围/全局 | S |
| K4 | SoC 层隔离（系统级） | 设备/主机/加速器之间的防火墙、IOMMU/SMMU 类隔离；MMU 只做翻译；设备源 ID/过滤；DMA 范围限制 | M（系统级） |

> 若加速器内部还带控制 CPU（RISC-V/RM 核），CPU 核本身照 M/S/U 走；MMU 用哪条路线取决于它是 CPU 核的 MMU 还是设备侧 MMU。

### L. Agent 隔离扩展（可选，§4）

> **ISA 零改动**：L 组全部是 S 内核软件 + 现有 MMU。不新增特权级、CSR、指令、cause、状态位。

| ID | 特性 | 要点 | 参考 | 工作量 | 建议 |
|---|---|---|---|---|---|
| L1 | 换根进出路径 | 进：U 态 `ecall`（`agent_enter(handle)`）→ S 校验句柄（失败返回错误码）、存 manager 返回 PC/SP 与 manager 的 `satp` 到 ctx、写 `satp`、切 SP、`sret` 到 `entry_pc`；出：agent 内 `ecall` 且号 = 0 → S 见 `satp ≠ ctx.manager_satp` → 写回 `satp` 与 PC/SP、`sret`。嵌套深度 1（**内核策略**，硬件无上限——ctx 做成栈即可） | §4.4.3 | S | P2（agent 阶段 P0） |
| L2 | 「在不在 agent 里」的判据 | `satp ≠ ctx.manager_satp`。每棵根一个独立 ASID；agent 写不了 `satp`（U 态写 S 级 CSR → 非法指令）；manager 根存在内核 ctx。**不需要状态位、不需要 `agent_root` CSR** | §4.4.1 | S | 同上（**安全关键**） |
| L3 | 独立根与授权树 | 每 agent 一棵内核建的根；句柄表（根 PA + m_root + ASID + V + entry_pc + entry_sp）；`agent_spawn/map/unmap/destroy` 四个慢路径 syscall；**衰减规则四条**（PA 集合 ⊆ 父、掩码 ⊆ 父、配额 ≤ 父剩余、深度上限）；**级联收回**（销毁节点递归销毁子树）；**归属校验**（handle 必须是调用者自己或后代，`pa` 必须在调用者自己根内） | §4.4.2、§4.4.4 | M | 同上（**安全关键**） |
| L4 | 身份 | agent ID 单调递增、**永不复用**；父指针；数天审计里 ID 必须唯一指向一个实体 | §4.4.4 | S | 同上 |
| L5 | syscall 掩码 | 每 agent 一张允许表；agent 内 `ecall`：号 0 = 退出，掩码内 = 直接执行，掩码外 = 反射。**这是消灭人类在环的关键**——没有它 agent 的 I/O 只能由 LLM 编排器代做，而 LLM 可能停下来问人 | §4.4.5 | S | 同上 |
| L6 | ASID 16 位 + G 位 | **ASID 必须 8→16 位**（8 位在 >256 agent 时要回收、回收要刷 TLB）；共享页打 G 跨根复用 TLB；**G 位不变量**：G=1 只用于所有根中 VA→PA、权限、SZ 完全一致的页；**基础模型不需要 TLB 命中按当前态重判权限** | §4.4.2、§4.5 | M | 同上（**安全关键**） |
| L7 | 异常反射路径 | 所有异常进 S；`satp ≠ ctx.manager_satp` 时**一律不补映射**，S 先把 `satp` 切回 manager 的根、写 fault block 到 manager 私有页、`sret` 到反射入口（不用信号帧 / `rt_sigreturn` / altstack）；fault info 对 agent 侧统一报「访问被拒」；**例外：D=0 首次写 fault 置 D 后 `sret` 重试、不反射**（K9） | §4.4.6 | M | 同上（**安全关键**） |
| L8 | resume 与强制返回 | resume（**v1 主路径**）：S 在反射前把 64 个 GPR（含 r63）与向量状态存进 ctx，`agent_resume` 时装回、`sret`；强制返回：定时器中断 → 用 ctx 里的 manager PC/SP/`satp` 覆盖，**不信任 agent 的 SP**；本地 timer（E1）是硬前置 | §4.4.6 | M | 同上 |
| L9 | 计量与配额 | CPU 周期/指令：进出边界读 PMU 累加 + 定时器再采；内存：页表即账；DRAM 带宽：PMU 事件 + overflow 中断，超限进中断 → S 杀。**v1 不做 per-agent 硬件计数器** | §4.4.5 | S | 同上 |
| L10 | 分配器与页表几何 | agent 私有区用大页（一个区域号一条 TLB 项）；小页走 4 层 `6+6+7+7`（每 agent 3 KB），整块 1 GB 私有区走 `m_root=10` 根表叶子（8 KB、walk 1 拍、上限 1024 agent）；私有区域号按 TLB set 索引（`VA[35:30]`）错开；元数据放 manager 普通页；分配器保证同一 PA 不跨 agent 组共享并维护 PA 引用计数；**每棵 agent 根必须映射内核**（K3） | §4.4.2、§4.5 | S | 同上 |
| L11 | 跨 agent 隔离与信箱 | 默认互不可达，共享只能靠同一 PA 映射进两棵根；**同一页可给不同 agent 不同权限**（共享根做不到）；**信箱每 agent 一份私有页**（防身份伪造） | §4.4.7 | S | 同上 |
| L12 | 组根 + `AGK` 细化层（可选） | 部分 agent 共享面大时启用：PTE `62:59` 4 位 key + `agent_mask`（S 写）+ **TLB 命中按当前态重判权限**（新增提权路径）；默认不启用 | §4.7 | L | P3 |

## 6. 组合方案与建议顺序

### 6.1 如果按推荐路线，v1 基线长这样

- **级**：U=0、S=1、H=2 预留、M=3；v1 实现 M/S/U，可裁剪（M/U 或仅 M）。
- **CSR**：12 位，RISC-V 分区与主要编号；mstatus/medeleg/mideleg/mtvec/mepc/mcause/mtval/mscratch/mie/mip/mcounteren/mcycle/minstret/mhartid/mvendorid/marchid/mimpid；S 模式 sstatus/stvec/sepc/scause/stval/sscratch/sie/sip/scounteren/satp/stimecmp（可选）。
- **Trap**：cause 照 RISC-V；mtvec/stvec direct/vectored；mret/sret；tval 语义；不自动保存 GPR；入口先保存全部 GPR（含 r63）再清 r63。
- **中断**：本地 timer + IPI（CLINT 风格）+ PLIC 风格外部控制器；M 固件 + SBI 最小集（Linux 路线）；S 直管作为无固件选项。
- **MMU**：可变页规范原样（VPN 1GB 固定）+ CPU 侧增强：D 位（bit6）、G 位（bit3，含 G 位不变量）、ASID 16、TLB 维护指令、**D=0 独立 fault 码**；根寄存器在 S 模式（agent 复用同一个 `satp`，不加新 CSR）；M 裸机/MPRV。
- **先不做**：H 虚拟化、PMP（可选后加）、Debug、PMU、高阶安全、agent 扩展。

### 6.2 组合包（按「做完能解锁什么」分）

| 包 | 包含特性 | 解锁什么 | 粗略估算 | 依赖/前提 |
|---|---|---|---|---|
| **包 0：最小特权闭环** | A1–A3、B1–B6、B10、B11、J1（mret/sret/CSR 名）、J2/J3（模式+CSR+trap）、J4（基本用例） | ecall→内核→mret/sret 跑通；CSR 越权/只读 trap；M/S/U 切换；给后续中断/MMU 一个可验证底座 | **约 2–3 天** | 无；不依赖 MMU |
| **包 1：内核就绪** | 包 0 + B8、B9、B14、E1–E4、F1–F4、A4/A5（可选 C1/C2） | 定时器/外部中断/委托可用；M 固件 + S 内核最小骨架 | **再 2–3 天** | 包 0；PLIC 是 L 项可先简化 |
| **包 2：Linux 风格 MMU** | 包 1 + D1–D9、D11、G3/G4、J4 的 MMU 用例 | 页表 walk/TLB/页故障/超页/ASID/TLB 失效生效；进程地址空间可模拟 | **再 4–6 天** | D0 已定① |
| **包 3：最小内核跑 musl** | 包 2 + J6 + E8（+ F5/D9） | S 内核 + 页表 + SBI + syscall 转发，能跑静态 musl hello/printf/malloc/线程；**不是 Linux** | **再 1–2 周** | 包 2 |
| **包 4：增强（选做）** | H2/H3、I1–I3、C1、E5、E7、E9、D10、D12、J8、A6 | 安全隔离、调试、性能计数、更完整平台 | 每项 0.5–5 天 | 相应前置 |
| **包 5：agent 最小原型** | L1–L11（+ J2/J3 的换根与反射） | rmsim 上跑通：编排器 `agent_spawn(spec)` 建根（**衰减检查通过**）→ `agent_enter` 进入 agent → agent 读写共享权重（打 G）与私有 KV（独立根）→ **agent 直接调 syscall（掩码内放行，全程不经 manager）** → **D=0 首次写 fault 置 D 重试（不反射）** → 越权 fault → S 反射到 manager（写 fault block）→ 补授权后 `agent_resume`（恢复 GPR 与向量状态）→ 编排器再 `agent_spawn` 派生子 agent → `agent_destroy` 级联销毁子树 → 定时器强制返回 | **约 3–4 天** | 包 2（依赖特权 + MMU）；L6 的 ASID 16 与 G 位不变量必须与 D4/D5 同批做 |
| **包 K：加速器轻量** | K1–K4 | 加速器角色隔离/配置锁/fault 上报 | **0.5–1 天** | 保持可变页规范原样（路线①） |

### 6.3 如果只做一天，做哪个

优先 **包 0 的骨架**：A1–A3 + B1–B5 + B6 + B10 + B11 + J1（先只加 mret/sret 两条编码，其余用 `.word`）+ J2（rmsim 的 M/S/U/CSR/trap 模式）+ J4（最小 M15 用例）。理由：trap/CSR/特权模型是所有后续特性（中断委托、MMU fault、SBI、调试、agent）的共同底座；而且现有 LLVM 已经支持 CSR 指令与 ecall，rmsim/spike-rm 已有 CSR 数组与 mepc/mcause/mtvec 雏形，改动最集中、最快见效。**MMU 是第二个独立的大块；agent 是第三个，别在第一天碰。**

## 7. 明天要拍板的问题

| 编号 | 问题 | 选项 | 我的建议 | 影响 |
|---|---|---|---|---|
| Q1 | 目标对象？ | RM CPU（Linux 路线）/ 加速器单地址空间 / 两者 | **已定：Linux 风格 CPU，主要负载是 AI 推理**。M/S/U + 委托 + SBI 照 Linux 路线（ABI v1 已按 `ecall` 从 U 进 S 写死、CSR 编号照抄 RISC-V）；agent 隔离挂在 CPU 线上；§5.K 加速器轻量 profile 降为**可选**，不进主线 | 决定 §3.2 路线与是否做 §5.K |
| Q2 | 特权级数？ | M/S/U（+H 预留）/ M+U（最简）/ 4 级（+H） | **M/S/U，H 只预留**；MCU 级可裁剪 M/U | 决定 A1/A7 与 CSR 编号 |
| Q3 | MMU 形态？ | ① 原样 1GB / ② 区域粒度 4KB / ③ 双模式 / ④ 暂不做 | **①已定（VPN 固定 1GB）**：规范正文不改，只补 D/G 位（含 G 位不变量）、ASID 16、TLB 指令、fault 映射；`AGK` 与 TLB 权限判定只在启用细化层时才要 | 决定 D0 及 D1–D12 |
| Q4 | 中断与固件？ | S 直管（无 M 固件）/ M 固件 + SBI | **已定：M 固件 + SBI 最小集**（timer / IPI / console / shutdown / 基础信息 5 个调用）。Q1 定为 CPU 为主线，Linux 移植要 SBI；S 直管只作为裁剪选项保留 | 决定 F2/F4/E3 的复杂度 |
| Q5 | 中断控制器？ | CLINT + PLIC 最小 / 仅本地 timer+IPI / AIA | **CLINT + PLIC**（先最小、Linux 兼容） | PLIC 是 L 项，可后补 |
| Q6 | 安全/PMU/调试/H？ | 这轮做 / 只预留 | **只预留**；PMP 放 P1 可选，SUM/SMAP 与调试放 P2 | 控制范围 |
| Q7 | D/G 位与 A/D？ | 加 D/G（x86 同位）/ 保持规范原样 | **已定：D=bit6、G=bit3 均必选**（G 是独立根下共享页跨根复用 TLB 的前提，§4.5）；**A 硬件置位 + D 软件置位**（D 走写保护 fault 由 S 置位）。连带：agent 的 D=0 fault 必须走「置 D 重试、不反射」分支（K9）；MMU 规范要给 D=0 独立 fault 码 | 影响 PTE 语义与 Linux 回收 |
| Q8 | 第一刀？ | 包 0 / 包 0+1 / 直接 MMU / 加速器 K / 自选 ID | **已定：包 0（2–3 天）**，做完接包 1（MMU walk） | 决定任务拆分 |
| **Q9** | **Agent 隔离基础模型**（§4） | ①每 agent 独立根 + S 换根 + 授权树 / ②共享根 + `AGK` + 掩码 / ③组根 + 组内 `AGK` / ④CHERI / ⑤SFI | **①独立根 + 授权树**（三条安全性质从约定变成结构，对 MMU 规范只改 ASID 宽度）；③ 只在「部分 agent 共享面大」时启用；④ 远期。**不需要**用户态自管页表 / PA 范围检查 / owner 标签 | 决定是否立包 5；不依赖包 0 |
| **Q10** | agent 需要新特权级 / 状态位吗？ | U+agent 子态位 / 真第四级 / **都不做** | **都不做，且不留升级路径**。S 靠比较 `satp` 与 ctx 里存的 manager 根判定在不在 agent 里；硬件不需要知道「现在是不是 agent」（§4.4.1、§4.4.8）。**ISA 零改动** | 决定是否新增状态位与 CSR；答案是零改动 |
| **Q11** | agent 的 syscall？ | 禁 `ecall` / 一律 = 返回 / **查掩码** / 新 cause 10 + 策略 | **查掩码**：号 0 = 退出 agent，掩码内 = 直接执行，掩码外 = 反射。不新增 cause。**这一条是消灭人类在环的关键**——没有它 agent 的 I/O 只能由 LLM 编排器代做，而 LLM 可能停下来问人 | 决定 L5 与是否新增 cause |
| **Q12** | agent 异常、恢复与取消？ | ①S 轻量反射（写 fault block 后 `sret` 到 manager 入口）/ ②走信号帧 / ③硬件直接陷 U；恢复 = resume / abort；取消 = 内核强制返回 | **①S 轻量反射**（保持 trap 模型统一、S 保留限流与兜底）；③ 已否决（破坏 trap 模型统一性、失去内核兜底）；恢复用 **resume（v1 主路径，S 存 64 个 GPR + 向量状态再 `sret` 回去）**；取消用**强制返回**（用 ctx 里的 manager PC/SP/`satp` 覆盖，不信任 agent 的 SP） | 决定 L7/L8 内核路径 |
| **Q13** | agent 的调用粒度？ | 一次推理调用 agent 多少次、每次调用多少拍 | **仍缺这个数字**——它决定「`ecall` 够不够、要不要加免陷硬件」。设计假设「每次调用 ≥ 10^5 拍」下 `ecall` 往返 + refill 约 400–600 拍、占比 < 0.6%，够用；若实测 < 10^4 拍，先加大粒度，再考虑免陷硬件（纯优化，状态机不改） | 决定是否需要免陷硬件，以及包 5 的验收指标 |
| **Q14** | 授权树的衰减规则？ | ①只约束根（PA 集合） / ②根 + 掩码 + 配额 / ③不约束，父给什么是什么 | **②根 + 掩码 + 配额**，外加深度上限（v1 建议 8–16）。四条全过 S 才建根；父的配额是整棵子树的总量，不逐层叠加 | 决定 L3 的 `agent_spawn` 检查项与 S8 审计约定 |
| **Q15** | 计量粒度够不够？ | ①现有 PMU 边界采样 + overflow 中断 / ②per-agent 硬件计数器 / ③不做配额 | **①**。配额是累计量，边界采样够用；只有实测发现「一个 agent 连跑数小时、边界采样粒度太粗」才升级到 ②——那是计量精度问题，不是隔离问题 | 决定 L9 是否新增 CSR |

## 8. 参考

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
- Intel SDM（PTE 位布局、protection key 在 bit62:59、A/D 位、PCID、SMEP/SMAP、LA57）：https://www.intel.com/sdm ；AMD APM：https://developer.amd.com/resources/developer-guides-manuals/
- LoongArch 参考手册：https://loongson.github.io/LoongArch-Documentation/
- MIPS 架构手册：https://www.mips.com/products/architectures/
- Power ISA：https://openpowerfoundation.org/specifications/isa/ ；Linux ultravisor：https://docs.kernel.org/arch/powerpc/ultravisor.html
- IBM z/Architecture Principles of Operation（SA22-7832，DAT/storage keys/PSW）：https://www.ibm.com/docs/en/zos
- **进程内隔离相关工作**（§4.3）：MPK/ERIM（Vahldiek-Oberwagner 等，USENIX Sec 2019）；Donky（Schrammel 等，USENIX Sec 2020）；Dune（Belay 等，OSDI 2012）；lwC（Litton 等，OSDI 2016）；**SpaceJMP（El Hajj 等，ASPLOS 2016）**；**LightZone（ASPLOS 2024）**；**MicroGuards（arXiv 2306.14202）**；CHERI/CHERIoT：cheri-cpu.org / cheriot.org；Intel MPK：docs.kernel.org/core-api/protection-keys.html；Arm MTE：developer.arm.com/architectures/security-architectures/memory-tagging-extension；Capsicum：FreeBSD capsicum(4)；Landlock：docs.kernel.org/security/landlock.html
- **待核**：LITE（ASPLOS 2018）；专利 EP3504629A1、JP7327744B2；2026 Zenodo 预印本（Depth Permission Gate、Progressive Capability Delegation）

> 备注：本文是选型调研稿，不是规范正文；选中特性后再写《RM 特权架构手册》草案并同步编码规范/ABI/工具链/模拟器/验收。
