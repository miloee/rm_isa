# RM 指令集 —— 控制流指令（ARM 手册体例，编码规范 v1.3.1）

> 本文按 ARM Architecture Reference Manual 的体例，为控制流指令给出：
> **编码图**、**Decode（译码伪代码）**、**Operation（语义伪代码）**。
>
> **权威来源**：`docs/RM-编码规范-v1.md`（v1.3.1）、`RM-Test-Vectors-v13.csv`。
> `RM-ISA-Manual.adoc` 是 v0.1（2026-11-30，7 位 major、416 条的旧编码），
> **已过时**，不得作为实现依据。

## 0. 编码空间（v1.3.1）

| 项 | 规定 |
|---|---|
| 指令长度 | 32 位定长，4 字节对齐 |
| bit0 | 长度位：0 = 32 位标量，1 = 64 位扩展（预留） |
| class | **bits[3:1]**（8 类） |
| payload | bits[31:4]（28 位） |
| 通用寄存器 | 64 个 `r0`–`r63`，**无硬连零寄存器** |
| 链接寄存器 | `ra = r16`（汇编别名，非独立寄存器） |
| 标志寄存器 | **没有** |

控制流占两个 class：

| class | 名称 | payload 布局 | 内容 |
|---|---|---|---|
| 5 | BRANCH | rs1 6, rs2 6, funct4, off12 | 条件/零比较/位测试分支 |
| 6 | JAL/JALR | rd 6, subop 1, 21 位 | 直接/间接跳转与调用 |

---

## 1. class 5：BRANCH（funct4 + off12）

### 1.1 编码

```
 31    27 26    21 20    17 16            5 4  3   1 0
+--------+--------+--------+--------------+----+-----+---+
|  rs1   |  rs2   | funct4 |    off12       |class| 0 |
+--------+--------+--------+--------------+----+-----+---+
 31    26 25    20 19    16 15            4 3     1 0

rs1    : bits[31:26]
rs2    : bits[25:20]（零比较分支忽略；位测试分支用低 6 位作 bit 号）
funct4 : bits[19:16]
off12  : bits[15:4]，有符号，字节偏移 = off12 * 4，范围 ±8 KB
class  : bits[3:1] = 5
```

### 1.2 Decode

```
integer d = UInt(word);
if d<0> != 0 then UNDEFINED;            // 64 位扩展区
if d<3:1> != 5 then UNDEFINED;          // 不是 BRANCH
integer rs1   = d<31:26>;
integer rs2   = d<25:20>;
integer funct = d<19:16>;
integer offset = SignExtend(d<15:4>, 12) << 2;
```

### 1.3 Operation —— 双寄存器比较（funct 0–5）

```
case funct of
  0: cond = (X[rs1] == X[rs2]);              // beq
  1: cond = (X[rs1] != X[rs2]);              // bne
  2: cond = (SInt(X[rs1]) <  SInt(X[rs2]));  // blt
  3: cond = (SInt(X[rs1]) >= SInt(X[rs2]));  // bge
  4: cond = (X[rs1] <  X[rs2]);              // bltu
  5: cond = (X[rs1] >= X[rs2]);              // bgeu
if cond then PC = PC + offset;
```

### 1.4 Operation —— 与零比较（funct 6–11，rs2 忽略）

```
case funct of
  6:  cond = (X[rs1] == 0);                  // beqz
  7:  cond = (X[rs1] != 0);                  // bnez
  8:  cond = (SInt(X[rs1]) <  0);            // bltz
  9:  cond = (SInt(X[rs1]) >= 0);            // bgez
  10: cond = (SInt(X[rs1]) <= 0);            // blez
  11: cond = (SInt(X[rs1]) >  0);            // bgtz
if cond then PC = PC + offset;
```

### 1.5 Operation —— 位测试（funct 12–13，rs2 = bit 号 0–63）

```
boolean b = ((X[rs1] >> (rs2 & 63)) & 1) != 0;
case funct of
  12: cond = !b;                             // tbz
  13: cond =  b;                             // tbnz
if cond then PC = PC + offset;
```

### 1.6 说明

- funct 14–15 预留，译码到即为 UNDEFINED。
- 对称性：0–5 与 6–11 的条件顺序一致（eq,ne,lt,ge,ltu,geu ↔ ez,nz,ltz,gez,lez,gtz）。
- 示例：`beq r8, r9, +16` → `0x2090004a`；`beqz r8, +16` → `0x2006004a`；
  `tbz r8, 5, +16` → `0x205c004a`

