> **已被取代**：最终编码规范见 [RM-编码规范-v1.md](RM-编码规范-v1.md)。本文件仅保留为历史讨论记录。

# RM 编码 v5 定稿草案（6 位 major：bit0 长度位 + 5 位 class）

> 状态：v5（2026-12-03）。取代此前 7 位 major 版本。
> 译码：
> - **bit0 = 指令长度/类别位**：0 = 32 位标量指令；1 = 64 位指令（向量/协处理器，暂不设计）。
> - 32 位标量：**class = bits[5:1]**（5 位，32 个类）；payload = bits[31:6]（26 位）。
> - 64 位指令（bit0=1）：共 64 位编码空间；第一个 32 位字的 bits[5:1] 可作为扩展的顶层类别（32 个），
>   第二个 32 位字与 payload 位由扩展自行定义（向量方案后续单独设计）。
> - 不做 16 位压缩指令。
> - 标量 FP 完整支持 h/bf/s/d；e4m3/e5m2/ue5m3 只做量化/反量化转换；无 FP load/store、无 fmv、无 movz/movk。

## 1. 32 位标量类表（class = bits[5:1]）

| class | 用途 | payload 布局（26 位） | funct 容量/说明 |
|---|---|---|---|
| 0 | R3 整数 | rd6, rs1 6, rs2 6, **funct8** | 整数 ALU 16 + 位操作 15 + 一元/伪 7 + 索引访存 11 + AMO 18 + CAS 2（共 69） |
| 1 | R3 FP 算术/FMA/比较 | rd6, rs1 6, rs2 6, **funct8** | 算术 40 + FMA 16 + 比较 12（共 68） |
| 2 | R3 FP 转换/分类 | rd6, rs1 6, rs2 6, **funct8** | fp↔fp 49 + int↔fp 16 + fclass 4（共 69） |
| 3 | CSEL | rd6, rs1 6, rs2 6, cr4, funct4 | csel(0)/cmov(1) |
| 4 | CSELI | rd6, rs1 6, cr4, imm10 | cseli |
| 5 | I-ALU | rd6, rs1 6, funct4, imm10 | addi/andi/ori/xori/slti/sltiu/addiw/slli/srli/srai |
| 6 | LOAD | rd6, rs1 6, funct3, imm11（按访问大小缩放） | lb/lbu/lh/lhu/lw/lwu/ld/ldp |
| 7 | STORE | val6, base6, funct3, imm11（缩放） | sb/sh/sw/sd/stp |
| 8 | CSR | rd6, rs1 6, **csr11**, funct3 | csrrw/csrrs/csrrc/csrrwi/csrrsi/csrrci；2048 个 CSR |
| 9 | BRANCH beq | rs1 6, rs2 6, **off14**（×4） | ±32KB |
| 10 | BRANCH bne | 同上 | ±32KB |
| 11 | BRANCH blt | 同上 | ±32KB |
| 12 | BRANCH bge | 同上 | ±32KB |
| 13 | BRANCH bltu | 同上 | ±32KB |
| 14 | BRANCH bgeu | 同上 | ±32KB |
| 15 | BRANCH-Z | rs6, funct3, **off17**（×4） | beqz/bnez/bltz/bgez/blez/bgtz；±512KB |
| 16 | JAL | rd6, **off20**（×4） | j/call 伪指令；±2MB |
| 17 | JALR | rd6, rs1 6, **imm14**（字节） | jr/ret 伪指令；±8KB |
| 18 | BT | rs6, bit6, funct1, **off13**（×4） | tbz(0)/tbnz(1)；±16KB |
| 19 | SYS | funct8 | ecall/ebreak/wfi/fence/fence.i/pause/rdcycle/rdtime |
| 20 | T-U | rd6, funct3, **imm17** | lu12i(0)/auipc(1)，imm17<<12 = ±256MB；2-7 预留 |
| 21-31 | **纯预留（11 类）** | — | 未来扩展 |

## 2. 指令命名（RISC-V 风格）

