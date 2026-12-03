> **已被取代**：最终方案见 [RM-编码v2-分组细则.md](RM-编码v2-分组细则.md) 与 [RM-编码分配规范.md](RM-编码分配规范.md)。本文件保留为早期讨论记录。

# RM 编码 v2 分配草案（bit0 分类 + 格式类 major + funct 子操作码）

> 状态：草案（2026-12-03，用户确认走路线 A）
> 修订（v2.1，用户确认）：**浮点 load/store 全部移除**（统一寄存器下它就是整数 load/store）；
> **fmv.* 移除**（统一寄存器下就是 mv）；**非标量 major 一律不分配**，全部奇数 major 整块预留，
> 向量方案后续单独设计（与标量编码解耦）。
>
> 目标：**bit0 = 0 标量指令，bit0 = 1 非标量（将来定义，当前只预留）**；
> major opcode 按“格式类 + 功能块”压缩；子操作码放 funct，遵循《RM 编码分配规范》的整块/连续/成对/对称规则。

---

## 1. 分类规则

- 指令字 bit0（即 major[0]）：
  - **0 = 标量指令**（整数、标量 FP、CSR、分支、访存……）
  - **1 = 非标量指令**（向量、协处理器扩展）
- 标量 major 全部为偶数：0x00, 0x02, ..., 0x7E（64 个槽）
- 非标量 major 全部为奇数：0x01, 0x03, ..., 0x7F（64 个槽）
- 同一格式类用一个 major，具体操作放 funct 字段（7 位，127 个操作位）。

---

## 2. 标量 major 分配（偶数）

| major | 格式类 / 功能块 | funct 分配 |
|---|---|---|
| 0x00 | R 型整数 ALU | 0 add, 1 sub, 2 mul, 3 div, 4 rem, 5 min, 6 max, 7 sll, 8 srl, 9 sra, 0x0A and, 0x0B or, 0x0C xor, 0x0D nor, 0x0E slt, 0x0F sltu |
| 0x02 | R 型位操作/字节操作 | 0 clz, 1 ctz, 2 cpop, 3 rev8, 4 rev16, 5 rol, 6 ror, 7 andn, 8 orn, 9 xnor, 0x0A sextb, 0x0B sexth, 0x0C zextb, 0x0D zexth, 0x0E orcb |
| 0x04 | R 型一元/伪操作 | 0 mv, 1 neg, 2 not, 3 sltz, 4 sgtz, 5 seqz, 6 snez |
| 0x06 | 条件执行 | 0 csel, 1 cmov |
| 0x08 | 系统 | 0 ecall, 1 ebreak, 2 wfi, 3 fence, 4 fence.i, 5 pause, 6 rdcycle, 7 rdtime |
| 0x0A | 索引 load（register+register） | 0 lbx, 1 lbux, 2 lhx, 3 lhux, 4 lwx, 5 lwux, 6 ldx |
| 0x0C | 索引 store | 0 sbx, 1 shx, 2 swx, 3 sdx |
| 0x0E | AMO（宽度位 = funct bit0，0=d, 1=w） | 0/1 amoadd, 2/3 amoswap, 4/5 amoand, 6/7 amoor, 8/9 amoxor, 0x0A/0x0B amomin, 0x0C/0x0D amomax, 0x0E/0x0F amominu, 0x10/0x11 amomaxu |
| 0x10 | CAS | 0 cas.d, 1 cas.w |
| 0x12 | 成对 load/store | 0 ldp, 1 stp |
| 0x14 | FP 算术 s | 0 add, 1 sub, 2 mul, 3 div, 4 min, 5 max, 6 sgnj, 7 sgnjn, 8 sgnjx, 9 sqrt |
| 0x16 | FP 算术 d | 同上 |
| 0x18 | FP 算术 h | 同上 |
| 0x1A | FP 算术 bf | 同上 |
| 0x1C | FP 算术 e4m3 | 同上 |
| 0x1E | FP 算术 e5m2 | 同上 |
| 0x20 | FP 算术 ue5m3 | 同上 |
| 0x22 | FP FMA s | 0 fma, 1 fms, 2 fnma, 3 fnms |
| 0x24 | FP FMA d | 同上 |
| 0x26 | FP FMA h | 同上 |
| 0x28 | FP FMA bf | 同上 |
| 0x2A | FP FMA e4m3 | 同上 |
| 0x2C | FP FMA e5m2 | 同上 |
| 0x2E | FP FMA ue5m3 | 同上 |
| 0x30 | FP 比较 | funct = (fmt << 4) | cond；cond: 0 eq, 1 ne, 2 lt, 3 ge, 4 gt, 5 le, 6 ltu, 7 geu, 8 gtu, 9 leu |
| 0x32 | FP↔FP 转换 | funct = (srcfmt << 3) | dstfmt |
| 0x34 | 整数↔FP 转换 | funct = (fmt << 2) | kind；kind: 0 i→f(signed), 1 i→f(unsigned), 2 f→i(signed), 3 f→i(unsigned)；signed/unsigned 成对 |
| 0x38 | I 型 ALU 立即数 | 0 addi, 1 andi, 2 ori, 3 xori, 4 slti, 5 sltiu, 6 addiw, 7 slli, 8 srli, 9 srai, 0x0A cseli |
| 0x3A | load 立即数偏移 | 0 lb, 1 lbu, 2 lh, 3 lhu, 4 lw, 5 lwu, 6 ld |
| 0x3C | store 立即数偏移 | 0 sb, 1 sh, 2 sw, 3 sd |
| 0x3E | CSR | 0 csrrw, 1 csrrs, 2 csrrc, 3 csrrwi, 4 csrrsi, 5 csrrci |
| 0x44 | fcsr | 0 frcsr, 1 fscsr, 2 frrm, 3 frflags |
| 0x46 | B2 条件分支 | 0 beq, 1 bne, 2 blt, 3 bge, 4 bgt, 5 ble, 6 bltu, 7 bgeu, 8 bgtu, 9 bleu, 0x0A jirl |
| 0x48 | B1 单寄存器分支 | 0 beqz, 1 bnez, 2 bltz, 3 bgez, 4 blez, 5 bgtz, 6 jr, 7 ret |
| 0x4A | J 跳转 | 0 b, 1 bl |
| 0x4C | BT 位测试分支 | 0 tbz, 1 tbnz |
| 0x4E | U 型 | 0 lu12i, 1 auipc |
| 0x50 | MZ 立即数装载 | 0 movz, 1 movk |
| 0x52-0x7E | **预留（标量整块）** | — |

