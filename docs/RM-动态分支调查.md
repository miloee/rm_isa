# 动态分支计数不一致的调查（未结案）

## 现象

同一份 IR、同一 LLVM、同一 -O2、同一 no-op 运行时：

| 基准 | RM 动态 condbr | RV64GC 动态 condbr | RM 动态跳转 | RV 动态跳转 |
|---|---|---|---|---|
| CoreMark | 172,676 | 167,478 | 20,796 | 29,312 |
| Dhrystone | **25,269** | **10,209** | **6,743** | **3,672** |
| LINPACK | 3,083 | 3,712 | 454 | 870 |

静态条件分支却是 RM 更少（合计 343 vs 371；Dhrystone 30 vs 33）。
Dhrystone 的动态相差 2.5 倍，与静态结构矛盾。

## 已排除的可能

1. **计数口径错**：用合成程序验证了两个计数器都正确——
   `li r1,100; loop: addi r1,r1,-1; bne r1,r63,loop` 在 rmsim 上是
   `steps=205 condbr=100`；RV 等价程序在 spike 上是 `instructions=213 condbr=100`。
2. **展开（unroll）**：RM 和 RV 两侧分别用 `-unroll-threshold=0/150/300/600/1000/1200`
   编译 Dhrystone，静态规模与动态计数**完全不变**——两侧都没有展开热循环。
3. **压缩指令漏计**：rv-log-count.py 对 C1 象限 funct3=110/111（c.beqz/c.bnez）
   有单独分支，静态反汇编也确认 RV 侧 33 条条件分支里有 11 条 beqz、3 条 bnez。
4. **FP/mstatus**：Dhrystone 是纯整数，与本轮修的 mstatus.FS 无关。

## 剩余怀疑

两侧静态规模相近（RM 839 / RV 820 条，含运行时），却执行出 2.5 倍的
控制流密度，只能是**两侧实际执行的工作量不同**，即 Dhrystone 的
`Number_Of_Runs` 或某条循环边界在两个二进制里取到了不同的值。
这需要从两侧 main 里 `Number_Of_Runs` 的取值路径对比（RM 侧 port 的
`dhry_pack_1.c` 里 `Number_Of_Runs = n`，n 来自 main 的参数/默认宏）。

**在查清之前，动态分支数不能作为验收依据**；验收用的是静态分支/跳转数
（`_tools/rm-vs-rv-static.py` 的 condbr / jumps 两列），RM 三项基准都更低。
