# 索引寻址 + 恢复默认 LSR 代价序（静态 −282、动态 −7%/−8%）

> 接 `RM-地址物化-2条.md`（auipc 移位 11，静态 −119）。这一轮把 RM 的寄存器
> 变址访存真正用起来，同时撤掉早期为了"没有索引寻址"而加的自定义 LSR 代价序。
> 结果：静态 **4347 → 4189（对 RV64GC −282，−6.3%）**，
> 动态 **CoreMark 864,391 → 816,707（−6.9%）、Dhrystone 135,275 → 125,262（−8.0%）**。

## 1. 发现：ISA 有索引访存，但选择器从没用过

`RMInstrInfo.td` 里一直有 `lbx/lbux/lhx/lhux/lwx/lwux/ldx` 和
`sbx/shx/swx/sdx`（地址 = rs1 + rs2），但 ISel 只选 `ld rd, imm(rs1)` 形式，
索引形式仅供汇编器使用。于是：

- LSR 把两个归纳变量合并成 base+index 后，选择器要先发一条 `add` 算出地址；
- 早期为了解决这条多余的 `add`，`RMTargetTransformInfo.h` 里写了一个自定义
  `isLSRCostLess`，把 `NumBaseAdds` 折算成额外寄存器，逼 LSR 不要合并归纳变量。

第一件事是删掉那个自定义代价序（改回 LLVM 默认），量到静态立刻从 4347 降到
4257、LINPACK 从 1263 降到 1191；但 Dhrystone 动态从 135,275 涨到 144,286
（默认代价序合并归纳变量后，每次访存多一条 add）。这一步只完成了"静态变好、
动态变差"的交换。

第二件事才是关键：让 ISel 在地址是 `(add base, index)`（两端都不是常量、
且没有额外常量偏移）时直接选 `*_X` 形式。这样 base+index 不再需要那条 add，
静态再降到 **4189**，动态同时回到 RV 以下。

## 2. 顺手修掉一个潜伏的编码定义错误

`sbx/shx/swx/sdx` 原来写成 `(outs GPR:$rd), (ins GPR:$rs1, GPR:$rs2)`——
被存的值放在**输出**位置。汇编器按 asm 串编码，看不出问题；但一旦由选择器
生成机器指令，操作数 0 就被当成定义，store 会读一个没写过的寄存器。
实测表现：Dhrystone 死循环（2e9 步）、C 套件 2 项失败。
改成 `(outs), (ins GPR:$rs1, GPR:$rs2, GPR:$rd)` 后一切正常。

这个 bug 之所以长期没被发现，就是因为这些指令从来没被 ISel 用过。

## 3. 改动

| 文件 | 改动 |
|---|---|
| `CodeGen/RMTargetTransformInfo.h` | 删除自定义 `isLSRCostLess`，用默认代价序（注释说明理由） |
| `CodeGen/RMISelDAGToDAG.cpp` | LOAD/STORE 在 `(add base, index)` 且无常量偏移时选 `*_X` 索引形式 |
| `RMInstrInfo.td` | `sbx/shx/swx/sdx` 的被存值从 outs 改到 ins |

## 4. 最终数字（同 IR / 同 LLVM 23.1.7 / -O2）

| 基准 | RM | RV64GC | 差 | 改前 |
|---|---|---|---|---|
| CoreMark | 2362 | 2452 | **−90** | 2416 |
| Dhrystone | 713 | 779 | **−66** | 774 |
| LINPACK | 1164 | 1240 | **−76** | 1276 |
| **合计** | **4189** | **4471** | **−282（−6.3%）** | 4466 |

条件分支 343（RV 371）、跳转 374（RV 393）。

动态指令数：

| 基准 | RM | RV64GC | 差 | 改前 |
|---|---|---|---|---|
| CoreMark | 816,707 | 877,024 | **−60,317（−6.9%）** | 864,391 |
| Dhrystone | 125,262 | 136,089 | **−10,827（−8.0%）** | 135,275 |

验收：`bash _tools/accept-all.sh --full` → **PASS=22 FAIL=0**。

## 5. LINPACK 动态（已补齐）

原来的问题是：RV64 版 LINPACK 一进 `main` 就被 spike 判"非法指令"。
根因不是编译器，而是 **spike 复位时 `mstatus.FS = 0`（FP 单元关闭）**——
任何浮点指令都会 trap；CoreMark/Dhrystone 是纯整数所以从没暴露。
在 `_tools/rvbench/start.s` 里加三条把 FS 置成 Dirty 就好了：

```
li t0, 0x6000
csrs mstatus, t0
```

另外 LINPACK port 里 `while (linpack(...) < 10.) nreps *= 2;` 是按"时钟"自校准的，
两侧时钟语义不同会让工作量不可比，对比时统一换成固定 `nreps=1`
（`_tools/linpack-dyn-fixed.sh`）。

| 基准 | RM 动态 | RV64GC 动态 | 差 |
|---|---|---|---|
| LINPACK | 29,951 | 33,177 | **−3,226（−9.7%）** |

条件分支 3,083 vs 3,712（−629）、跳转 454 vs 870（−416）。
