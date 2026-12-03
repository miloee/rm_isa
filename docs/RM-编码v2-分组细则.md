> **已被取代**：最终编码规范见 [RM-编码规范-v1.md](RM-编码规范-v1.md)。本文件仅保留为历史讨论记录。

# RM 编码 v2 定稿草案（标量 32 位；bit0=长度位）

> 版本：v3.0（2026-12-03，综合全部已确认决策）
> - bit0：0=32 位标量指令，1=64 位扩展指令（向量/协处理器，暂不设计）；不做 16 位压缩。
> - 标量浮点**完整支持 h/bf/s/d 四种格式**（算术、FMA、比较、转换）；
>   **e4m3/e5m2/ue5m3 只做量化/反量化转换**，不做算术/FMA/比较。
> - 浮点 load/store、fmv.* 移除；跳转/CSR/FP 命名按 RISC-V 风格。
> - 标量 major 为偶数，class = major[6:1]（64 类，每类 1 个 major、127 个 funct 槽）。

## 1. 类/槽表（class = major >> 1）

| class | major | 布局 | 内容（funct） |
|---|---|---|---|
| 0 | 0x00 | R3 | 整数 ALU 0-15、位操作 16-30、一元/伪操作 31-37 |
| 1 | 0x02 | R3 | FP 算术：funct = fmt(2)<<4 \| op(4)；fmt 0=h,1=bf,2=s,3=d；op 0 add,1 sub,2 mul,3 div,4 min,5 max,6 sgnj,7 sgnjn,8 sgnjx,9 sqrt |
| 2 | 0x04 | R3 | FP FMA：funct = fmt(2)<<2 \| op(2)；op 0 fmadd,1 fmsub,2 fnmadd,3 fnmsub |
| 3 | 0x06 | R3 | FP 比较：funct = fmt(2)<<3 \| cond(3)；cond 0 feq,1 flt,2 fle |
| 4 | 0x08 | R3 | 整数↔FP 转换：funct = fmt(2)<<2 \| kind(2)；kind 0 i→f(s),1 i→f(u),2 f→i(s),3 f→i(u) |
| 5 | 0x0A | R3 | FP↔FP 转换/量化反量化：funct = src(3)<<3 \| dst(3)；格式 s=0,d=1,h=2,bf=3,e4m3=4,e5m2=5,ue5m3=6 |
| 6 | 0x0C | R3 | fclass：funct 0 h,1 bf,2 s,3 d |
| 7 | 0x0E | R3 | 索引 load/store（0-10）、AMO（16-33，宽度位 bit0）、CAS（34-35）、ldp/stp（36-37） |
| 8 | 0x10 | CSEL | 0 csel, 1 cmov |
| 9 | 0x12 | CSELI | 0 cseli |
| 10 | 0x14 | I8F | ALU 立即数：funct4 + imm8；0 addi,1 andi,2 ori,3 xori,4 slti,5 sltiu,6 addiw,7 slli,8 srli,9 srai |
| 11 | 0x16 | LOAD | funct3 + imm9（立即数按访问大小缩放）：0 lb(×1),1 lbu(×1),2 lh(×2),3 lhu(×2),4 lw(×4),5 lwu(×4),6 ld(×8),7 **ldp(×8)** |
| 12 | 0x18 | STORE | funct3 + imm10（立即数按访问大小缩放）：0 sb(×1),1 sh(×2),2 sw(×4),3 sd(×8),4 **stp(×8)**,5-7 预留 |
| 13 | 0x1A | CSR（寄存器形式） | csr10 + funct2：0 csrrw,1 csrrs,2 csrrc |
| 14 | 0x1C | CSR（立即数形式） | csr10 + funct2：0 csrrwi,1 csrrsi,2 csrrci |
| 15 | 0x1E | BRANCH（双寄存器条件分支） | rs1[31:26], rs2[25:20], off10[19:10], funct3[9:7]；funct 0 beq,1 bne,2 blt,3 bge,4 bltu,5 bgeu,6-7 预留；off10×4 = ±2KB（需分支松弛） |
| 16 | 0x20 | BRANCH-Z（与 0 比较分支） | rs[31:26], off16[25:10], funct3[9:7]；funct 0 beqz,1 bnez,2 bltz,3 bgez,4 blez,5 bgtz,6-7 预留；off16×4 = ±128KB |
| 17 | 0x22 | JAL（直接跳转+链接） | rd[31:26], off19[25:7]（×4，±2MB）；j = jal r0（伪），call = jal ra（伪） |
| 18 | 0x24 | JALR（间接跳转+链接） | rd[31:26], rs1[25:20], imm13[19:7]（字节，±4KB）；jr = jalr r0, rs, 0（伪），ret = jalr r0, ra, 0（伪） |
| 19 | 0x26 | BT（位测试分支） | rs[31:26], bit6[25:20], off10[19:10], funct3[9:7]；funct 0 tbz, 1 tbnz；±2KB（需松弛） |
| 20 | 0x28 | SYS | funct[13:7]：0 ecall,1 ebreak,2 wfi,3 fence,4 fence.i,5 pause,6 rdcycle,7 rdtime |
| 21 | 0x2A | T-U（PC 相对/上高位立即数） | rd[31:26], imm18[25:8], funct3[7:5]；funct 0 lu12i, 1 auipc, 2-7 预留 |




