# RM 编码规范 v1.0

> 版本：**v1.0**（2026-12-03 定稿，取代此前所有编码草案/讨论稿）
> 适用：RM 32 位标量指令集；64 位扩展（向量/协处理器）仅预留空间，本规范不定义。

## 1. 编码空间

1. 指令 32 位定长（标量）；不设 16 位压缩指令。
2. **bit0 = 指令长度**：
   - **0 = 32 位标量指令**（本规范定义的全部指令）；
   - **1 = 64 位指令**（向量/协处理器等扩展，共 64 位编码空间，方案另行设计）。
3. 32 位标量：**class = bits[3:1]**（3 位，8 个类）；**payload = bits[31:4]**（28 位）。
4. 寄存器字段 6 位，64 个统一寄存器（ADR-001：整数/标量浮点共用，无类型）。
5. 类内用 funct/subop 子编码区分具体操作（规则见各类）。

## 2. 类表（8 个类：7 已用 + 1 预留）

| class | major（32 位标量） | 类名 | payload 28 位布局 | 内容 |
|---|---|---|---|---|
| 0 | 0x00 | **R3 整数** | rd[31:26], rs1[25:20], rs2[19:14], funct10[13:4] | 整数 ALU、位操作、一元/伪、索引访存、AMO、CAS（69 个） |
| 1 | 0x02 | **R3 FP** | rd[31:26], rs1[25:20], rs2[19:14], funct10[13:4] | FP 算术、FMA、比较、转换、fclass（137 个） |
| 2 | 0x04 | **ALU/CSEL** | rd[31:26], rs1[25:20], subop1[19], 15 位 | subop0 I-ALU（funct4+imm11）；subop1 CSEL/CMOV/CSELI |
| 3 | 0x06 | **LOAD/STORE** | rd[31:26], rs1[25:20], funct4[19:16], imm12[15:4] | load（lb…ldp）、store（sb…stp），立即数按访问大小缩放 |
| 4 | 0x08 | **SYSTEM** | rd[31:26], subop1[25], 21 位 | subop0 CSR（rs1 6+funct3+csr12）；subop1 SYS/T-U（funct3+imm18） |
| 5 | 0x0A | **BRANCH** | rs1[31:26], rs2[25:20], funct4[19:16], off12[15:4] | 条件分支、零比较分支、位测试分支 |
| 6 | 0x0C | **JAL/JALR** | rd[31:26], subop1[25], 21 位 | subop0 JAL（off21）；subop1 JALR（rs1 6+imm15） |
| 7 | 0x0E | **预留** | — | 未来扩展（新格式） |

## 3. 各类明细

### 3.1 class 0：R3 整数（funct10）

| funct | 指令 | funct | 指令 |
|---|---|---|---|
| 0x000 | add | 0x001 | sub |
| 0x002 | mul | 0x003 | div |
| 0x004 | rem | 0x005 | min |
| 0x006 | max | 0x007 | sll |
| 0x008 | srl | 0x009 | sra |
| 0x00A | and | 0x00B | or |
| 0x00C | xor | 0x00D | nor |
| 0x00E | slt | 0x00F | sltu |
| 0x010 | clz | 0x011 | ctz |
| 0x012 | cpop | 0x013 | rev8 |
| 0x014 | rev16 | 0x015 | rol |
| 0x016 | ror | 0x017 | andn |
| 0x018 | orn | 0x019 | xnor |
| 0x01A | sextb | 0x01B | sexth |
| 0x01C | zextb | 0x01D | zexth |
| 0x01E | orcb | 0x01F | mv |
| 0x020 | neg | 0x021 | not |
| 0x022 | sltz | 0x023 | sgtz |
| 0x024 | seqz | 0x025 | snez |
| 0x030-0x03F | 索引 load/store（lbx…sdx） | 0x040-0x05F | AMO（宽度位=bit0） |
| 0x060-0x061 | CAS | 0x062-0x063 | ldp/stp |
| 0x100-0x3FF | 预留（同格式扩展） | — | — |

### 3.2 class 1：R3 FP（funct10）

