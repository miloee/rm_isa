# 从零设计一套能跑 Linux 的 ISA：RM 实践教程

> 以 RM 指令集（v1.3.1，32 位定长标量 + 64 位扩展预留）为贯穿案例，讲清：指令编码、跳转与条件执行、寄存器数量与 ABI、工具链落地。
> 所有事实均来自本工作区的规范与实现；教程区分「设计原理」和「RM 的具体选择」，便于迁移到自己的 ISA。

## 第 1 章 先定目标，再定指令

### 1.1 目标决定 ISA 形态

RM 的目标（RM-ISA-Manual.adoc 1.1）：64 位地址空间、能跑 Linux 用户态与内核态；少量规则让译码简单；尽量用条件执行替代分支；无隐式状态（没有 flags/NZCV/条件码寄存器）；向量/矩阵预留 64 位指令字与标量隔离。

这些目标直接推出：

- 固定 32 位长度 → 译码器最简单，但代码密度不如压缩指令集（RM 静态指令数比 RV64GC 多约 48%）；
- 比较结果写通用寄存器（slt/sltu 等）→ 没有标志寄存器，指令可自由调度；
- 条件执行指令（csel/cmov/cseli）→ 用谓词选择替代短小条件分支；
- 统一寄存器文件（整数/FP 都是 r0-r63，别名 fN/cN）→ 寄存器分配统一，但要处理 r0 非零的约束。

### 1.2 一个重要的取舍：零寄存器

RM 的 r0 **不是硬连零**（RM-ISA-Manual.adoc:84,160），但 JAL/JALR 的 rd=0 特例表示「不链接」。这带来两个后果：

- 编译器不能用 `addi rd, r0, imm` 生成小常量，必须用 `lu12i rd,0` + `addi`；
- 早期实现曾因伪指令 `li` 用 r0 捷径导致系统调用号错乱（-ENOSYS 死循环），已修复（memory/2026-12-03.md:59）。

教训：**「有没有零寄存器」会渗透到伪指令、常量物化、系统调用 ABI 的每一层**，设计时要尽早定死。

## 第 2 章 指令编码：把位当稀缺资源

### 2.1 分层：长度位 → class → subop → group/funct

RM 的 32 位字（RM-编码规范 v1.3.1 第 1-2 节）：

- bit0 = 长度：0 = 32 位标量，1 = 64 位扩展（预留）；
- bits[3:1] = class（8 类）；payload = bits[31:4]（28 位）；
- 类内按 subop → group → funct 三级划分。

class 表（「整块分配、同族连续、成对相邻」规则的落地）：

| class | 内容 | payload 布局 |
|---|---|---|
| 0 | R3 整数 | rd6, rs1 6, rs2 6, funct8, flags2 |
| 1 | R3 FP | rd6, rs1 6, rs2 6, funct8, flags2(=fmt) |
| 2 | ALU/CSEL | rd6, rs1 6, subop1, 15 位 |
| 3 | LOAD/STORE | rd6, rs1 6, funct4, imm12 |
| 4 | SYSTEM | rd6, subop1, 21 位 |
| 5 | BRANCH | rs1 6, rs2 6, funct4, off12 |
| 6 | JAL/JALR | rd6, subop1, 21 位 |
| 7 | 预留 | — |

教学要点：**先按寻址形式分大块（寄存器-寄存器 → 立即数 → 访存 → 系统 → 控制流），每块内部按「族」集中预留 funct 空间**。不要「用完再说」，否则扩展时必然撞车。

### 2.2 对称性与编号审计

RM 做过两轮「编号审计」：

- class0 的 funct8 = group3<<5 | op5；group2 的 subop0 funct4 与 group0 的整数 ALU 同序（add=0/sub=1/mul=2/div=3/…）；
- class1 FP 与 class0 同形（只有 flags2 含义不同：整数保留=0、FP=格式 h/bf/s/d）；
- load/store 的 funct 低 3 位 = 宽度+符号（000 lb,001 lbu,010 lh,011 lhu,100 lw,101 lwu,110 ld,111 ldp），bit3 = 方向；
- BRANCH 的 0-5（双寄存器 eq/ne/lt/ge/ltu/geu）与 6-11（与零比较 ez/nz/ltz/gez/lez/gtz）顺序一致；
- 附录 A 明确记录哪些编号是 0、哪些是 1，避免实现时凭印象填错。

教学要点：**把编号规则写成可审计的表，并用脚本逐行校验（本项目的 300 条 v1.3 向量 + 31 条伪指令测试）**。

