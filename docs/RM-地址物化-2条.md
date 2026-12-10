# RM 地址物化从 3 条压到 2 条（auipc 移位 12 → 11）

> 目标：让一条 `auipc` + 一条 `addi` 就能物化符号地址，把静态指令数再压 2.7%。
> 结论：全套基准静态指令 **4466 → 4347（−119 条，−2.7%）**，对 RV64GC 的差距
> 从 **−5** 扩大到 **−124（−2.8%）**；`accept-all.sh --full` PASS=22 FAIL=0。

## 1. 为什么原来是 3 条

RM 的 I-ALU 立即数只有 **11 位有符号**（`imm11[14:4]`，范围 [−1024, 1023]），
而 `auipc` 的语义是 `rd = pc + sext(imm18) << 12`，基址恒为 4096 的倍数。
于是

    delta = S + A - P
    hi = (delta + 2048) >> 12     # 4096 的倍数
    lo = delta - (hi << 12)       # 落在 [-2048, 2047]

`lo` 有 12 位有效范围，一条 11 位 addi 装不下，只能拆成两条（还额外有
`lo == 2047` 要编成 `addi 1023 + bseti rd, rd, 10` 的特例）。

实测：全套基准 **119 个地址物化点**，反汇编里对应 **238 条** `addi rd, rd, 0`
占位（= 2 × 119），其中一条是纯浪费。

## 2. 改法：只动 auipc 的移位量

把 `auipc` 的语义从 `pc + sext(imm18) << 12` 改成 `pc + sext(imm18) << 11`：

    hi = (delta + 1024) >> 11     # 2048 的倍数
    lo = delta - (hi << 11)       # 必然落在 [-1024, 1023]，一条 addi 装得下

- 编码位宽完全不变，只是移位量的语义变了；
- 可达范围 ±256MB（我们的镜像 <1MB，绰绰有余）；
- `lu12i`（绝对地址 / 常量物化）**保持 <<12 不变**，所以常量物化、
  栈调整、绝对重定位（R_RM_ADDR）都不受影响。

这是最小改动面：只碰 PC 相对这一条路径。

## 3. 改了哪些地方

| 文件 | 改动 |
|---|---|
| `RM-Tools/sim/sim.cpp` | `auipc` 执行时移位 11（`lu12i` 不动） |
| `_tools/spike-rm/rm/rm_exec_sys.cc` | 同上（第二个模拟器，双预言机） |
| `CodeGen/RMAsmPrinter.cpp` | `LA_CG` 展开成 auipc + **1** 条 addi |
| `AsmParser/RMAsmParser.cpp` | `la` 伪指令同样展开成 2 条 |
| `MCTargetDesc/RMAsmBackend.cpp` | 新增 `patchPcrelAddrSeq`（2 条 / 8 字节）；绝对形式 `patchAddrSeq` 不变 |
| `M4/lld/ELF/Arch/RM.cpp` | `R_RM_PCREL_ADDR` 按 2 条补丁，bseti 特例整段删除 |
| `docs/RM-编码规范-v1.md` | 立即数范围表：auipc 单列 ±256MB |
| `_tools/check-linked-elf.py` | 解码器区分两种序列：auipc+addi（8 字节）与 lu12i+2×addi（12 字节） |

## 4. 收益

| 基准 | 改前 | 改后 | RV64GC | 差 |
|---|---|---|---|---|
| CoreMark | 2416 | 2370 | 2452 | −82 |
| Dhrystone | 774 | 714 | 779 | −65 |
| LINPACK | 1276 | 1263 | 1240 | +23 |
| **合计** | **4466** | **4347** | **4471** | **−124（−2.8%）** |

条件分支 343（RV 371）、跳转 374（RV 393）不变。

验收：`bash _tools/accept-all.sh --full` → PASS=22 FAIL=0，其中包括
两个模拟器对 CoreMark/Dhrystone/LINPACK 的结果一致性检查——auipc 语义改动
同时被两个独立模拟器验证过。

## 5. 剩余

LINPACK 仍 +23，全部集中在 `main` 的寄存器拷贝（RM 69 条 `mv` vs RV 22 条），
与地址物化无关。
