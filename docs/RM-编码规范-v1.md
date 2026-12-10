# RM 编码规范 v1.3.1

> 版本：**v1.3**（2026-12-03；在 v1.2 基础上完成“编号审计”：class/group/subop/funct/flag 的序号统一与对称化——按相关指令族未来扩展预留槽位；明确 load/store 只保留必要变体）
> 适用：RM 32 位标量指令集；64 位扩展仅预留。

## 1. 编码空间

1. 32 位定长，不设 16 位压缩。
2. **bit0 = 长度**：0=32 位标量，1=64 位扩展（预留）。
3. 32 位标量：**class = bits[3:1]**（8 类）；**payload = bits[31:4]**（28 位）。
4. 寄存器 6 位（64 个统一寄存器，ADR-001）。
5. 类内按 **subop → group → funct** 三级子分类；每级位宽按实际需要最小化，剩余位全部给立即数/偏移。

## 2. 类表

| class | 类 | payload 28 位布局 | 内容 |
|---|---|---|---|
| 0 | R3 整数 | rd6, rs1 6, rs2 6, funct8, flags2 | 整数 ALU/位操作/一元/索引访存/AMO/CAS（69 个） |
| 1 | R3 FP | rd6, rs1 6, rs2 6, funct8, flags2(=fmt) | FP 算术/FMA/比较/转换/分类（137 个） |
| 2 | ALU/CSEL | rd6, rs1 6, subop1, 15 位 | subop0 I-ALU（funct4+imm11）；subop1 CSEL（funct2+rs2 6+cr4，cseli 用 imm7） |
| 3 | LOAD/STORE | rd6, rs1 6, funct4, imm12 | load 0-7、store 8-12（立即数按访问大小缩放） |
| 4 | SYSTEM | rd6, subop1, 21 位 | subop0 CSR（rs1 6+funct3+csr12）；subop1 SYS/T-U（funct3+imm18） |
| 5 | BRANCH | rs1 6, rs2 6, funct4, off12 | 条件 0-5、零比较 6-11、位测试 12-13 |
| 6 | JAL/JALR | rd6, subop1, 21 位 | JAL off21；JALR rs1 6+imm15 |
| 7 | 预留 | — | 未来扩展 |

## 3. 子分类明细（对称规则）

### 3.1 class 0：R3 整数（funct8 + flags2）

funct8 = **group3(3 位) << 5 | op5(5 位)**；flags2 保留（当前必须为 0）。

| group | 内容 | op 编号 |
|---|---|---|
| 0 | 整数 ALU | 0 add,1 sub,2 mul,3 div,4 rem,5 min,6 max,7 sll,8 srl,9 sra,0x0A and,0x0B or,0x0C xor,0x0D nor,0x0E slt,0x0F sltu（0x10-0x1F 预留） |
| 1 | 位操作 | 0 clz,1 ctz,2 cpop,3 rev8,4 rev16,5 rol,6 ror,7 andn,8 orn,9 xnor,0x0A sextb,0x0B sexth,0x0C zextb,0x0D zexth,0x0E orcb |
| 2 | 一元/伪 | 0 mv,1 neg,2 not,3 sltz,4 sgtz,5 seqz,6 snez |
| 3 | 索引访存 | 0 lbx,1 lbux,2 lhx,3 lhux,4 lwx,5 lwux,6 ldx,7 sbx,8 shx,9 swx,0x0A sdx |
| 4 | AMO（低 16） | 0/1 amoadd(d/w),2/3 amoswap,4/5 amoand,6/7 amoor,8/9 amoxor,0x0A/0x0B amomin,0x0C/0x0D amomax,0x0E/0x0F amominu,0x10/0x11 amomaxu |
| 5 | AMO 高位 + CAS + 成对访存 | 0/1 amo…（续）,2 cas.d,3 cas.w,4 ldp,5 stp |
| 6-7 | 预留 | — |