### 2.3 子分类实例

- ALU/CSEL（class2）：subop0 = addi/andi/ori/xori/slti/sltiu/addiw/slli/srli/srai（funct4+imm11）；subop1 = csel/cmov/cseli（funct2 + rs2/cr4 或 imm7）。
- SYSTEM（class4）：subop0 CSR（csrrw/csrrs/csrrc + csr12）；subop1 = lu12i/auipc/SYS，SYS 操作号 0 ecall、1 ebreak、2 wfi、3 fence、4 fence.i、5 pause、6 rdcycle、7 rdtime。
- BRANCH（class5）：funct 0-5 比较两寄存器、6-11 与零比较、12-13 位测试（tbz/tbnz），off12×4 = ±8KB。
- JAL/JALR（class6）：JAL off21（±4MB）、JALR rs1+imm15（±16KB），rd=0 不链接。

## 第 3 章 跳转与条件执行

### 3.1 三种控制流

1. 条件分支：BEQ/BNE/BLT/BGE/BLTU/BGEU（双寄存器）、BEQZ/BNEZ/BLTZ/BGEZ/BLEZ/BGTZ（与零比较）、TBZ/TBNZ（位测试），偏移 ×4 = ±8KB；
2. 直接跳转/调用：JAL off21（±4MB），`j` = jal r0（不链接）、`call` = jal ra（rd=r16）；
3. 间接跳转/返回：JALR rs1+imm15（±16KB），`jr` = jalr r0,rs,0、`ret` = jalr r0,ra,0。

教学要点：把「调用」和「跳转」统一成一条 JAL（靠 rd 是否为 0 区分链接），能减少指令数；但 r0 非零时 rd=0 的特例需要在译码/执行里显式实现。

### 3.2 条件执行：ISA 设计亮点，也是当前工具链欠账

RM 的条件执行三兄弟：

- `csel rd, rs1, rs2, cr`：rd = c[cr] ? rs1 : rs2（条件寄存器是 r0-r15 的别名 c0-c15）；
- `cmov rd, rs, cr`：条件真时写 rd，假时保持原值；
- `cseli rd, rs1, imm, cr`：rd = c[cr] ? rs1 : sx(imm,8)（注意：TD 里立即数是 7 位 uimm7，与文档 imm8 描述不一致，启用前需确认）。

设计意图（RM-ISA-Manual.adoc 1.5）：`x = c ? a : b` 用 `slt c0；csel` 两条、无分支；min/max/abs 同理；`a<b && c<d` 从 2-3 个分支降到 1 个。

**现状（重要）**：LLVM 后端目前**完全没有使用**这三条指令（RMISelLowering.cpp:72-76 明确不用 CSEL），SELECT 走 4 指令位掩码序列：mask=0-cond；result=fv^((tv^fv)&mask)。也就是说，ISA 的「条件执行优势」在 LLVM 路径上尚未兑现——这是工程 review 的 P0 修复项。

教学要点：**ISA 有能力 ≠ 编译器会用**。设计条件执行指令时要同步设计编译器的 if-conversion 与寄存器约束（CSEL 的条件寄存器限定 r0-r15，而 GPR 是 r0-r63，需要 regclass 约束）。

### 3.3 分支优化与 isBarrier 的坑

条件分支与 JAL/JALR 不同：**条件分支允许 fall-through，不是 barrier**；JAL/JALR 是无条件跳转，才是 barrier/terminator。当前 RMInstrFormats.td 把所有分支都标 isBarrier=1，导致 MachineBlockPlacement/BranchFolding 的 analyzeBranch 钩子实现后 verifier 报错或把条件分支优化成无条件跳转死循环（本会话两次尝试均回退）。

教学要点：写 LLVM 后端时，`isTerminator` = 块的最后一条；`isBarrier` = 后面不会有可执行代码。条件分支只有 isTerminator，没有 isBarrier。

## 第 4 章 寄存器数量与 ABI

### 4.1 为什么是 64 个 GPR

RM 采用 64 个统一 64 位 GPR（r0-r63），整数与浮点共用（fN 是别名）；设计动机：降低函数调用保存开销。代价：寄存器字段 6 位 → 每条指令 2 位额外开销；32 位定长下 payload 更紧。

实测取舍（本工程实验）：尝试把 r17/r19/r20/r29/r30/r31 加为 callee-saved，静态指令数和动态步数都**变差**——64 个 GPR 下寄存器压力很低，序言/尾声保存开销大于收益。因此 CSR_RM 保持只有 sp(r18)。

