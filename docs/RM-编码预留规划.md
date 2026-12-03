# RM 编码预留规划（参考其他指令集的扩展全景）

> 目的：把主流 ISA 的“指令族扩展面”梳理一遍，据此把 RM v1.1/v1.2 的 funct/类预留逐项落实到具体用途，做到“所有可预见情况都有位置”。
> 参考：RISC-V 非特权/特权手册（扩展族：M/A/F/D/Q/C/B/V/H/Zicsr/Zifencei/Zb/Zk/Zfh…）、ARM 架构扩展（FP16/BF16/DotProd/i8MM/Crypto/LSE/PAuth/MTE/BTI/SVE/SVE2/SME/RAS/CSSC/TME）、MIPS DSP ASE/MSA、PowerPC AltiVec/VSX、x86 SSE/AVX/AMX/BMI/AES-NI/TSX。
> 说明：以上为公开的指令族分类事实，具体编码以各规范为准。

## 1. 各 ISA 的扩展面（我们预留时要覆盖的“情况”）

| 类别 | RISC-V | ARM | MIPS/PowerPC/x86 |
|---|---|---|---|
| 整数/位操作 | Zb（clmul、crc、bset/bclr/binv/bext、rev、sh1add…）、Zicond | 位域/位操作、CSSC | PowerPC 位操作、x86 BMI1/2 |
| 整数乘加/DSP | 乘加（Zmmul 等） | DSP/CSSC | MIPS DSP ASE（MAC、饱和、打包 SIMD-in-GPR） |
| 打包 SIMD（寄存器内） | P 扩展（已废弃）/向量替代 | 无（用 SIMD 寄存器） | MIPS DSP ASE、Cortex-M DSP（SIMD in GPR） |
| 原子/同步 | A（LR/SC、AMO） | LSE（LDXR/STXR、原子 RMW） | PowerPC lwarx/stwcx |
| 访存扩展 | 内存序（Ztso）、预取、cache 维护 | 预取、cache 维护、非对齐/独占 | x86 预取、PowerPC cache 指令 |
| FP 扩展 | F/D/Q、Zfh/Zfhmin、Zfbfmin、Zfa（额外 op）、fp8 向量转换 | FP16/BF16/DotProd/i8MM、rounding 变体 | x86 FMA/AVX-512 FP |
| 加密/安全 | Zk（AES/SHA/SM）、位操作基础 | Crypto、PAuth、MTE、BTI | x86 AES-NI/SHA、MPX/SGX（软件） |
| 系统/特权 | Zicsr、Zifencei、H（虚拟化）、Svinval、Sstc、调试 | 虚拟化、调试、RAS、TME | x86 VMX、PowerPC hypervisor |
| 向量/矩阵 | V、Zv*（含 fp8/int8 转换）、矩阵扩展 | SVE/SVE2、SME | x86 AVX-512/AMX、PowerPC VSX、MIPS MSA |
| 压缩/批量 | C（16 位压缩） | —（固定 32 位为主） | x86 字符串指令（rep movs） |
| 计数器/杂项 | rdcycle/rdtime、pause、unimp、hint | 系统寄存器、hint | x86 RDTSC、PAUSE |

## 2. 对 RM 的结论

1. 我们需要覆盖的“情况”约 10 大类；RM 已有：整数/位操作、FP(h/bf/s/d)、访存、原子、CSR/系统、分支；
2. RM 明确不做：16 位压缩（设计选择）、专用 SIMD 寄存器（统一寄存器 + 向量走 64 位空间）；
3. 需要预留位置：位域/位操作扩展、打包 SIMD-in-GPR、DSP 乘加/饱和、更多原子（LR/SC、更宽 CAS）、访存扩展（预取/cache/批量）、FP 扩展（舍入变体、fround/fmod、新转换/量化）、加密、特权/虚拟化/调试、指针/安全扩展、矩阵/复数辅助。

## 3. 预留落实到具体位置（v1.3 预算表）

### 3.1 class 0 R3 整数（funct8 = group3<<5 | op5）

| group | 当前 | 预留用途 |
|---|---|---|
| 0 整数 ALU | op 0x00-0x0F | 0x10-0x1F：乘加/MAC、饱和加减、更多乘除高位（mulh 变体）、sh1add/sh2add/sh3add 类地址生成 |
| 1 位操作 | op 0x00-0x0E | 0x0F-0x1F：位域 bset/bclr/binv/bext、clmul、crc、rev 变体、bswap |
| 2 一元/伪 | op 0x00-0x06 | 0x07-0x1F：abs、bswap、sextw、更多伪操作 |
| 3 索引访存 | op 0x00-0x0A | 0x0B-0x1F：缩放寄存器索引（rs1+rs2<<scale）、符号扩展索引、非对齐访存 |
| 4 AMO 低 16 | op 0x00-0x11 | 0x12-0x1F：更多 AMO（LR/SC 对、nand/或非、位操作原子） |
| 5 AMO 高+CAS+成对 | op 0x00-0x05 | 0x06-0x1F：cas.h/cas.b、成对访存变体（ldp 缩放/非对齐）、更多成对宽度 |
| **6 打包 SIMD** | 未用 | **整组 32 槽**：2×32/4×16/8×8 打包算术（MIPS DSP/Cortex-M 风格） |
| **7 位/加密扩展** | 未用 | **整组 32 槽**：clmul/crc/AES 轮/SHA 辅助/位矩阵运算 |