### 3.2 class 1：R3 FP（funct8 + flags2）

**flags2 = fmt**：0 h、1 bf、2 s、3 d。funct8 = group2<<6 | op6。

| group | 内容 | op6 |
|---|---|---|
| 0 | 算术 | 0 add,1 sub,2 mul,3 div,4 min,5 max,6 sgnj,7 sgnjn,8 sgnjx,9 sqrt（0x0A-0x3F 预留） |
| 1 | FMA | 0 fmadd,1 fmsub,2 fnmadd,3 fnmsub |
| 2 | 比较 | 0 feq,1 flt,2 fle |
| 3 | 转换/分类 | 0-55：fp↔fp（src3<<3|dst3，格式 s=0,d=1,h=2,bf=3,e4m3=4,e5m2=5,ue5m3=6）；56-71：int↔fp（fmt2<<2|kind2）；72-75：fclass（h/bf/s/d） |

与 class 0 **同形**：只有 flags2 含义不同（int 保留=0，FP=格式）；操作编号遵循统一操作表（add=0/sub=1/mul=2/div=3/min=4/max=5…）。

### 3.3 class 2：ALU/CSEL（subop1）

| subop | 布局 | 内容 |
|---|---|---|
| 0 | funct4[18:15] + imm11[14:4] | 0 addi,1 andi,2 ori,3 xori,4 slti,5 sltiu,6 addiw,7 slli,8 srli,9 srai（A-F 预留） |
| 1 | funct2[18:17] + 12 位 + 3 位保留 | 0 csel（rs2 6+cr4）、1 cmov（rs1+cr4）、2 cseli（imm7+cr4） |

### 3.4 class 3：LOAD/STORE（funct4 + imm12，缩放）

| funct | 指令 | 缩放 | funct | 指令 | 缩放 |
|---|---|---|---|---|---|
| 0 | lb | ×1 | 8 | sb | ×1 |
| 1 | lbu | ×1 | 9 | sh | ×2 |
| 2 | lh | ×2 | 10 | sw | ×4 |
| 3 | lhu | ×2 | 11 | sd | ×8 |
| 4 | lw | ×4 | 12 | stp | ×8 |
| 5 | lwu | ×4 | 13-15 | 预留 | — |
| 6 | ld | ×8 | — | — | — |
| 7 | ldp（rd 偶数） | ×8 | — | — | — |

**对称规则**：funct 低 3 位 = 宽度+符号（000 lb,001 lbu,010 lh,011 lhu,100 lw,101 lwu,110 ld,111 ldp）；bit3 = 方向（0 load/1 store）。范围：lb ±2KB、lh ±4KB、lw/ld ±8KB、ldp ±16KB。

### 3.5 class 4：SYSTEM（subop1）

| subop | 布局 | 内容 |
|---|---|---|
| 0 | rs1 6 + funct3 + csr12 | funct3：0 csrrw,1 csrrs,2 csrrc（3-7 预留）；4096 个 CSR |
| 1 | funct3 + imm18 | 0 lu12i,1 auipc,2 SYS（imm18=系统操作号：0 ecall,1 ebreak,2 wfi,3 fence,4 fence.i,5 pause,6 rdcycle,7 rdtime） |

### 3.6 class 5：BRANCH（funct4 + off12）

| funct | 指令（子组） | 说明 |
|---|---|---|
| 0-5 | beq,bne,blt,bge,bltu,bgeu | 双寄存器比较 |
| 6-11 | beqz,bnez,bltz,bgez,blez,bgtz | 与 0 比较（rs2 忽略） |
| 12-13 | tbz,tbnz | rs2 字段 = bit 位 |
| 14-15 | 预留 | — |

**对称**：0-5 与 6-11 的条件顺序一致（eq,ne,lt,ge,ltu,geu 对应 ez,nz,ltz,gez,lez,gtz 的零比较语义）。范围 off12×4 = ±8KB。

### 3.7 class 6：JAL/JALR（subop1）

