# RM 指令编码分配规则：现状分析与规范化建议

> 日期：2026-12-03　状态：分析（未改编码）
> 问题：RM 的 opcode 分配有没有规则？RISC-V 是怎么做的，是随便放的吗？

---

## 一、RISC-V 不是随便放，它有成文规则

RISC-V 的 32 位指令低 2 位固定为 11（用于区分 16 位压缩指令），其余 5 位 + 高 25 位按**功能类别**系统分配。官方编码表（节选）：

| major opcode | 用途 |
|---|---|
| 0000011 | LOAD（整数） |
| 0000111 | LOAD-FP |
| 0001011 | custom-0 |
| 0001111 | MISC-MEM（fence 等） |
| 0010011 | OP-IMM（addi/andi/ori/xori/slti/sltiu/slli/srli/srai） |
| 0010111 | AUIPC |
| 0011011 | OP-IMM-32（addiw/slliw/...） |
| 0100011 | STORE |
| 0100111 | STORE-FP |
| 0101011 | custom-1 |
| 0101111 | AMO |
| 0110011 | OP（add/sub/and/or/xor/sll/srl/sra/slt/sltu/mul/div...） |
| 0110111 | LUI |
| 0111011 | OP-32（addw/subw/...） |
| 1011011 | custom-2 |
| 1100011 | BRANCH |
| 1100111 | JALR |
| 1101111 | JAL |
| 1110011 | SYSTEM |
| 1111011 | custom-3 |

子字段也按规则：
- **funct3 按操作类型**：BRANCH 的 000=beq、001=bne、100=blt、101=bge、110=bltu、111=bgeu；LOAD 的 000=lb、001=lh、010=lw、100=lbu、101=lhu；STORE 的 000=sb、001=sh、010=sw。
- **funct7 按功能组**：OP 的 0000000 基础、0100000 替代（sub/sra）、0000001=M 扩展；OP-FP 的 funct7 直接编码运算组（0000000=fadd、0000100=fsub、0001000=fmul、0001100=fdiv、0101100=fsqrt、0010000=fsgnj、0010100=fmin/fmax、0100000/0100001=fcvt、1010000=fcmp、1110000=fmv/fclass），格式（S/D/H）放在 bits[26:25]。
- **分配原则**（RISC-V 手册与 Opcode 规范）：按格式/功能整块分配；同族指令尽量连续；预留整块空间给未来扩展；自定义指令集中在 custom-0..3；不要零散占坑导致碎片化。

结论：RISC-V 的 opcode 是**规则化+文档化**的，不是随便放。

---

## 二、RM 现状：大部分有规则，但有几处历史遗留的不规则

RM 是 7 位 major（0x00–0x7F）。按 RM-Test-Vectors.csv 统计（416 条）实际分布：

### 2.1 有规则的部分

