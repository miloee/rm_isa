# RM 指令编码分配规范（v2.0）

> 状态：**v2.0 规范**（2026-12-03 更新，取代 v1.0）
> 详细 major/funct 分配表见 [RM-编码v2-分组细则.md](RM-编码v2-分组细则.md)。

## 0. 规范性用语

- **必须（MUST）**：强制要求。
- **应当（SHOULD）**：推荐，除非有书面例外。
- **可以（MAY）**：可选。

## 1. 编码空间与分类

1. RM 指令 32 位定长。
2. **bit0 为指令长度/类别位**：
3. major opcode = bits[6:0]（7 位）：
   - 32 位标量指令 major[6:0] 的 bit0 恒为 0，因此 class = major[6:1]（64 个类，每类 1 个 major 槽，即偶数 major 0x00–0x7E）；
   - 64 位指令（bit0=1）共 64 位编码空间，其内部方案由扩展自行定义，当前全部预留。
4. 寄存器字段 6 位，64 个统一寄存器（ADR-001）；标量与标量 FP 共用。
5. 格式类占一个 major，具体操作放 **funct 子操作码**（位置按格式类固定，见分组细则第 4 节）。

## 2. 分配原则（MUST）

- **R1 整块分配**：每个指令族占用连续 major 区块。
- **R2 同族连续**：同功能族连续占块，块内顺序固定。
- **R3 成对相邻**：signed/unsigned、宽度（b/h/w/d）、load/store、fma/fms/fnma/fnms 相邻。
- **R4 类型对称**：同一操作在整数/FP/（将来）向量下使用同一子操作码（ADD=0x00、SUB=0x01…，见分组细则对称表）。
- **R5 格式顺序固定**：FP 格式顺序 s, d, h, bf, e4m3, e5m2, ue5m3。
- **R6 整块预留**：未分配 major 整块保留并登记用途，不得零散占用。
- **R7 不碎片化**：同功能族不得拆到多个 major 块。
- **R8 文档先行**：新增前先查表、分配编号、写规范与测试向量。
- **R9 长度/类别位不可挪用**：bit0 是长度位（0=32 位标量，1=64 位扩展）；任何 32 位标量指令不得把 bit0 置 1；64 位指令空间未定义前不得分配。
- **R10 统一访存**：FP 值使用整数 load/store（lbu/lhu/lwu/ld、sb/sh/sw/sd），不设 FP 专用访存指令；
  FP 位搬移使用整数 mv，不设 fmv。
- **R11 伪指令不占编码**：语义完全可由现有指令展开的助记符必须做成汇编伪指令；当前名单见第 4 节。
- **R12 跳转命名 RISC-V 风格**：直接跳 j/jal、间接跳 jalr/jr、返回 ret（均为 jal/jalr 的伪指令）；与零比较分支用 beqz/bnez/bltz/bgez/blez/bgtz。
- **R13 跳转类 rd=0 规则**：JAL/JALR 的 rd 字段为 0 表示不写目的寄存器（不链接）；这是"无恒零寄存器"下的 RISC-V 等价做法，仅对跳转指令生效。
- **R14 分支松弛**：BRANCH/BT 的偏移只有 ±2KB，实现必须支持分支松弛（超范围合成 "反向分支 + JAL" 长跳序列）；汇编器/链接器/编译器都要实现。

## 3. major 区块总览（v2）