| subop | 布局 | 内容 |
|---|---|---|
| 0 | off21[24:4] | JAL：PC+=off，rd=PC+4；±4MB；j=jal r0、call=jal ra（伪） |
| 1 | rs1 6 + imm15 | JALR：PC=rs1+imm，rd=PC+4；±16KB；jr=jalr r0,rs,0、ret=jalr r0,ra,0（伪） |

**跳转 rd=0 规则**：JAL/JALR 的 rd=0 表示不写目的寄存器（不链接）。

## 4. 助记符与伪指令

（助记符同 v1.0：RISC-V 风格 FP/CSR/跳转命名；伪指令 bgt 系列、j、call、jr、ret、li、fne/fgt/fge、fld/fmv 别名。）

## 5. 范围汇总

| 项 | 范围 |
|---|---|
| BRANCH | ±8KB |
| JAL | ±4MB |
| JALR | ±16KB |
| LOAD/STORE | lb ±2KB、lh ±4KB、lw/ld ±8KB、ldp ±16KB |
| I-ALU | imm11（±1KB） |
| CSR | 4096 个 |
| lu12i | ±512MB（imm18<<12） |
| auipc | ±256MB（imm18<<11，配合一条 11 位 addi 即可物化符号地址） |
| cseli | imm7 |

## 6. 字段宽度依据（为什么是最小化）

| 类 | 所需操作数 | 分配的 funct 位 |
|---|---|---|
| R3 整数 | 69 | funct8（256） |
| R3 FP | 137 | funct8（256） |
| I-ALU | 10 | funct4（16） |
| CSEL | 3 | funct2（4） |
| LOAD/STORE | 13 | funct4（16） |
| CSR / SYS | 6 / 8 | funct3（8） |
| BRANCH | 14 | funct4（16） |

所有类的 funct 都不超过 8 位；剩余 payload 位全部给 imm/off。


## 7. funct 预留预算（按相关指令族规划，不是“用完再说”）

原则：每类的 funct 位宽取“当前需要 + 该族可预见扩展”的最小值；预留槽位按未来功能族成组保留，并在本表登记用途。

### 7.1 R3 整数（funct8 = group3<<5 | op5）

| group | 当前使用 | 预留（用途） |
|---|---|---|
| 0 整数 ALU | op 0x00-0x0F | op 0x10-0x1F：乘除高位变体、位域（bset/bclr/binv/bext）、pack、字节交换等 |
| 1 位操作 | op 0x00-0x0E | op 0x0F-0x1F：更多位操作（clmul、bmatxor、shuffle 等） |
| 2 一元/伪 | op 0x00-0x06 | op 0x07-0x1F：更多一元（abs、bswap、sextw 等） |
| 3 索引访存 | op 0x00-0x0A | op 0x0B-0x1F：带缩放/符号扩展的索引访存变体 |
| 4 AMO 低 16 | op 0x00-0x11 | op 0x12-0x1F：更多原子操作（LR/SC 对、min/max 变体等） |
| 5 AMO 高+CAS+成对 | op 0x00-0x05 | op 0x06-0x1F：更多成对访存/CAS 宽度（cas.h/cas.b 等） |
| 6-7 | 未用 | 整组预留（新的整数功能族） |

### 7.2 R3 FP（funct8 = group2<<6 | op6，flags2=fmt）

| group | 当前使用 | 预留（用途） |
|---|---|---|
| 0 算术 | op 0x00-0x09 | op 0x0A-0x3F：fround/fmod/frem、fminm/fmaxm、按舍入模式变体等 |
| 1 FMA | op 0x00-0x03 | op 0x04-0x3F：带舍入/饱和的 FMA 变体 |
| 2 比较 | op 0x00-0x02 | op 0x03-0x3F：无序比较、sort/class 扩展 |
| 3 转换/分类 | op 0x00-0x4B（转换对 + fclass） | op 0x4C-0x7F：新格式转换（如 fp8 变体、scale 量化）、扩展 fclass |