---

## 2. class 6：JAL / JALR（subop1）

### 2.1 编码

```
 31    27 26 25 24      20 19      15 14            5 4  3   1 0
+--------+---+--+---------+---------+---------------+----+-----+---+
|   rd   |sub|        payload 21 位                 |class| 0 |
+--------+---+--+---------+---------+---------------+----+-----+---+

sub = 0（JAL）：  off21 占 bits[24:4]
sub = 1（JALR）： rs1 占 bits[24:19]，imm15 占 bits[18:4]
class = bits[3:1] = 6
```

### 2.2 Decode

```
integer d = UInt(word);
if d<0> != 0 then UNDEFINED;
if d<3:1> != 6 then UNDEFINED;
integer rd  = d<31:26>;
integer sub = d<25>;
if sub == 0 then
    integer offset = SignExtend(d<24:4>, 21) << 2;   // ±4 MB
else
    integer rs1 = d<24:19>;
    integer imm = SignExtend(d<18:4>, 15);            // ±16 KB
```

### 2.3 Operation —— JAL（sub = 0）

```
target = PC + offset;
if rd != 0 then X[rd] = PC + 4;      // rd = 0 表示不链接
PC = target;
```

### 2.4 Operation —— JALR（sub = 1）

```
target = X[rs1] + imm;
if rd != 0 then X[rd] = PC + 4;      // rd = 0 表示不链接
PC = target;
```

### 2.5 rd = 0 规则

> **JAL/JALR 的 rd = 0 表示"不写目的寄存器（不链接）"。**

这条规则与"RM 没有硬连零寄存器"**并不矛盾**，必须分清两件事：

1. 作为**数据寄存器**时，`r0` 是完全普通的寄存器，可以存任意值、参与任何运算；
2. 作为**跳转指令的链接目标字段**时，编码值 0 被定义为"丢弃链接"。

编译器永远不会把有用的值留在 `r0` 上再期待它保留——它只把 `r0` 写进
JAL/JALR 的 rd 字段来表达"不需要返回地址"。反过来，手写汇编若把 `r0` 用作
数据寄存器，只要不把它当 rd 传给 JAL/JALR，就没有任何特殊行为。

### 2.6 伪指令（汇编器展开）

| 伪指令 | 等价编码 | 说明 |
|---|---|---|
| `j label` | `jal r0, label` | 无条件跳转，不链接 |
| `call label` | `jal ra, label` | 直接调用 |
| `jr rs` | `jalr r0, rs, 0` | 间接跳转，不链接 |
| `ret` | `jalr r0, ra, 0` | 函数返回 |
| `bgt/ble/bgtu/bleu rs1, rs2, label` | `blt/bge/bltu/bgeu rs2, rs1, label` | 交换操作数 |

---

## 3. 偏移范围与截断规则

| 指令 | 字段 | 位数 | 缩放 | 范围 |
|---|---|---|---|---|
| BRANCH（全部） | off12 | 12 | ×4 | ±8 KB |
| JAL | off21 | 21 | ×4 | ±4 MB |
| JALR | imm15 | 15 | ×1 | ±16 KB |

> **超范围必须报错，不得静默截断高位。**
> 后端对超范围的 JAL 由分支放松插入长跳转序列；对 BRANCH 同理。
> 历史上 off 字段高位被截断导致过静默错跳（nsichneu）。

## 4. 与实现的对应关系

| 层 | 位置 |
|---|---|
| 指令定义 | `llvm-target/RM-mc/RMInstrFormats.td`（class 5 / class 6 格式类） |
| 编码器 | `RMMCCodeEmitter.cpp`（class = bits[3:1]） |
| fixup | `RMFixupKinds.h` / `RMAsmBackend.cpp`（off12 / off21 / imm15） |
| 链接重定位 | `R_RM_PCREL_12 / R_RM_PCREL_21 / R_RM_PCREL_15` |
| 模拟器 | `RM-Tools/sim/sim.cpp`（按 opcode 决定是否写链接，rd != 0 判定） |
| 一致性门禁 | `_tools/check-encodings-v13.py` / `check-roundtrip-v13.py` / `check-pseudo-v13.py`，均已纳入 `accept-all.sh` |