> 注：删除 FP load/store 与 fmv 后本表出现编号空缺（原 0x40/0x42/0x36），最终 v2 定稿时会整块重排紧凑编号；本草案的 major 号是**分配顺序占位**，不是最终值。

说明：
- 偶数 major 共 64 个，本表用掉 0x00-0x50 共 41 个，剩 23 个（0x52-0x7E）整块预留。
- 所有“一操作一 major”的历史用法收拢为“一格式类一 major + funct”，这是能腾出分类位的前提。

---

## 2.1 为什么移除浮点 load/store 与 fmv

统一寄存器（ADR-001）下，FP 值与整数共用 r0-r63，**load/store 只是位搬运**，与整数访存没有区别：

| 需要的操作 | v1（旧） | v2（统一后） |
|---|---|---|
| 读 f64 | fld | ld（64 位） |
| 读 f32（零扩展规范） | flw | lwu（32 位零扩展；f32 高位为 0） |
| 读 f16/bf16 | flh | lhu |
| 读 fp8 | flb8 | lbu |
| 写 f64 | fsd | sd |
| 写 f32 | fsw | sw |
| 写 f16/bf16 | fsh | sh |
| 写 fp8 | fsb8 | sb |
| FP 寄存器间搬移 | fmv.x.d / fmv.d.x 等 | mv（整数寄存器搬移） |

因此 v2 **删除 flb8/flh/flw/fld、fsb8/fsh/fsw/fsd 与全部 fmv.***；汇编器可把旧助记符作为**别名**（fld→ld、fsw→sw、fmv.d.x→mv）保留，不占编码。这样 ABI/上下文也更简单：FP 没有独立的内存访问语义。

## 3. 非标量 major（奇数）

**本阶段不分配任何非标量 major。**

- 所有奇数 major（0x01, 0x03, ..., 0x7F，共 64 个）全部整块预留；
- 向量/协处理器的编码方案后续单独设计，届时再按 bit0=1 的空间分配；
- 标量指令集不依赖向量编码的任何细节，二者只通过 bit0 分类位解耦。

## 4. 字段布局约定

- major[6:0]：bits 6:0（bit0 分类位）。
- funct 字段位置按格式类固定，例如 R3 型 funct[13:7]、I 型 funct 放原 imm 位置高位等；同一格式类内一致。
- 6 位寄存器字段不变（64 统一寄存器）。
- 分支偏移、立即数字段沿用现有格式定义。

---

## 5. 迁移清单（v2）

1. **编码表**：用映射脚本把当前 RM-Test-Vectors.csv 的 416 条按本草案重写为 v2（major/funct 全变）；
2. **LLVM TableGen**：由新 CSV 重新生成 RMInstrInfo.td；
3. **汇编器**：把 asm.mjs 的手写助记符表改为从 CSV 生成的 JSON 表（消除手工维护，避免再次漂移）；
4. **模拟器**：C++/JS 的 decode switch 按新 major/funct 重写（脚本辅助生成）；
5. **测试**：416 条编码/反汇编往返、三基准、LLVM MC/CodeGen 全部回归；
6. **文档**：ISA 手册编码章节、编码表、本规范（v2 定稿版）；
7. **规范**：把 bit0 分类、偶数/奇数 major、funct 对称表写入《RM 编码分配规范》v2。

---

## 6. 风险与对策

| 风险 | 对策 |
|---|---|
| 模拟器 decode 重写量大 | 由 CSV 生成 C++ 解码表/switch 片段，减少手写 |
| 汇编器表与硬件漂移 | asm.mjs 改为读取生成 JSON（单一数据源 = CSV） |
| 历史测试失效 | 测试向量由脚本一并重写，回归全绿才合入 |
| 与 LLVM MC 交互 | 先改 CSV→生成 td→llvm-mc 416 通过，再改模拟器 |

---

## 7. 决策点（需要确认）

1. 标量 major 用偶数、非标量用奇数（bit0=0/1）——本草案采用；
2. funct 字段位置：是否统一“R3/CSEL/CSELI 用 funct[13:7]，I 型把 funct 放在 imm 高 7 位”；
3. 是否把 ret/jr/jirl 收进 B1/B2 块（本草案已收进）；
4. 向量是否只用 0x01-0x0F 奇数块（本草案是），其余奇数 major 整块预留。
