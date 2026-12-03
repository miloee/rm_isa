# RM 编码 v2 分组细则（标量，bit0 分类；非标量暂不分配）

> 状态：草案 v2.2（2026-12-03）
> 已确认：bit0=0 标量 / bit0=1 非标量（非标量暂不分配，全部奇数 major 预留）；
> 浮点 load/store 与 fmv.* 移除（统一寄存器下就是整数访存/mv）；
> bgt/ble/bgtu/bleu 保留（不删除）；跳转类助记符改为 RISC-V 风格。

## 1. 分类与 major 空间

- 指令字 bit0：0=标量，1=非标量（预留，后续单独设计）。
- 标量 major 全为偶数：0x00-0x7E（64 个）。本设计用 57 个，其余 7 个整块预留。
- major 内按格式类划分；具体操作放 funct 字段（各格式的 funct 位置见第 4 节）。

## 2. 标量 major 分配表（最终编号）

| major | 功能块 | funct / 说明 |
|---|---|---|
| 0x00 | R3 整数 ALU | 0 add, 1 sub, 2 mul, 3 div, 4 rem, 5 min, 6 max, 7 sll, 8 srl, 9 sra, 0x0A and, 0x0B or, 0x0C xor, 0x0D nor, 0x0E slt, 0x0F sltu |
| 0x02 | R3 位操作 | 0 clz, 1 ctz, 2 cpop, 3 rev8, 4 rev16, 5 rol, 6 ror, 7 andn, 8 orn, 9 xnor, 0x0A sextb, 0x0B sexth, 0x0C zextb, 0x0D zexth, 0x0E orcb |
| 0x04 | R3 一元/伪操作 | 0 mv, 1 neg, 2 not, 3 sltz, 4 sgtz, 5 seqz, 6 snez |
| 0x06 | CSEL 条件执行 | 0 csel, 1 cmov（cr 选条件寄存器） |
| 0x08 | SYS 系统 | 0 ecall, 1 ebreak, 2 wfi, 3 fence, 4 fence.i, 5 pause, 6 rdcycle, 7 rdtime |
| 0x0A | 索引 load | 0 lbx, 1 lbux, 2 lhx, 3 lhux, 4 lwx, 5 lwux, 6 ldx |
| 0x0C | 索引 store | 0 sbx, 1 shx, 2 swx, 3 sdx |
| 0x0E | AMO | 宽度位=funct bit0（0=d,1=w）；0/1 amoadd, 2/3 amoswap, 4/5 amoand, 6/7 amoor, 8/9 amoxor, 0x0A/0x0B amomin, 0x0C/0x0D amomax, 0x0E/0x0F amominu, 0x10/0x11 amomaxu |
| 0x10 | CAS | 0 cas.d, 1 cas.w |
| 0x12 | 成对访存 | 0 ldp, 1 stp |
| 0x14 | FP 算术 s | 0 add,1 sub,2 mul,3 div,4 min,5 max,6 sgnj,7 sgnjn,8 sgnjx,9 sqrt |
| 0x16 | FP 算术 d | 同上 |
| 0x18 | FP 算术 h | 同上 |
| 0x1A | FP 算术 bf | 同上 |
| 0x1C | FP 算术 e4m3 | 同上 |
| 0x1E | FP 算术 e5m2 | 同上 |
| 0x20 | FP 算术 ue5m3 | 同上 |
| 0x22 | FP FMA s | 0 fma,1 fms,2 fnma,3 fnms |
| 0x24 | FP FMA d | 同上 |
| 0x26 | FP FMA h | 同上 |
| 0x28 | FP FMA bf | 同上 |
| 0x2A | FP FMA e4m3 | 同上 |
| 0x2C | FP FMA e5m2 | 同上 |
| 0x2E | FP FMA ue5m3 | 同上 |
| 0x30 | FP 比较 | funct=(fmt<<4)|cond；cond 0 eq,1 ne,2 lt,3 ge,4 gt,5 le,6 ltu,7 geu,8 gtu,9 leu |
| 0x32 | FP↔FP 转换 | funct=(srcfmt<<3)|dstfmt |
| 0x34 | 整数↔FP 转换 | funct=(fmt<<2)|kind；kind 0 i→f(s),1 i→f(u),2 f→i(s),3 f→i(u) |
| 0x36 | FP 分类 | 0 fclass.s, 1 fclass.d, 2 fclass.h, 3 fclass.bf |
| 0x38 | I 型 ALU 立即数 | funct4 + imm8；0 addi,1 andi,2 ori,3 xori,4 slti,5 sltiu,6 addiw,7 slli,8 srli,9 srai |
| 0x3A | CSELI | funct 0；imm8 + cr |
| 0x3C | load | funct3 + imm9；0 lb,1 lbu,2 lh,3 lhu,4 lw,5 lwu,6 ld |
| 0x3E | store | funct2 + imm10；0 sb,1 sh,2 sw,3 sd |
| 0x40 | CSR | 0 csrrw（csr12 字段） |
| 0x42 | CSR | 0 csrrs |
| 0x44 | CSR | 0 csrrc |
| 0x46 | CSR | 0 csrrwi |
| 0x48 | CSR | 0 csrrsi |
| 0x4A | CSR | 0 csrrci |
| 0x4C | B2 beq | off13×4，rs1/rs2 |
| 0x4E | B2 bne | 同上 |
| 0x50 | B2 blt | 同上 |
| 0x52 | B2 bge | 同上 |
| 0x54 | B2 bgt | 同上 |
| 0x56 | B2 ble | 同上 |
| 0x58 | B2 bltu | 同上 |
| 0x5A | B2 bgeu | 同上 |
| 0x5C | B2 bgtu | 同上 |
| 0x5E | B2 bleu | 同上 |
| 0x60 | B1 单寄存器分支 | funct3 + off16；0 beqz,1 bnez,2 bltz,3 bgez,4 blez,5 bgtz,6 jr,7 ret |
| 0x62 | J j（不链接） | off25×4 |
| 0x64 | J jal（链接 ra） | off25×4；call 为别名 |
| 0x66 | BT tbz | rs、bit6、off13×4 |
| 0x68 | BT tbnz | 同上 |
| 0x6A | U lu12i | imm19 |
| 0x6C | U auipc | imm19 |
| 0x6E | MZ movz | imm16 + sh |
| 0x70 | MZ movk | imm16 + sh |
| 0x72-0x7E | **预留（标量整块，7 个 major）** | — |