| major（32 位标量，偶数） | 用途 |
|---|---|
| 0x00-0x12 | R 型整数/位操作/一元/条件/系统/索引访存/AMO/CAS/成对访存 |
| 0x14-0x20 | FP 算术（7 格式，每格式一个 major） |
| 0x22-0x2E | FP FMA（7 格式） |
| 0x30-0x36 | FP 比较 / FP 转换 / 整数↔FP 转换 / FP 分类 |
| 0x38-0x3E | I 型 ALU 立即数 / CSELI / load / store |
| 0x40-0x4A | CSR（6 个 major） |
| 0x1E | BRANCH：条件分支（funct3 六个条件，off10，±2KB，需松弛） |
| 0x20 | BRANCH-Z：与 0 比较分支（funct3，off16，±128KB） |
| 0x22 | JAL：rd + off19（±2MB）；j/call 为伪指令 |
| 0x24 | JALR：rd + rs1 + imm13；jr/ret 为伪指令 |
| 0x26 | BT：tbz/tbnz（funct3，off10，需松弛） |
| 0x28 | SYS：系统指令 |
| 0x2A-0x30 | U：lu12i/auipc；MZ：movz/movk |
| 0x32-0x7E | 类 25-63：按族备用 + 纯预留 |
| bit0=1（64 位指令） | **整块预留（向量/协处理器，方案后续单独设计）** |

## 4. 伪指令（不占编码，MUST 由汇编器展开）

| 伪指令 | 展开 | 说明 |
|---|---|---|
| bgt rs1,rs2,off | blt rs2,rs1,off | 整数比较 a>b ⇔ b<a，完全等价 |
| ble rs1,rs2,off | bge rs2,rs1,off | 完全等价 |
| bgtu / bleu | bltu / bgeu（交换） | 完全等价 |
| call sym | jal sym | 语义等价；范围受 J 限制（±64MB），超范围汇编器必须报错 |
| jr rs | jr rs, 0 | 完全等价 |
| ret | jr ra, 0 | 完全等价；v2 删除独立 RET 编码 |
| b / bl / jirl | j / jal / jalr | 旧名别名，迁移期保留，之后删除 |
| jr ra | jalr r0, ra, 0 | 返回（ret 的展开形式） |
| fld/fsw/... | ld/sw/... | 旧 FP 访存助记符作别名 |
| fmv.* | mv | 旧 FP 搬移助记符作别名 |

## 5. 变体编码规则（MUST）

1. 类型/格式由 major 或高位子字段区分，不占低位变体位。
2. 宽度变体统一宽度位（建议 funct bit0：0=d/w 中较宽，1=较窄；全表一致，AMO 已采用）。
3. 符号变体统一符号位（建议 funct bit1：0=signed，1=unsigned）。
4. 比较顺序：eq, ne, lt, ge, gt, le, ltu, geu, gtu, leu（成对相邻）。
5. 转换操作按格式编号顺序排列。

## 6. 预留块登记

- 标量 0x6A-0x7E（11 个）：整数/系统/跳转扩展，含可选的融合 FP 比较分支（暂不加）。
- 64 位指令空间（bit0=1）：全部预留，等向量方案定稿后按 64 位长度自行定义编码；
  标量 32 位指令集不依赖其细节。

## 7. 迁移到 v2 的清单

1. 映射脚本重写 CSV（416 条 → v2 约 398 条：移除 8 条 FP 访存、6 条 fmv、4 条 bgt 系列，ret 改伪指令）；
2. 由 CSV 重新生成 LLVM TableGen；
3. asm.mjs 改为读取 CSV 生成的 JSON（单一数据源）；
4. C++/JS 模拟器 decode 重写；
5. 回归：编码/往返、三基准、LLVM MC/CodeGen；
6. ISA 手册编码章节更新。

## 8. 与 v1 的差异（变更记录）

- 新增 bit0 长度/类别位（0=32 位标量，1=64 位扩展）与 64 类 × 1 major 网格（R9）；不设 16 位压缩；
- major 从“一操作一 major”压缩为“一格式类一 major + funct”；
- 移除 FP load/store 与 fmv（R10），统一用整数访存/mv；
- bgt/ble/bgtu/bleu 改为伪指令（交换操作数）；
- ret 改为伪指令（jr ra,0），删除独立编码；
- 跳转命名改为 RISC-V 风格（j/jal/jalr/jr/ret）；
- 非标量 major 全部保留、不分配（旧 0x78-0x7F 向量区规定作废）。