### 7.3 其他类

| 类 | funct 宽度 | 当前使用 | 预留（用途） |
|---|---|---|---|
| ALU/CSEL | funct4 / funct2 | I-ALU 0-9；CSEL 0-2 | I-ALU 0xA-0xF（新立即数运算，如 shift-add）；CSEL funct 3（新选择形式） |
| LOAD/STORE | funct4 | 0-12（8 load + 5 store） | 13-15：预留（新宽度/新成对形式，**不复制 ARM 的大量变体**） |
| BRANCH | funct4 | 0-13（条件/零比较/位测试） | 14-15：新条件（如基于条件寄存器的分支、复合条件） |
| SYSTEM | funct3 + funct3 | CSR 0-2；SYS/T-U 0-2 | CSR funct3 3-7（新 CSR 形式，如原子 CSR）；SYS/T-U funct3 3-7（新系统指令、高位立即数装载变体） |
| JAL/JALR | subop1 | 0/1 | 无预留位；新跳转形式（如带 rd 显式的远调用）需要新类或占用 class 7 预留 |
| class 7 | — | 未用 | 整类预留：新格式指令族（如批量内存、指针/安全扩展、调试等） |

## 8. 为什么 load/store 不做 ARM 那么多变体

ARM A64 的 load/store 编码组非常大：imm12 缩放、imm9 非缩放、寄存器偏移、前/后索引、字面量（PC 相对）、独占/原子、成对、SIMD/FP 访存…… 我们没有复制，原因：

1. **RM 的访存只需覆盖编译器生成的模式**：栈槽、结构体字段、数组下标——都是“基址 + 常量偏移”或“基址 + 寄存器索引”；
2. **寄存器索引**已有（class 0 的索引访存 lbx…sdx），**成对**已有（ldp/stp），**原子**由 AMO/CAS 覆盖，**FP 访存**已并入整数访存；
3. **非缩放/前索引/后索引**在 RM 里价值低：编译器可以自己加 addi 生成地址（我们已经有 lu12i/addi 物化），没必要为省 1 条指令增加大量编码；
4. **少变体 = 解码简单 = 预留一致**：LOAD/STORE 只占 1 个类、funct4，留 3 个槽给真正需要的新宽度/新成对形式。

## 9. 扩展规则（与预留表配合）

1. 加指令前先查本节预留表，**优先使用该族的预留槽**（保持布局一致）；
2. 预留槽用尽才考虑 class 7；
3. 更大扩展（向量/协处理器）走 64 位空间；
4. 每次新增都必须更新预留表并加测试向量。


## 附录 A：编号审计（v1.3）——哪些为 0、哪些为 1

### A.1 class 序号（bits[3:1]）

按“访问形式从寄存器到内存到系统到控制”排序：

| class | 值 | 含义 | 排序理由 |
|---|---|---|---|
| R3 整数 | 0 | 寄存器-寄存器（整数） | 最基础 |
| R3 FP | 1 | 寄存器-寄存器（浮点） | 与 0 同形，紧随 |
| ALU/CSEL | 2 | 寄存器+立即数/条件选择 | 第二位操作数仍是立即数 |
| LOAD/STORE | 3 | 内存访问 | 访存族 |
| SYSTEM | 4 | CSR/系统/高位立即数 | 系统族 |
| BRANCH | 5 | 条件/零比较/位测试分支 | 控制流 |
| JAL/JALR | 6 | 直接/间接跳转 | 控制流（继续） |
| 预留 | 7 | 新格式 | 最后 |

### A.2 subop 序号

| 类 | subop=0 | subop=1 | 规则 |
|---|---|---|---|
| ALU/CSEL | I-ALU（寄存器+立即数） | CSEL/CMOV/CSELI（条件选择） | 基本运算在前 |
| SYSTEM | CSR 全部 6 条 | SYS/T-U（lu12i/auipc/系统） | 有操作数的 CSR 在前 |
| JAL/JALR | JAL（直接跳转） | JALR（间接跳转） | 直接在前 |

