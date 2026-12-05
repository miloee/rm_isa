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
- 地址物化 `auipc+3addi`（4 条）vs RV 的 `auipc/lui+addi`（2 条）：静态指令里 addi 有 438 条来自这里，是剩余差距的最大来源；
- 无 slliw/srliw/sraiw：常量 i32 左移/逻辑右移要补 addiw 或 slli32+srli(32+k)；
- BranchFolding/块布局钩子未实现，块数偏多。

（i32 已在本轮成为合法类型，W 指令直接选择，详见 docs/RM-i32-legal-分析.md。）


## 动态执行统计（模拟器实测，2026-12-04 统一工具链后）

两侧条件完全对齐：同一份 LLVM 23.1.7、同一份 clang 通用 IR、同一 `-O2`、同一份 no-op 运行库、
同一个 `ld.lld`；RV 侧计数在第一次写 `tohost` 之前截止，排除 HTIF 停机自旋。

| 基准（-O2） | RM 指令 | RV64GC 指令 | RM 条件分支 | RV 条件分支 | RM 跳转 | RV 跳转 |
|---|---|---|---|---|---|---|
| CoreMark（10 iter） | 1,298,092 | 877,024 | 172,676 | 167,478 | **19,460** | 29,312 |
| Dhrystone（300 runs） | 221,093 | 136,089 | 24,969 | 10,209 | **7,043** | 3,672 |

- **跳转数 RM 已经低于 RV64GC**（CoreMark 19,460 vs 29,312，−34%）——这是分支折叠/块布局钩子生效的直接结果；
- 条件分支：CoreMark 基本持平（+3%），Dhrystone 偏多（2.4×），原因是 Dhrystone 的短判断被 W 指令/条件选择改写后仍有分支密度；
- 总指令数仍多 60–69%：无压缩编码（RV 用 C 扩展把常见指令压到 16 位，**动态条数不变但静态小**）、
  地址物化 4 条 vs 2 条、i32 扩展仍需移位对。

## 静态统计（最新，CoreMark+Dhrystone+LINPACK 合计）

| 指标 | RM | RV64GC | 差异 |
|---|---|---|---|
| 指令数 | 5258 | 4471 | +17.6%（会话开始时 6628，+48.2%） |
| 条件分支 | 338 | 371 | −33 |
| 跳转/调用 | 370 | 393 | −23 |

本轮优化（已提交）累计效果：

| 提交 | 内容 | 静态指令 | 动态 CoreMark (-O2) |
|---|---|---|---|
| 24bb933（起点） | zext/sext.bh + 调用保留掩码 | 6628 | 1,570,760 |
| f3193f3 | 分支四钩子 + 条件分支 isBarrier + csel | 6250 | 1,472,061 |
| cfbbc61 | W 指令 / addiw=sext.w / fsgnj / clz 等 | 6205 | 1,456,004 |
| fae0575 | 编译器零寄存器 r63 | 6014 | 1,376,788 |
| a14cac6 | GlobalMerge + 地址基址/偏移拆分 | 5918 | 1,298,092 |
| edcc733 | 常量移位用 SLLI/SRLI/SRAI | 5795 | 1,348,034 |
| a0d8322 | 常量物化选最短编码（32 位形式/移位因式分解） | 5729 | 1,345,187 |
| 937919d | i32 合法化（W 指令 + 符号扩展形态，i8/i16 提升到 i32） | 5258 | 1,217,546 |

注：表中的静态数字都来自 `_tools/rm-vs-rv-static.py`（CoreMark+Dhrystone+LINPACK 三项合计，
同一份 IR、同一 -O2、llc 目标分别为 rm 与 riscv64+GC）。
## 复现

```
bash _tools/build-cmp-bench.sh     # 构建 RM 与 RV64 对比 ELF（同一 IR/优化级别/no-op 运行库）
bash _tools/run-cmp-bench.sh       # RM 用模拟器 --stats；RV 用 spike --log-commits
python3 _tools/rv-log-count.py /tmp/rv_coremark.log /tmp/rv_dhrystone.log
```

（注：RV 侧编译用 riscv64-linux-gnu-gcc 处理运行库，RM 侧运行库经 clang→llc；两边都是 -O2。）

## i32 原生类型（937919d）

i32 现在是合法类型（i8/i16 提升到 i32），寄存器里的 i32 值恒为符号扩展形态：

| 指标 | 改前 | 改后 |
|---|---|---|
| 静态指令（三基准合计） | 5729（+28.1% vs RV） | **5258（+17.6%）** |
| 动态 CoreMark -O2 | 1,345,187 | **1,217,546（−9.5%）** |
| 动态 Dhrystone -O2 | 265,715 | **240,351（−9.5%）** |
| 静态条件分支 / 跳转 | 336 / 368 | **338 / 370**（RV 371 / 393） |

关键收益：i32 运算直接用 addw/subw/mulw/sllw/sraw/divw/remw；i32→i64 符号扩展零指令；
trunc i64→i32 一条 addiw；无符号比较用 sltu/bltu（sext32 是 u32→u64 的保序嵌入，无需补零扩展）。

**遗留**：core_util 133→156（纯 i8/i16 代码，旧的 i64 融合技巧不再命中）；
rmsim 与 spike-rm 的 srlw/divuw/remuw 只做零扩展（与 ISA 手册“W 结果符号扩展”不符），
选择器暂时各补一条 addiw 兼容两种行为，修好模拟器后可去掉。

## 热循环优化轮（b783ef0 + 463d663，2026-12-05）

逐函数动态剖析（`_tools/dyn-fn-cmp.py`）定位到热循环里的系统性浪费：TableGen 把全部
指令标成有副作用（MachineLICM 失效）、零比较反复物化、`(zext i32 x)<<k` 发三条移位、
LSR 把指针归纳变量改写成 base+index、循环携带的 i8 值多一条 `zext.b`。详见新增
`docs/RM-热循环优化.md`。三基准合计：

| 指标 | 改前 | 改后 |
|---|---|---|
| 静态指令（三基准合计） | 5258（+17.6% vs RV） | **4988（+11.6%）** |
| 动态 CoreMark -O2 | 1,217,544 | **1,055,489（−13.3%）** |
| 动态 Dhrystone -O2 | 240,351 | **197,683（−17.8%）** |
| 同 IR 对比 CoreMark RM/RV | 1,111,896 / 877,024（+26.8%） | **923,111 / 877,024（+5.2%）** |
| 同 IR 对比 Dhrystone RM/RV | 196,709 / 136,089（+44.5%） | **164,480 / 136,089（+20.9%）** |
| 静态条件分支 / 跳转 | 340 / 376 | **340 / 376**（RV 371 / 393） |

验收：`bash _tools/accept-all.sh --full` → PASS=20 FAIL=0；uint-check PASS=18、
i32-ops FAIL=0、C 套件 17/17（-O0/-O2/-Os）、三基准 CRC 全对、随机差分 30/30。