| 22-23 | 0x2C-0x2E | — | **按族备用**：JALR 扩展、BRANCH 新条件 |
| 24-63 | 0x30-0x7E | — | **纯预留（40 类）** |

> 说明：CSR 采用方案 A：csr10（1024 个 CSR：priv 2 位 + index 8 位）+ funct2，寄存器/立即数形式各占 1 类。

## 2. 指令命名（RISC-V 风格）

| 类别 | 指令名 |
|---|---|
| FP 算术 | fadd/fsub/fmul/fdiv/fmin/fmax/fsgnj/fsgnjn/fsgnjx/fsqrt .h/.bf/.s/.d |
| FP FMA | fmadd/fmsub/fnmadd/fnmsub .h/.bf/.s/.d |
| FP 比较 | feq/flt/fle .h/.bf/.s/.d（fne/fgt/fge 为伪指令） |
| FP 转换 | fcvt.<dst>.<src>（如 fcvt.s.d、fcvt.d.s、fcvt.bf16.s、fcvt.s.e4m3、fcvt.e4m3.s 等） |
| 整数↔FP | fcvt.<fmt>.<int> / fcvt.<int>.<fmt>（如 fcvt.s.w、fcvt.w.s） |
| fclass | fclass.h/.bf/.s/.d |
| 跳转 | j, jal, jalr, jr, ret（伪指令） |
| 条件分支 | beq, bne, blt, bge, bltu, bgeu；beqz, bnez, bltz, bgez, blez, bgtz |
| CSR | csrrw, csrrs, csrrc, csrrwi, csrrsi, csrrci |
| 条件执行 | csel, cmov, cseli |

伪指令：bgt/ble/bgtu/bleu（交换）、fne/fgt/fge（feq/flt/fle 的取反/交换）、call sym（=jal ra, sym）、j off（=jal r0, off）、jr rs（=jalr r0, rs, 0）、ret（=jalr r0, ra, 0）。

**跳转类 rd=0 规则**：对 JAL/JALR，rd 字段为 0 表示**不写目的寄存器**（不链接）。其他指令类型里 r0 仍是可写的普通条件寄存器。

## 3. 格式布局

| 格式 | 位布局 |
|---|---|
| R3 | rd[31:26], rs1[25:20], rs2[19:14], funct[13:7], major[6:0] |
| CSEL | rd[31:26], rs1[25:20], rs2[19:14], cr[13:10], funct[9:7], major[6:0] |
| CSELI | rd[31:26], rs1[25:20], imm8[19:12], cr[11:8], bit7 保留, major[6:0] |
| I8F | rd[31:26], rs1[25:20], imm8[19:12], funct[11:8], bit7 保留, major[6:0] |
| LOAD | rd[31:26], rs1[25:20], imm9[19:11]（按 funct 的访问大小缩放）, funct3[10:8], bit7 保留, major[6:0] |
| STORE | rd[31:26](值), rs1[25:20](基址), imm10[19:10]（按 funct 缩放）, funct3[9:7], major[6:0] |
| CSR | rd[31:26], rs1[25:20], csr10[19:10], funct[9:8], bit7 保留, major[6:0] |
| BRANCH | rs1[31:26], rs2[25:20], off10[19:10], funct3[9:7], major[6:0] |
| BRANCH-Z | rs[31:26], off16[25:10], funct3[9:7], major[6:0] |
| JAL | rd[31:26], off19[25:7], major[6:0] |
| JALR | rd[31:26], rs1[25:20], imm13[19:7], major[6:0] |
| BT | rs[31:26], bit6[25:20], off10[19:10], funct3[9:7], major[6:0] |
| T-U | rd[31:26], imm18[25:8]（解释由 funct3 决定）, funct3[7:5], major[6:0]：lu12i/auipc 用 imm18<<12（±512MB）；movz/movk 用 imm18 = sh[17:16]<<16 \| imm16 |
| SYS | funct[13:7], rd/rs1 视指令, major[6:0] |

