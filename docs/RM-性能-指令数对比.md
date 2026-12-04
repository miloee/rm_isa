# RM vs RISC-V 指令数/分支数对比（静态）

## 方法

同一份 LLVM 23.1.7（官方构建，同时含 RISCV 与 RM target）、同一份 clang 通用 IR、同一 `-O2`：

```
llc -mtriple=rm       -O2 -filetype=obj   # RM
llc -mtriple=riscv64  -O2 -mattr=+m,+a,+f,+d,+c -filetype=obj  # RV64GC（含压缩指令）
llvm-objdump -d --no-show-raw-insn         # 统计 .text 指令数 / 条件分支 / 跳转
```

统计对象：CoreMark（6 个编译单元）、Dhrystone（2 个）、LINPACK（1 个）。
脚本：`_tools/rm-vs-rv-static.py`。

## 结果（-O2，静态 .text）

| 模块 | RM 指令/条件分支/跳转 | RV64GC 指令/条件分支/跳转 |
|---|---|---|
| coremark/core_main | 815 / 44 / 104 | 578 / 46 / 66 |
| coremark/core_list_join | 1000+ / 97 / 151 | 725 / 107 / 60 |
| coremark/core_matrix | 900+ / 48 / 68 | 620 / 53 / 35 |
| coremark/core_state | 500+ / 46 / 86 | 404 / 46 / 43 |
| coremark/core_util | 168 / 6 / 15 | 111 / 6 / 10 |
| coremark/portme | 32 / 2 / 8 | 14 / 2 / 6 |
| dhrystone/dhry_pack_1 | 988 / 9 / 105 | 691 / 12 / 100 |
| dhrystone/dhry_pack_2 | 135 / 4 / 16 | 88 / 8 / 12 |
| linpack/linpack | 1777 / 69 / 95 | 1240 / 91 / 61 |
| **合计** | **6628 / 325 / 648** | **4471 / 371 / 393** |

（各模块数字为当前优化后的近似值；以脚本实时输出为准。）

## 结论

- RM **指令数比 RV64GC 多约 48%**（6628 vs 4471）；
- RM 的**条件分支更少**（325 vs 371，约 -12%），因为 ISA 用融合的比较+分支；
- RM 的无条件跳转/调用更多（648 vs 393），主要原因是机器基本块数更多（412 vs 265）——BranchFolding/块布局钩子尚未实现；
- 动态执行步数（spike-rm `--stats`，含运行库）：CoreMark 10 iterations -O2 从优化前 2,524,951 降到 **1,570,760**（-37.8%），Dhrystone 300 runs -O2 从 317,027 降到 **288,731**（-8.9%）。

## 已做优化（本轮）

1. **i32 零扩展掩码**：legalizer 对 i32 zext 生成 `AND x, 0xFFFFFFFF`，原来要物化 0xFFFFFFFF（约 18 条指令）；改为 `SLLI+SRLI` 两条（i8/i16 直接用 `zext.b/zext.h`）。
2. **i8/i16 符号扩展**：`sext.b/sext.h` 单指令（原来 SLLI+SRAI 两条）。
3. **i8/i16 截断**：`zext.b/zext.h` 单指令。
4. **调用保留寄存器掩码**：`getCallPreservedMask` 原来返回全 0（调用破坏一切），改为与 CSR_RM 一致。
5. **callee-saved 寄存器实验**：增加 r17/r19/r20/r29/r30/r31 反而使动态步数变差（64 个 GPR 寄存器压力很低，序言/尾声保存开销大于收益），最终保持只有 sp。

## 仍存在的结构性差距

- 无压缩指令（RM 定长 32 位 vs RV64GC 的 C 扩展）；
- 无零寄存器 + 无单指令小常量（RV：`li`/`addi rd, zero, imm` 1 条；RM：`lu12i+addi` 2 条）；
- 地址物化 `auipc+3addi`（4 条）vs RV 的 `auipc/lui+addi`（2 条）；
- 无 `.w` 运算，i32 运算/扩展需要额外移位；
- BranchFolding/块布局钩子未实现，块数偏多。


## 动态执行统计（模拟器实测）

模拟器已扩展 `--stats`：在原有 steps 之外输出执行过的 `branches`（条件分支+jal/jalr）、
`condbr`（条件分支）、`taken`（taken 的条件分支）、`jumps`（jal/jalr）。rmsim 与 spike-rm 计数一致。

RV64GC 基线：同一份 LLVM 23.1.7、同一份 clang 通用 IR、同一 -O2、同一份 no-op 运行库（不打印/不做系统调用），
`llc -mtriple=riscv64 -mattr=+m,+a,+f,+d,+c -code-model=medium` → riscv64-linux-gnu-ld → spike（rv64gc），
用 `--log-commits` 日志统计（脚本 `_tools/rv-log-count.py`）。

| 基准（-O2） | RM 指令 | RV64GC 指令 | RM 条件分支 | RV 条件分支 | RM 跳转 | RV 跳转 | RM 分支合计 | RV 分支合计 |
|---|---|---|---|---|---|---|---|---|
| CoreMark（10 iter） | 1,539,068 | 879,995 | 172,676 | 167,478 | 106,557 | 32,282 | 279,233 | 199,760 |
| Dhrystone（300 runs） | 243,013 | 144,995 | 24,969 | 15,609 | 14,251 | 6,875 | 39,220 | 22,484 |

- RM 动态指令数比 RV64GC **多 68%–75%**；
- 条件分支：CoreMark 多 3%（几乎相同），Dhrystone 多 60%；
- 跳转（调用+返回+无条件跳转）：RM 多 3–4 倍，主因是机器基本块布局/分支折叠未实现（块数多）与常量/地址物化多出的指令。

**结论：动态执行层面 RM 的指令数和分支数都多于 RV64GC，不存在“比 RV 少”的情况。**

## 复现

```
bash _tools/build-cmp-bench.sh     # 构建 RM 与 RV64 对比 ELF（同一 IR/优化级别/no-op 运行库）
bash _tools/run-cmp-bench.sh       # RM 用模拟器 --stats；RV 用 spike --log-commits
python3 _tools/rv-log-count.py /tmp/rv_coremark.log /tmp/rv_dhrystone.log
```

（注：RV 侧编译用 riscv64-linux-gnu-gcc 处理运行库，RM 侧运行库经 clang→llc；两边都是 -O2。）