### 3.2 class 1 R3 FP（funct8 = group2<<6 | op6，flags2=fmt）

| group | 当前 | 预留用途 |
|---|---|---|
| 0 算术 | op 0x00-0x09 | 0x0A-0x3F：fround/fmod/frem、fminm/fmaxm、按舍入模式变体、复数辅助 |
| 1 FMA | op 0x00-0x03 | 0x04-0x3F：带舍入/饱和的 FMA、dot-product 类乘加 |
| 2 比较 | op 0x00-0x02 | 0x03-0x3F：无序比较、sort/总序比较 |
| 3 转换/分类 | op 0x00-0x4B | 0x4C-0x7F：新格式转换（fp8 变体、scaled 量化/反量化）、扩展 fclass、饱和转换 |

### 3.3 其他类

| 类 | 预留 | 用途 |
|---|---|---|
| ALU/CSEL | I-ALU funct 0xA-0xF；CSEL funct 3 | 新立即数运算（addi 变体、shift-add）；新选择形式（置位/清零类 CSEL 变体） |
| LOAD/STORE | funct 13-15 | 16 字节成对、预取（prefetch）、非对齐/字节反转访存；**不复制 ARM 的 pre/post-index 全家桶** |
| BRANCH | funct 14-15 | FP 融合比较分支（可选）、条件寄存器组合分支 |
| SYSTEM | CSR funct3 3-7；SYS/T-U funct3 3-7 | 原子 CSR、宽 CSR 访问；特权指令（mret/sret）、虚拟化（hlv/hsv）、调试、cache/TLB 维护、更多系统操作 |
| **class 7** | 整类 1024 槽 | **扩展指令族**：批量内存（memcpy/memset/fill）、加密扩展、指针认证/内存标记、DSP 辅助、复数/矩阵标量辅助、多核同步、性能计数器、陷阱/中断控制等 |
| **64 位空间** | 全部 | 向量/矩阵/SIMD、矩阵乘、fp8/int8 向量运算（RISC-V V/Zv 类比）、协处理器接口 |

## 4. 容量校验

| 预留位置 | 槽位数 | 可容纳的扩展族 |
|---|---|---|
| R3 整数 group 0-5 预留 | 约 119 | 位域/乘法/索引/原子扩展（每族 10-30 条，可容纳 4-8 族） |
| R3 整数 group 6-7 | 64 | 打包 SIMD + 加密/位扩展（每族 32 条） |
| R3 FP 预留 | 约 227 | FP 舍入/新运算/新转换（可容纳 5-10 族） |
| LOAD/STORE + BRANCH 预留 | 5 | 访存/分支扩展 |
| SYSTEM 预留 | 10 | 特权/虚拟化/调试约 100+ 条（配合 class 7） |
| class 7 | 1024 | 约 10 个扩展族 × 最多 64 条 = 640，余量 384 |
| 64 位空间 | 2^58+ | 向量/矩阵，无上限压力 |

结论：**覆盖上面列出的所有指令族是够的**；最紧的是 class 7（1024 槽），但它对应“标量杂项/特权”，不会像向量那样膨胀。

## 5. 与 ARM 的负荷对比（为什么不做那么多 load/store）

- ARM 的 load/store 变体（imm12/imm9/寄存器偏移/前索引/后索引/字面量/独占/成对/SIMD）服务于：高频访存、紧凑循环、SIMD 数据搬运；ARM 的编码空间（分层位域）能容纳这些；
- RM 的场景：编译器生成“基址+常量偏移”与“基址+寄存器索引”（已有），成对（ldp/stp）与单条原子（AMO/CAS）覆盖同步；统一寄存器下无 FP/SIMD 专用访存；
- 因此 RM 只保留必要形式，把“缩放索引/非对齐/预取/批量”放在预留（R3 group3 预留 + LOAD/STORE funct 13-15 + class 7），用的时候再加，避免一开始就背 ARM 那样的编码复杂度。

## 6. 参考链接

- RISC-V 非特权 ISA（编码与扩展章节）：https://riscv.github.io/riscv-unified-db/manual/html/isa/isa_20240411/chapters/rv-32-64g.html
- RISC-V 非特权手册（指令编码空间附录）：https://lists.riscv.org/g/sig-documentation/attachment/499/0/riscv-unprivileged.pdf
- ARM 架构参考手册（A64 编码/扩展）：https://developer.arm.com/documentation
- MIPS32/64 架构手册（DSP ASE）：https://www.mips.com/products/architectures/
- PowerPC/AltiVec 编程环境手册：https://www.nxp.com/docs/en/reference-manual/ALTIVECPEM.pdf
- x86-64 指令集参考（Intel SDM）：https://www.intel.com/sdm