| major 区间 | 内容 | 规则性 |
|---|---|---|
| 0x00 | 基础 R 型 ALU（add/sub/and/or/xor/nor/sll/srl/sra/slt/sltu/mul/mulh/div/rem/addw...） | ✅ 格式类= R，funct 连续 |
| 0x01 | 位操作 R 型（clz/ctz/cpop/rev8/rol/ror/andn/orn/xnor/min/max...） | ✅ |
| 0x02 | 一元 R 型伪操作（mv/neg/not/sltz/sgtz/seqz/snez） | ✅ |
| 0x03 | 条件执行（csel/cmov） | ✅ |
| 0x04 | 系统（ecall/ebreak/wfi/fence/fence.i/pause/rdcycle/rdtime） | ✅ funct 连续 |
| 0x05 / 0x06 | 索引 load / 索引 store | ✅ 成对 |
| 0x07 / 0x08 | AMO / CAS | ⚠️ 规则见下 |
| 0x09 / 0x0A | ldp / stp（P 格式成对） | ✅ 但放在 R 区（格式混排） |
| 0x0B–0x11 | FP 算术，每种格式一个 major（s,d,h,bf,e4m3,e5m2,ue5m3） | ✅ 格式顺序固定 |
| 0x12–0x15 | FP FMA，格式 s/d/h/bf | ⚠️ 缺 fp8 三种格式的 FMA |
| 0x16 | FP 比较（funct 里带格式） | ✅ |
| 0x17 / 0x18 / 0x19 | fcvt(fp↔fp) / fcvt(int↔fp) / fmv+fclass | ✅ |
| 0x2E–0x34 | I 型 ALU（addi/andi/ori/xori/slti/sltiu/addiw） | ✅ 连续 |
| 0x35–0x3B | 整数 load（lb/lbu/lh/lhu/lw/lwu/ld） | ✅ 连续，宽度顺序固定 |
| 0x3C–0x3F | 整数 store（sb/sh/sw/sd） | ✅ 连续 |
| 0x40–0x45 | CSR（csrrw/csrrs/csrrc/csrrwi/csrrsi/csrrci） | ✅ 连续 |
| 0x46–0x4D | FP load/store（flb8/flh/flw/fld、fsb8/fsh/fsw/fsd） | ✅ 成对 |
| 0x4E–0x52 | fcsr（frcsr/fscsr/frrm/frflags/fscsr 类） | ✅ |
| 0x58–0x61 | B2 条件分支（beq/bne/blt/bge/bltu/bgeu/bgt/ble/bgtu/bleu） | ⚠️ 顺序见下 |
| 0x62–0x67 | B1 单寄存器分支（beqz/bnez/bltz/bgez/blez/bgtz） | ✅ |
| 0x68–0x69 / 0x6A–0x6B | J 型（b/bl）/ （jirl/jr，格式实为 B2/B1） | ⚠️ 格式混排 |
| 0x6C–0x6D | BT（tbz/tbnz） | ✅ |
| 0x6E–0x6F | U 型（lu12i/auipc） | ✅ |
| 0x70–0x71 | MZ（movz/movk） | ✅ |
| 0x72 | ret（B1 特例） | ⚠️ 单独占一个 major |
| **0x78–0x7F** | **向量逃逸区（已预留）** | 预留 |

### 2.2 需要指出的不规则点

1. **B2 条件分支顺序**：0x58–0x5D 是 (eq,ne,lt,ge,ltu,geu)，但 0x5E–0x61 是 (gt,le,gtu,leu) —— 有符号/无符号对没有相邻（gt 与 gtu 隔了 le/leu）。建议后续统一为成对顺序。
2. **jirl/jr 放进了 J 型块**（0x6A/0x6B）：jirl 实际是 B2 格式、jr 是 B1 格式，导致“major=格式类”的规则被破坏。ret 单独占 0x72 也是同类问题（B1 特例）。
3. **AMO 与 CAS 的宽度编码不一致**：AMO 用 funct 的低位交替 d/w（0x00=amoadd.d, 0x01=amoadd.w），CAS 用 0x00/0x10 表示 d/w —— 两种宽度编码方式混用。
4. **FP FMA 缺 fp8**：算术块（0x10/0x11）有 e5m2/ue5m3，但 FMA 块（0x12–0x15）只有 s/d/h/bf，没有 fp8 FMA。
5. **格式混排**：ldp/stp（P 格式）放在 0x09/0x0A 的 R 区；ret（B1）在 0x72。
6. **未使用 major 的分布**：0x1A–0x2D（20 个）、0x53–0x57（5 个）、0x73–0x77（5 个）是空的，加上 0x78–0x7F 向量预留。空位不少，但分配没有“整块预留”文档化。

---

## 三、建议：先定一份“编码分配规则”，再动向量扩展

### 3.1 规则（建议写成规范文档，作为 ISA 手册附录）