- funct10 = group(2)<<8 | sub(8)：
  - group 0（0x000-0x0FF）：FP 算术；sub = fmt(2)<<6 | op(6)；fmt：0 h、1 bf、2 s、3 d；op：0 add,1 sub,2 mul,3 div,4 min,5 max,6 sgnj,7 sgnjn,8 sgnjx,9 sqrt
  - group 1（0x100-0x1FF）：FP FMA；sub = fmt(2)<<6 | op(6)；op：0 fmadd,1 fmsub,2 fnmadd,3 fnmsub
  - group 2（0x200-0x2FF）：FP 比较；sub = fmt(2)<<6 | cond(6)；cond：0 feq,1 flt,2 fle（fne/fgt/fge 为伪指令）
  - group 3（0x300-0x3FF）：FP 转换/分类；sub：0-63 fp↔fp（src3<<3|dst3，格式 s=0,d=1,h=2,bf=3,e4m3=4,e5m2=5,ue5m3=6）；64-79 int↔fp（fmt2<<2|kind2）；80-83 fclass（h/bf/s/d）
- e4m3/e5m2/ue5m3 只有转换（量化/反量化），无算术/FMA/比较。

### 3.3 class 2：ALU/CSEL

| subop | 布局 | 内容 |
|---|---|---|
| 0 | funct4[18:15] + imm11[14:4] | addi, andi, ori, xori, slti, sltiu, addiw, slli, srli, srai（funct 0-9，10-15 预留） |
| 1 | funct4[18:15] + 14 位 | funct 0 csel（rs2 6+cr4），1 cmov，2 cseli（imm7+cr4） |

### 3.4 class 3：LOAD/STORE（funct4 + imm12，缩放）

| funct | 指令 | 缩放 |
|---|---|---|
| 0 | lb | ×1 |
| 1 | lbu | ×1 |
| 2 | lh | ×2 |
| 3 | lhu | ×2 |
| 4 | lw | ×4 |
| 5 | lwu | ×4 |
| 6 | ld | ×8 |
| 7 | ldp（rd 偶数，成对） | ×8 |
| 8 | sb | ×1 |
| 9 | sh | ×2 |
| 10 | sw | ×4 |
| 11 | sd | ×8 |
| 12 | stp | ×8 |
| 13-15 | 预留 | — |

范围：lb ±2KB、lh ±4KB、lw/ld ±8KB、ldp ±16KB；store 同理（imm12 最大 ±16KB）。

### 3.5 class 4：SYSTEM

| subop | 布局 | 内容 |
|---|---|---|
| 0 | rs1 6 + funct3 3 + csr12 12 | CSR：csrrw, csrrs, csrrc, csrrwi, csrrsi, csrrci（funct3 0-5）；4096 个 CSR |
| 1 | funct3 3 + imm18 18 | 0 lu12i（imm18<<12，±512MB）、1 auipc（PC 相对）、2 SYS（imm18=系统操作：0 ecall,1 ebreak,2 wfi,3 fence,4 fence.i,5 pause,6 rdcycle,7 rdtime） |

### 3.6 class 5：BRANCH（funct4 + off12，±8KB）

| funct | 指令 | 说明 |
|---|---|---|
| 0-5 | beq, bne, blt, bge, bltu, bgeu | rs1、rs2 比较 |
| 6-11 | beqz, bnez, bltz, bgez, blez, bgtz | rs2 字段忽略（与 0 比较） |
| 12 | tbz | rs2 字段 = bit 位 |
| 13 | tbnz | rs2 字段 = bit 位 |
| 14-15 | 预留 | — |

### 3.7 class 6：JAL/JALR

| subop | 布局 | 内容 |
|---|---|---|
| 0 | off21[24:4]（×4） | JAL：直接跳转+链接到 rd；±4MB；j=jal r0、call=jal ra（伪指令） |
| 1 | rs1 6 + imm15 15 | JALR：PC = rs1 + imm；±16KB；jr=jalr r0,rs,0、ret=jalr r0,ra,0（伪指令） |

**跳转 rd=0 规则**：JAL/JALR 的 rd 字段为 0 表示不写目的寄存器（不链接）；其他指令里 r0 仍是可写的条件寄存器。

## 4. 汇编助记符（RISC-V 风格）