### A.3 funct/flag 序号

**统一操作编号（R3 整数/FP/I-ALU 共用）**：

| 编号 | 操作 | 编号 | 操作 |
|---|---|---|---|
| 0x0 | ADD | 0x8 | SRL |
| 0x1 | SUB | 0x9 | SRA |
| 0x2 | MUL | 0xA | AND |
| 0x3 | DIV | 0xB | OR |
| 0x4 | REM | 0xC | XOR |
| 0x5 | MIN | 0xD | NOR |
| 0x6 | MAX | 0xE | SLT |
| 0x7 | SLL | 0xF | SLTU |

**FP 专用（0x10 起）**：0x10 SGNJ、0x11 SGNJN、0x12 SGNJX、0x13 SQRT；FMA 单列 group（fmadd=0, fmsub=1, fnmadd=2, fnmsub=3）。

**FP 格式编号（flags2 与转换 src/dst 统一）**：**0=s、1=d、2=h、3=bf、4=e4m3、5=e5m2、6=ue5m3**。

（修正：v1.1 中 FP flags 曾写作 h=0/bf=1/s=2/d=3，与格式顺序不一致；v1.3 统一为 s=0 起。）

**I-ALU funct4（与统一编号对齐）**：0 addi、1 addiw、7 slli、8 srli、9 srai、0xA andi、0xB ori、0xC xori、0xE slti、0xF sltiu；其余 2-6、0xD 预留。

**CSEL funct2**：0 csel、1 cmov、2 cseli，3 预留。

**LOAD/STORE funct4**：bit3=0 load（0 lb,1 lbu,2 lh,3 lhu,4 lw,5 lwu,6 ld,7 ldp）；bit3=1 store（8 sb,9 sh,10 sw,11 sd,12 stp）；13-15 预留。宽度位低 3 位对称：000/001=b 对有/无符号，010/011=h，100/101=w，110/111=d/对。

**BRANCH funct4**：0 beq,1 bne,2 blt,3 bge,4 bltu,5 bgeu；6 beqz,7 bnez,8 bltz,9 bgez,10 blez,11 bgtz；12 tbz,13 tbnz；14-15 预留。

**CSR funct3（寄存器/立即数成对相邻）**：0 csrrw、1 csrrwi、2 csrrs、3 csrrsi、4 csrrc、5 csrrci；6-7 预留（原子 CSR 等）。

**SYS/T-U funct3**：0 lu12i、1 auipc、2 SYS（imm18=系统操作号）；3-7 预留。

### A.4 R3 整数 group 序号（funct8 = group3<<5 | op5）

| group | 内容 | op 使用/预留 |
|---|---|---|---|
| 0 | 整数 ALU | 0x00-0x0F 使用（统一编号）；0x10-0x1F 预留（MAC/饱和/更多高位乘） |
| 1 | 位操作 | 0x00-0x0E 使用；0x0F-0x1F 预留（位域/clmul/crc/rev 变体） |
| 2 | 一元/伪 | 0x00-0x06 使用；0x07-0x1F 预留 |
| 3 | 索引访存 | 0x00-0x0A 使用；0x0B-0x1F 预留（缩放索引/非对齐） |
| 4 | AMO + CAS | op 0x00-0x13（AMO 18 + CAS 2）；0x14-0x1F 预留 |
| 5 | 原子扩展 | 整组预留（LR/SC、更宽 CAS、同步原语） |
| 6 | 打包 SIMD-in-GPR | 整组预留（2×32/4×16/8×8） |
| 7 | 位/加密扩展 | 整组预留（AES/SHA/位矩阵） |

> 注意：v1.2 中 ldp/stp 误列在 R3 group5，v1.3 修正——ldp/stp 属于 LOAD/STORE 类（funct 7/12）。