教学要点：**寄存器多不等于要保留更多 callee-saved**；先用真实基准测，再决定 ABI。

### 4.2 RM 的 ABI 关键约定

- 参数：r21-r28（8 个寄存器），之后走栈（8 字节对齐）；返回：r21（多值返回 r21,r22,…）；
- 链接寄存器 ra = r16；栈指针 sp = r18；两者在 LLVM 中都是 reserved（不可分配）；
- 被调用者保存：只有 r18（sp）；c0-c15 是调用者保存；
- 变参：va_list 是 `void *cursor`，8 字节槽，寄存器保存区紧接调用者栈参数区；
- 结构体按值传递/返回：小结构体（≤16 字节）拆成多个标量放 r21,r22,…；大结构体走 sret 隐藏指针。

### 4.3 特殊寄存器与条件寄存器

- 条件寄存器 c0-c15 = r0-r15 的别名，无独立物理寄存器；条件执行指令的 cr 字段限定 4 位；
- ABI 名称（ra/sp/fp/a0/t0/s0）只在文档与汇编别名层使用，编码里只有 6 位编号；
- r0 非零：CSEL 若固定用 c0 作为条件寄存器，要区分「c0 的内容」和「常量 0」。

## 第 5 章 让工具链落地（LLVM + 模拟器）

### 5.1 编译器链路

本项目的链路是：**clang（通用 IR）→ llc -mtriple=rm → ld.lld -m elf64rm → rmsim/spike-rm**。后端需要实现：RegisterInfo（含 reserved/callee-saved）、CallingConv、ISelLowering（SELECT/BRCOND/varargs/atomics/sret）、FrameLowering（序言/尾声/CFI）、MC（汇编/反汇编/重定位/ELF writer）、AsmPrinter（LA_CG 伪指令展开）、TargetMachine（pass 配置，如 AtomicExpand）。

### 5.2 模拟器双轨

rmsim（C++ 功能模型，作为 oracle）与 spike-rm（Spike 框架内的 RM 模型）互为正交验证；所有 C 测试、基准、M6 工具都要求两者逐字节一致。动态计数器（steps/branches/condbr/taken/jumps）也在两个模拟器里实现并保持一致。

### 5.3 重定位与地址物化

- 常量：`lu12i` + 若干 `addi`（11 位立即数，[-1024,1023]）；早期把 addi 当 12 位导致大栈帧 sp 漂移，已修复；
- 全局地址：`auipc + 3×addi`（16 字节）配一个 R_RM_PCREL_ADDR 重定位，lld 一次补丁；代价是 4 条指令（RV 为 2 条），且要求 4 条紧邻。

教学要点：**重定位设计与地址物化序列绑定**；改指令序列必须同步改 writer/lld/resolver，否则会出现「编译通过但链接后地址错」。

## 第 6 章 如何验证一套 ISA 真的能用

- M1：编码/反汇编往返/伪指令逐条校验（v1.3 为 300 条 + 31 条伪指令）；
- M2/M5：C 差分套件（-O0/-O1/-O2/-O3/-Os）与参考实现（原生 gcc）对比；
- M3：浮点 lowering 专项；M4：ELF/lld 与重定位；M6：Linux 用户态 syscall 与真实工具程序；
- 一键复现：`bash _tools/accept-all.sh --full`（当前 PASS=20 suites FAIL=0）。

教学要点：**验收必须可复现、有退出码、有双实现对照**；「能跑 hello world」远远不够。

## 第 7 章 本案例的已知欠账（写给后续设计者）

1. CSEL/CMOV/CSELI 未被 LLVM 使用（P0，需解决 cr 寄存器约束）；
2. 分支钩子缺失 + 条件分支误标 isBarrier（P0，块布局/分支折叠失效）；
3. 实际构建脚本吞错导致 DWARF resolver/PCREL_32 未落地（P0）；
4. RM/RV 性能对比方法不对称（运行库 GCC vs LLVM、链接器不同、RV 自旋计入），精确数字不可靠；
5. i32 的 W 类指令、CLZ/CTZ/CPOP、FCOPYSIGN 等未映射；
6. 地址物化 4 条与无零寄存器是静态代码密度的主要损失。

**结论**：设计 ISA 时，「指令存在」只是第一步；编译器会不会用、模拟器/链接器是否一致、验收是否严格，才决定它是不是一套能跑 Linux 的指令集。
