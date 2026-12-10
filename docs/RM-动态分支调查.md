# Dhrystone 动态对比失效：两侧执行的 strcpy 行为不同

## 结论

之前“RM 动态分支比 RV 多 2.5 倍”不是编译器问题，而是**两侧的 Dhrystone 二进制在
做不同的工作**：同一份 IR 编出来的两个二进制里，RM 执行了 9,362 次 strcpy 字节循环，
RV 那边一次都没执行。所以 Dhrystone 的动态指令/动态分支数据目前都不能用来做验收。

## 证据（逐 PC 统计）

RM 侧用 rmsim 的 trace（注意 trace 输出在 stderr）按 PC 统计条件分支：

| PC | 次数 | 所在函数 |
|---|---|---|
| 0x1180c | 9,362 | strcpy 的字节循环 bne r1, r63, -12 |
| 0x11828 | 6,000 | strcmp |
| 0x11838 | 5,700 | strcmp |

RM 合计 25,269 次条件分支，其中 strcpy+strcmp 占 21,062（83%）。

RV 侧用 spike 的 commit log 同样统计：0x800010b0-0x800010c2（strcpy）**0 次**，
0x800010c2-0x800010ec（strcmp）6,300 次。反汇编确认 RV 的 main 里有 4 处
`jal 0x800010b0 <strcpy>`，调用发生了但循环体没进——源串首字节是 0（空串）。

## 已排除

- 计数器本身：合成循环两侧都精确报 100。
- 展开：两侧 0/150/300/600/1000/1200 六档 unroll 阈值，静态与动态完全不变。
- 静态结构：RM 30 条 / RV 33 条条件分支，规模相当（839 vs 820 条指令）。

## 下一步

1. 查 RV 侧 strcpy 的源指针为何指向空串：最可能是 `_tools/rvbench/rv.ld` 对
   `.rodata/.srodata` 的放置，或 `_tools/bench-noop-runtime.c` 的字符串处理。
2. 修好后重测 Dhrystone 动态数据；在那之前 Dhrystone 的动态指令数与分支数
   都不作为验收依据。CoreMark/LINPACK 的动态数据也要同样检查一遍。

静态数据（`_tools/rm-vs-rv-static.py`）不受影响：它只比编译产物，不跑程序。