| 类别 | 指令名 |
|---|---|
| FP 算术 | fadd/fsub/fmul/fdiv/fmin/fmax/fsgnj/fsgnjn/fsgnjx/fsqrt .h/.bf/.s/.d |
| FP FMA | fmadd/fmsub/fnmadd/fnmsub .h/.bf/.s/.d |
| FP 比较 | feq/flt/fle .h/.bf/.s/.d |
| FP 转换 | fcvt.<dst>.<src>（如 fcvt.s.d、fcvt.bf16.s、fcvt.s.e4m3、fcvt.e4m3.s） |
| 整数↔FP | fcvt.<fmt>.<int> / fcvt.<int>.<fmt> |
| fclass | fclass.h/.bf/.s/.d |
| 分支 | beq/bne/blt/bge/bltu/bgeu；beqz/bnez/bltz/bgez/blez/bgtz；tbz/tbnz |
| 跳转 | j/jal/jalr/jr/ret（后四者为伪指令或别名） |
| 访存 | lb/lbu/lh/lhu/lw/lwu/ld/ldp；sb/sh/sw/sd/stp |
| CSR | csrrw/csrrs/csrrc/csrrwi/csrrsi/csrrci |
| 条件执行 | csel/cmov/cseli |
| 常量 | lu12i/auipc；li 为伪指令 |

### 伪指令（不占编码）

| 伪指令 | 展开 |
|---|---|
| bgt/ble/bgtu/bleu | blt/bge/bltu/bgeu（交换操作数） |
| fne/fgt/fge | feq/flt/fle（取反/交换） |
| j off | jal r0, off |
| call sym | jal ra, sym |
| jr rs | jalr r0, rs, 0 |
| ret | jalr r0, ra, 0 |
| li rd, imm | lu12i+addi（32 位）；多指令序列（64 位） |
| fld/fsw 等 | ld/sw 等（旧 FP 访存别名） |
| fmv.* | mv |

## 5. 范围汇总

| 项目 | 范围 |
|---|---|
| BRANCH（条件/零比较/位测试） | off12×4 = ±8KB |
| JAL | off21×4 = ±4MB |
| JALR | imm15 = ±16KB |
| LOAD | imm12 缩放：lb ±2KB、lh ±4KB、lw/ld ±8KB、ldp ±16KB |
| STORE | 同上 |
| I-ALU 立即数 | imm11（±1KB） |
| CSR | csr12 = 4096 个 |
| lu12i/auipc | imm18<<12 = ±512MB |
| cseli 立即数 | imm7 |

## 6. 扩展规则

1. 类内同布局扩展：用该类空闲 funct（每类 1024 个槽，目前最多用 137）；
2. 新格式扩展：用 class 7（1 个预留类）；
3. 更大扩展：64 位指令空间（bit0=1），方案后续单独定义；
4. 新增前必须查本规范、分配编号、写测试向量，然后更新工具链。

## 7. 与旧草案的关系

本 v1.0 取代此前所有编码草案（7 位/6 位/5 位 major 讨论稿），差异要点：

- 4 位 major：bit0 长度 + 3 位 class（8 类），payload 28 位；
- 浮点 load/store、fmv.*、movz/movk 全部移除；
- bgt/ble/bgtu/bleu、ret、jr、j、call 均为伪指令（跳转 rd=0 规则）；
- FP 完整算术只支持 h/bf/s/d；e4m3/e5m2/ue5m3 仅转换；
- 分支合并在 1 个类里（funct4 区分条件/零比较/位测试），±8KB；
- CSR 与 SYS/T-U 合并到 SYSTEM 类；
- 类预算：7 已用 + 1 预留。

## 8. 迁移清单（从当前 416 条实现迁移到 v1.0）

1. 映射脚本重写 CSV（按本规范重新编码全部指令；删除已移除指令；伪指令不进编码表）；
2. 重新生成 LLVM TableGen（RMInstrInfo.td）；
3. asm.mjs 改为读取由 CSV 生成的 JSON 表；
4. C++/JS 模拟器按新 class/funct 表重写 decode；
5. rmcc/LLVM 适配：常量用 lu12i+addi、FMV 改 mv、FP 访存改整数访存；
6. 回归：编码/往返、三基准、LLVM MC/CodeGen；
7. 更新 ISA 手册编码章节。

## 9. 版本历史

| 版本 | 日期 | 说明 |
|---|---|---|
| v1.0 | 2026-12-03 | 首版定稿：4 位 major（bit0 长度 + 3 位 class），8 类（7 用 + 1 预留），payload 28 位；浮点 h/bf/s/d 完整、fp8 仅转换；无 FP 访存/fmv/movz/movk；RISC-V 风格命名；伪指令体系 |