## 3. 跳转类命名（RISC-V 风格；bgt 系列保留）

| 语义 | 助记符 | 备注 |
|---|---|---|
| 条件分支（双寄存器） | beq, bne, blt, bge, bgt, ble, bltu, bgeu, bgtu, bleu | 保留全部 10 条；与 RISC-V 前 6 条同名，bgt/ble/bgtu/bleu 为 RM 额外保留 |
| 单寄存器条件分支 | beqz, bnez, bltz, bgez, blez, bgtz | 与 RISC-V 伪指令同名 |
| 直接跳转（不链接） | j | RISC-V 伪指令名（旧名 b 保留为别名） |
| 直接跳转（链接） | jal | 旧名 bl 保留为别名；call sym 为别名 |
| 间接跳转（链接） | jalr rd, rs1, off | 旧名 jirl 保留为别名 |
| 间接跳转（不链接） | jr rs, off | RISC-V 伪指令名；jr rs（off=0）为伪指令形式 |
| 返回 | ret | = jr ra, 0 |
| 位测试分支 | tbz, tbnz | RISC-V 无此形式，保留 |

说明：RM 没有恒零寄存器（r0 是条件寄存器 c0），所以不链接跳转保留独立编码（j、jr、ret），
不使用 RISC-V 的 “jalr x0, rs, 0” 伪指令方案（除非将来定义 rd=0 不写的规则）。

## 4. 格式字段布局（v2）

| 格式 | 位布局 |
|---|---|
| R3 | rd[31:26], rs1[25:20], rs2[19:14], funct[13:7], major[6:0] |
| CSEL | rd[31:26], rs1[25:20], rs2[19:14], cr[13:10], funct[9:7], major[6:0] |
| CSELI | rd[31:26], rs1[25:20], imm8[19:12], cr[11:8], bit7 保留, major[6:0] |
| I8F（ALU 立即数） | rd[31:26], rs1[25:20], imm8[19:12], funct[11:8], bit7 保留, major[6:0] |
| LOAD | rd[31:26], rs1[25:20], imm9[19:11], funct[10:8], major[6:0] |
| STORE | rd[31:26](值), rs1[25:20](基址), imm10[19:10], funct[9:8], major[6:0] |
| CSR | rd[31:26], rs1[25:20], csr12[19:8], major[6:0] |
| B2 | rs1[31:26], rs2[25:20], off13[19:7], major[6:0] |
| B1 | rs[31:26], off16[25:10], funct[9:7], major[6:0] |
| J | off25[31:7], major[6:0] |
| BT | rs[31:26], bit6[25:20], off13[19:7], major[6:0] |
| U | rd[31:26], imm19[25:7], major[6:0] |
| MZ | rd[31:26], imm16[25:10], sh[9:8], major[6:0] |
| SYS | funct[13:7], rd/rs1 可选, major[6:0] |

偏移/立即数范围：B2 ±16KB；B1 ±128KB（off16×4）；J ±64MB；BT ±16KB；
load imm9 ±256B；store imm10 ±1KB；ALU 立即数 imm8（±128）。大偏移由编译器用具地址 materialize（lu12i/addi）。

## 5. 移除项

- FP load/store：flb8/flh/flw/fld、fsb8/fsh/fsw/fsd（统一寄存器下用 lbu/lhu/lwu/ld、sb/sh/sw/sd）；
- fmv.*：统一寄存器下用 mv；
- 旧助记符（fld/fsw/fmv.*、b/bl/jirl）保留为汇编别名，不占编码。

## 6. 迁移清单

1. 用映射脚本把 416 条 CSV 重写为 v2（major/funct 全部重排，移除 8 条 FP 访存 + 11 条 fmv）；
2. 由新 CSV 重新生成 LLVM RMInstrInfo.td；
3. asm.mjs 改为读取由 CSV 生成的 JSON 表（单一数据源）；
4. C++/JS 模拟器 decode 按新表重写（脚本辅助生成）；
5. 回归：编码/往返、三基准、LLVM MC/CodeGen；
6. 更新 ISA 手册编码章节。

## 7. 待确认

1. B2 保留 10 条条件分支（本表已按 10 条分配 10 个 major）；
2. B1 用 funct3 + off16（±128KB）是否可接受；
3. load imm9 / store imm10 / ALU imm8 的立即数缩小是否可接受（由编译器 materialize 兜底）；
4. J 的 j/jal 用两个 major（J 格式无 rd 字段），是否接受（若想 jal rd,off 需要改 J 格式）。