1. **格式类决定 major 块**：R 型、I 型、B1、B2、J、BT、U、MZ、P、SYS 各自落在连续 major 区；不允许格式混排。
2. **功能块连续**：同一功能族（整数 ALU、位操作、load、store、分支、CSR、FP 算术……）占连续 major 或连续 funct 子块。
3. **成对性**：signed/unsigned、d/w、load/store、rd/写回变体尽量成对相邻；宽度编码选择一种统一约定（建议：宽度放 funct 的固定位，如 bit0=d/w，全表一致）。
4. **FP 格式顺序固定**：s(0), d(1), h(2), bf(3), e4m3(4), e5m2(5), ue5m3(6)；FP 算术/FMA/比较/转换都按同一顺序映射，不跳格式。
5. **整块预留**：未分配 major 必须以整块形式保留（记入分配表），不零散插新指令；每新增指令族从预留块整取。
6. **向量逃逸区**：0x78–0x7F 归向量指令集；向量内部再按“格式/功能”规则二次分配（主操作码/子操作码/长度字段），与标量编码规则互不干扰。
7. **兼容策略**：已发布/已实现的编码尽量不改；需要规则化时用“新增规则 + 遗留例外清单”的方式，避免推翻 416 条测试向量与工具链。

### 3.2 建议的修正清单（按风险排序）

| 问题 | 建议 | 是否破坏兼容 |
|---|---|---|
| B2 条件顺序 | 新规则定为 (eq,ne,lt,ge,gt,le,ltu,geu,gtu,leu)；旧编码保留，文档标注 | 否（新增） |
| jirl/jr/ret 格式混排 | 文档“遗留例外”；未来重排时迁移 | 改会破坏 |
| AMO/CAS 宽度编码 | 统一到“宽度位”约定；旧编码冻结 | 改会破坏 |
| FP FMA 缺 fp8 | 在 0x1A 起或 FMA 块扩展 fp8 FMA（按格式顺序） | 否（新增） |
| 空的 major 区 | 在分配表中写成整块预留（整数 I 型扩展、系统、向量辅助等） | 否 |
| 向量区 0x78–0x7F | 先写向量编码框架（opcode 子字段分配），再做指令 | 否 |

### 3.3 结论

- **RISC-V 不是随便放**：它有成文的 major/funct 分配规则和整块预留原则。
- **RM 大部分是有规则的**（0x2E–0x52 的 I 型/load/store/CSR 非常规整；FP 按格式分 major 也很规整），但存在上面列出的几处历史不规则。
- 建议：**先写一份《RM 编码分配规则》规范 + 完整分配表**（把空位、预留、遗留例外都列清楚），作为今后所有扩展（尤其是向量和特权级）的硬约束；已有 416 条编码不轻易改动，规则化通过“新增指令按规则 + 遗留例外清单”实现。

---

## 四、附：RM major 分配速查（现状）

| 区段 | 用途 |
|---|---|
| 0x00–0x0A | R 型寄存器类（ALU/位操作/伪/条件/系统/索引访存/AMO/CAS/lp/stp） |
| 0x0B–0x19 | FP 寄存器类（算术、FMA、比较、转换、搬移/分类） |
| 0x1A–0x2D | **空闲（建议整块预留）** |
| 0x2E–0x34 | I 型 ALU |
| 0x35–0x3B | 整数 load |
| 0x3C–0x3F | 整数 store |
| 0x40–0x45 | CSR |
| 0x46–0x4D | FP load/store |
| 0x4E–0x52 | fcsr |
| 0x53–0x57 | **空闲（建议整块预留）** |
| 0x58–0x67 | 条件分支（B2/B1） |
| 0x68–0x6D | 跳转/位测试（J/BT，含遗留 jirl/jr） |
| 0x6E–0x6F | U 型 |
| 0x70–0x72 | MZ + ret |
| 0x73–0x77 | **空闲（建议整块预留）** |
| 0x78–0x7F | **向量逃逸区（预留）** |
