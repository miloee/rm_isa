# ISA 改进提案：I-ALU 立即数扩到 12 位（为超越 RISC-V 服务）

> 目标：让一条 `auipc + addi` 就能完成符号地址物化（现在要 4 条），
> 同时让 ±2048 内的小常量一条指令完成。收益稳定、规则简单，代价是改编码表。

## 1. 问题

当前 class 2（ALU/CSEL）payload 28 位：

```
subop0 (I-ALU):  rd6 | rs1 6 | subop=0 | funct4 4 | imm11 11
subop1 (CSEL) :  rd6 | rs1 6 | subop=1 | funct2 2 | rs2/cr/imm7 ...
```

`addi` 的立即数只有 **11 位有符号 [-1024,1023]**。于是：

- 全局地址必须 `auipc(hi18<<12) + 3×addi`：因为 `auipc` 基址恒为 4096 的倍数，
  余数 `Lo = V - (Hi<<12)` 落在 [-2048,2047]，而两条 addi 最多覆盖 [-2048,2046]
  （Lo=2047 这一种余数无解），所以只能固定 3 条 addi。

- 小常量上限只有 1023，1024..2047 要两条指令。

## 2. 提案

把 class 2 改成 **只放 I-ALU、立即数扩到 12 位**；把 CSEL/CMOV/CSELI 移到
class 0 的空闲 group（R3 格式天然适合：三个寄存器操作数 + 4 位条件寄存器）。

### 2.1 class 2：I-ALU（rd6 | rs1 6 | funct4 | imm12）

```
 bits[31:26] rd
 bits[25:20] rs1
 bits[19:16] funct4
 bits[15:4]  imm12   (有符号，-2048..2047)
```

funct4 与现在一致（保持“编号有规律”）：

| funct4 | 指令 | 立即数语义 |
|---|---|---|
| 0x0 | addi | imm12 |
| 0x1 | andi | imm12 |
| 0x2 | ori  | imm12 |
| 0x3 | xori | imm12 |
| 0x4 | slti | imm12 |
| 0x5 | sltiu | imm12 |
| 0x6 | addiw | imm12（结果符号扩展到 64 位） |
| 0x7 | slli | imm 取低 6 位 |
| 0x8 | srli | imm 取低 6 位 |
| 0x9 | srai | imm 取低 6 位 |
| 0xA-0xF | 预留 | — |

### 2.2 CSEL/CMOV/CSELI 移到 class 0 group 6

class 0 是 R3 格式：`funct8 = group3<<5 | op5`，group 6、7 目前预留。

```
group 6:
  op5 0: csel  rd, rs1, rs2, cr   ; cr 放 flags2 + op5 高位？
```

问题：R3 布局里没有 4 位 cr 字段。可用 `flags2`（现在整数保留=0）放 cr 的低 2 位，
再借 op5 的最高 2 位放 cr 的高 2 位——但这会让 op5 只余 3 位可用，编号不整齐。

更规整的做法：**group 6 改为“条件选择”专用布局**（同类内允许不同 payload 解释，
与 class 1 的 flags2=fmt 是同一种做法）：

```
group6 form: rd6 | rs1 6 | rs2 6 | cr4 4 | op2 2 | flags2(保留=0)
              op2: 0 csel, 1 cmov, 2 cseli, 3 预留
```

这样 csel/cmov/cseli 共用一套布局，cr 固定 4 位，op 编号 0/1/2 连续，符合
“同族连续、编号有规律”。

## 3. 收益

| 项 | 现在 | 提案后 |
|---|---|---|
| 全局地址物化 | auipc+3×addi（4 条 / 16 字节 / 1 个 16 字节重定位） | auipc+addi（**2 条** / 8 字节 / 1 个 8 字节重定位） |
| 小常量 1024..2047 | 2 条 | 1 条 |
| 栈帧调整 >1023 | 4 条 | 2 条 |
| 静态指令（CoreMark+DH+LP） | 5729 | 预估 **−500 左右（≈ −9%）** |

配合 i32 原生类型（另一路在做），这是把 RM 拉到 RV64GC 以下的两根支柱。

## 4. 需要同步修改的地方（改编码必须全链路一致）

1. `RM-ISA-Manual.adoc` 6.x/7.x 与 `docs/RM-编码规范-v1.md`（class 2 布局、funct 表、CSEL 迁到 class0 group6）；
2. `RMInstrFormats.td` / `RMInstrInfo.td`（类定义、操作数、汇编串）；
3. `RMMCCodeEmitter` / `RMAsmParser`（编码、立即数范围校验）、`RMInstPrinter`（打印）；
4. `RMAsmPrinter` 的 LA_CG 展开（4 条 → 2 条）、`RMFixupKinds`（重定位尺寸 16→8）、`lld/ELF/Arch/RM.cpp`（拆 hi/lo 两段，Lo 直接是 12 位有符号）；
5. **两个模拟器**（rmsim 的 decode/exec、spike-rm 的 rm_decode/rm_exec_int）：class2 立即数 12 位、CSEL 新位置；
6. 测试向量 `RM-Test-Vectors-v13.csv`（300 条编码全部变，需要重新生成/校验）；
7. `_tools/check-encodings-v13.py`、`check-roundtrip-v13.py`、`check-pseudo-v13.py`、`check-elf-v13.py`、`check-linked-elf.py`。

## 5. 风险与回退

- 编码变更是破坏性变更：所有既有 .o/.elf 都不兼容，需要全量重跑验收；
- 建议在独立分支/独立提交序列里做，每步都跑 `accept-all.sh --full`；
- 若 12 位立即数导致某条指令编码冲突（funct4 0..9 与 CSEL 迁移后的空间需要重新审计），
  退回 11 位方案，只保留“CSEL 迁 group6”这一半（它本身能简化 CSEL 的寄存器约束）。

## 6. 结论

这是“超越 RISC-V”路线里唯一必须动 ISA 的一项，规则简单（一条指令多一位立即数，
CSEL 家族整体搬家到空闲 group，保持编号连续）。等你确认后我按第 4 节的顺序实施。