### A.5 R3 FP group 序号（funct8 = group2<<6 | op6）

| group | 内容 | op 使用/预留 |
|---|---|---|---|
| 0 | 算术 | 0x00-0x09（统一编号 ADD/SUB/MUL/DIV/MIN/MAX）+ 0x10-0x13（SGNJ/SGNJN/SGNJX/SQRT）；其余预留 |
| 1 | FMA | 0x00-0x03；0x04-0x3F 预留 |
| 2 | 比较 | 0x00-0x02（feq/flt/fle，编号与统一操作 SLT 无关，单列）；其余预留 |
| 3 | 转换/分类 | 0x00-0x37 fp↔fp（src3<<3|dst3，格式 s=0,d=1,h=2,bf=3,e4m3=4,e5m2=5,ue5m3=6）；0x38-0x47 int↔fp；0x48-0x4B fclass；其余预留 |


## 附录 B：实现校对修正（v1.3.1）

按编码器/解码器实际实现校对后的补充规定：

### B.1 R3 FP 转换的编码（group 重排）

funct8 只有 2 位 group（group0-3），group3 只有 64 个 op 槽，放不下“7×7 fp↔fp + 32 个整数↔FP + fclass”。实际分配：

| group | op 范围 | 内容 |
|---|---|---|
| 3（0xC0） | 0-41 | fp↔fp 转换：op = 6×src + dst'（src≠dst，dst'=dst 或 dst-1），格式 id：s=0,d=1,h=2,bf=3,e4m3=4,e5m2=5,ue5m3=6 |
| 3（0xC0） | 42-45 | fclass：op = 42 + fmt（s=0,d=1,h=2,bf=3） |
| 3（0xC0） | 48-63 | 整数→FP：op = 48 + fmt×4 + kind（kind：w=0,wu=1,l=2,lu=3），fmt 限 s/d/h/bf |
| 2（0x80） | 8-23 | FP→整数：op = 8 + fmt×4 + kind（同上） |

> fp↔fp 不允许同格式（fcvt.s.s 无意义）；整数↔FP 只对 s/d/h/bf 定义。

### B.2 divu / remu 的位置

R3 整数 group0 的 op5 只有 32 槽（16 规范操作 + 16 扩展），RV64-W 与 mulh 家族已占 15 个扩展槽，divu/remu 放不下，实际放入 **group2（一元/杂项）op 7/8**：

| group2 op | 指令 |
|---|---|
| 0-6 | mv/neg/not/sltz/sgtz/seqz/snez |
| 7 | divu |
| 8 | remu |

### B.3 整数↔FP8 转换

**不支持**（e4m3/e5m2/ue5m3 与整数之间没有转换）；fp8 只做 fp↔fp 的量化/反量化。

## 8. 版本历史

| 版本 | 日期 | 说明 |
|---|---|---|
| v1.0 | 2026-12-03 | 4 位 major、8 类、funct10 |
| v1.1 | 2026-12-03 | 最小化 funct（最大 8 位）、R3 加 flags2 对称、三级子分类（subop→group→funct）、LOAD/STORE 方向位对称、CSR 寄存器/立即数编号对称 |
| v1.2 | 2026-12-03 | 按扩展族登记 funct 预留预算；明确 load/store 变体范围 |
| v1.3 | 2026-12-03 | 编号审计：class/subop/funct/flag 统一序号；FP 格式统一 s=0,d=1,h=2,bf=3；统一操作编号（含 I-ALU 对齐）；R3 AMO+CAS 合并到 group4，ldp/stp 修正到 LOAD/STORE；CSR funct3 寄存器/立即数成对 |
| v1.3.1 | 2026-12-03 | 按实现校对：FP 转换 group 重排（fp↔fp 42 槽、fclass 42-45、整数↔FP 分别在 group3/group2）、divu/remu 放入 group2、整数↔FP8 转换不支持 |