## 3.1 ldp/stp 归入 load/store 类（已确认）

- **ldp 放在 LOAD 类 funct 7，stp 放在 STORE 类 funct 4**，不再单独占 P 类；
- 立即数规则：**偏移以“访问粒度”为单位**（lb ×1、lh ×2、lw ×4、ld ×8、ldp ×8；store 同理），
  这样同一类内所有访存指令共用一条“按访存大小缩放”的规则，编解码一致；
- 范围：LOAD imm9 → lb ±256B、lh ±512B、lw/ld ±1–2KB；ldp ±2KB；STORE imm10 → 最大 ±4KB；
- 对齐：ldp 要求 rd 为偶数、地址 8 字节对齐；stp 同理。

## 3.1.1 立即数装载：RISC-V 风格（已确认）

- **删除 movz/movk**（ARM 风格，RISC-V 没有）；常量/地址用 **lu12i + addi（+ 移位/或）** 拼装；
- T-U 类只保留 **lu12i（funct 0）** 与 **auipc（funct 1）**，2-7 预留：
  - lu12i rd, imm：rd = sext(imm18) << 12（±512MB 的高位装载）；
  - auipc rd, imm：rd = PC + (sext(imm18) << 12)（PC 相对地址）；
- 汇编器提供 **li rd, imm** 伪指令，按 RISC-V 风格展开：
  - 32 位：lu12i(hi20) + addi(lo12)（lo12 符号扩展，必要时 hi 加 1 修正）；
  - 64 位：32 位拼装 + slli 32 + 或，更大常量再由多条 lu12i/addi 组合；
- LLVM 常量物化（materialize）与 rmcc 的 loadImm64 按同样序列生成；
- 代价：lu12i/auipc 范围 ±512MB（够用）；每条 lu12i 都是整寄存器写（没有 MZ 的移位写高位语义）；
- 相比 RISC-V（LUI、AUIPC 各占一个 major），RM 用 **1 个类**装两者，仍更省。

## 3.2 控制流格式分组（RISC-V 式，已确认）

- 条件分支统一格式 BRANCH：rs1/rs2/off10/funct3，6 个条件在一个类里；
- 与 0 比较分支 BRANCH-Z：rs/off16/funct3（RM 无恒零寄存器，不能像 RISC-V 那样用 beq rs,x0，所以单独一个格式类）；
- JAL（rd + off19）、JALR（rd + rs1 + imm13）各一个类；j/call/jr/ret 全是伪指令（依赖 rd=0 不写规则）；
- BT 一个类（funct3 区分 tbz/tbnz）；
- **BRANCH（±2KB）与 BT（±2KB）需要分支松弛**：超范围时编译器/汇编器合成
  “反向条件分支 + JAL” 或 “JAL + 反向分支” 的长跳序列。

## 4. FP 指令子集（v3）

- 完整算术：只有 h、bf、s、d 四种格式；
- e4m3/e5m2/ue5m3：**只有转换**（量化/反量化），没有算术、FMA、比较、sqrt；
- 整数↔FP 转换：h/bf/s/d 四种格式 × 4 种方向（i→f 有/无符号、f→i 有/无符号）；
- FP↔FP 转换：覆盖 7 种格式之间的合法组合（含 fp8 ↔ s/d/h/bf 的量化/反量化）；
- fne/fgt/fge 为伪指令（feq/flt/fle 取反/交换），不占编码；
- 舍入/饱和由 fcsr 的控制 + 转换规则决定，不设独立“饱和变体”指令；
- widen mul/add/FMA：标量不做，留给将来的 64 位向量指令空间。

## 5. 迁移清单

1. 映射脚本重写 CSV → v3（去掉 FP 访存、fmv、窄格式算术；改名 fma→fmadd 等）；
2. 重新生成 LLVM TableGen；
3. asm.mjs 改为读 CSV 生成的 JSON；
4. 模拟器 decode 重写（按 class/funct 表）；
5. 回归：编码/往返、三基准、LLVM MC/CodeGen；
6. 更新 ISA 手册。

## 6. 待确认

1. CSR 方案 A（csr10，1024 个 CSR）——若无异议按此定稿；
2. 窄格式转换是否全部列出（7×7 组合里只列需要的）——按需裁剪；
3. 标量 widen 不做（放向量）。