| 类别 | 指令名 |
|---|---|
| FP 算术 | fadd/fsub/fmul/fdiv/fmin/fmax/fsgnj/fsgnjn/fsgnjx/fsqrt .h/.bf/.s/.d |
| FP FMA | fmadd/fmsub/fnmadd/fnmsub .h/.bf/.s/.d |
| FP 比较 | feq/flt/fle .h/.bf/.s/.d（fne/fgt/fge 为伪指令） |
| FP 转换 | fcvt.<dst>.<src>（含 fcvt.s.e4m3、fcvt.e4m3.s 等量化/反量化） |
| 整数↔FP | fcvt.<fmt>.<int> / fcvt.<int>.<fmt> |
| fclass | fclass.h/.bf/.s/.d |
| 跳转 | j、jal、jalr、jr、ret（后三者/前者为伪指令体系，见下） |
| 分支 | beq/bne/blt/bge/bltu/bgeu；beqz/bnez/bltz/bgez/blez/bgtz；tbz/tbnz |
| CSR | csrrw/csrrs/csrrc/csrrwi/csrrsi/csrrci |
| 条件执行 | csel/cmov/cseli |
| 常量 | lu12i/auipc；li 为伪指令 |

伪指令：bgt/ble/bgtu/bleu（交换）、call（=jal ra）、j（=jal r0）、jr rs（=jalr r0,rs,0）、ret（=jalr r0,ra,0）、li（lu12i+addi 序列）、fne/fgt/fge（feq/flt/fle 的取反/交换）。

**跳转 rd=0 规则**：JAL/JALR 的 rd=0 表示不写目的寄存器（不链接）；其他指令里 r0 仍是普通条件寄存器。

## 3. 位布局总表

| 格式 | 布局（bits[31:6]=payload，bits[5:1]=class，bit0=0） |
|---|---|
| R3 | rd[31:26], rs1[25:20], rs2[19:14], funct[13:6] |
| CSEL | rd[31:26], rs1[25:20], rs2[19:14], cr[13:10], funct[9:6] |
| CSELI | rd[31:26], rs1[25:20], cr[13:10], imm10[9:0]? 见下 |
| I-ALU | rd[31:26], rs1[25:20], funct[13:10], imm10[9:0] |
| LOAD | rd[31:26], rs1[25:20], funct[13:11], imm11[10:0] |
| STORE | val[31:26], base[25:20], funct[13:11], imm11[10:0] |
| CSR | rd[31:26], rs1[25:20], csr11[13:3]? 见下 |
| BRANCH | rs1[31:26], rs2[25:20], off14[19:6] |
| BRANCH-Z | rs[31:26], funct[25:23], off17[22:6] |
| JAL | rd[31:26], off20[25:6] |
| JALR | rd[31:26], rs1[25:20], imm14[19:6] |
| BT | rs[31:26], bit[25:20], funct[19], off13[18:6] |
| SYS | funct[31:6] |
| T-U | rd[31:26], funct[25:23], imm17[22:6] |

> 注：位布局表在迁移时按实际编码器实现校对一次（CSELI/CSR 的字段切分需与 26 位 payload 对齐）。

## 4. 移除/变更项汇总

- 移除：FP load/store（8 条）、fmv.*（6 条）、movz/movk（2 条）、bgt/ble/bgtu/bleu 编码（4 条），ret 独立编码；
- 窄格式算术/FMA/比较全部移除（e4m3/e5m2/ue5m3 仅转换）；
- 分支：6 类 off14（±32KB，不需要松弛）；BT off13；BRANCH-Z off17；
- JAL/JALR 各 1 类，j/call/jr/ret 全为伪指令（rd=0 规则）；
- CSR：1 类，csr11 + funct3（2048 个 CSR）；
- T-U：1 类，lu12i/auipc，imm17；
- 类预算：21 已用 + 11 纯预留。

## 5. 迁移清单

1. 映射脚本：旧 CSV → v5（编码全重排；移除上述指令；改名 fma→fmadd、fgt 等伪指令）；
2. 重新生成 LLVM TableGen；
3. asm.mjs 改为读 CSV 生成的 JSON；
4. 模拟器 decode 重写（class/funct 表）；
5. 回归：编码/往返、三基准、LLVM MC/CodeGen；
6. ISA 手册更新。
