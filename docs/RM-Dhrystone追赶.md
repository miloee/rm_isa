# RM Dhrystone/CoreMark 动态差距追赶（2026-12-05 第二轮）

本轮目标：把**同 IR 口径**的动态指令数差距从 Dhrystone +20.9%、CoreMark +5.2%
压到 0（或尽可能接近），同时保持全部验收通过。

## 一、结论

| 指标 | 本轮起点 | 本轮终点 | 变化 |
|---|---|---|---|
| 静态三基准合计（RM） | 4988 | **4705** | −283（−5.7%） |
| 静态 vs RV64GC | +11.6% | **+5.2%**（4705 / 4471） | |
| 动态 Dhrystone（cmpbench 同 IR） | 164,480 / 136,089 = **+20.9%** | 145,223 / 136,089 = **+6.7%** | −19,257 |
| 动态 CoreMark（cmpbench 同 IR） | 923,111 / 877,024 = **+5.2%** | 890,675 / 877,024 = **+1.56%** | −32,436 |
| KPI Dhrystone −O2（m5-bench-steps） | 197,683 | **174,414** | −23,269 |
| KPI CoreMark −O2（m5-bench-steps） | 1,055,489 | **899,888** | −155,601 |
| KPI Dhrystone −O0 / CoreMark −O0 | 388,100 / 2,289,688 | 384,068 / 2,150,801 | |

验收：`_tools/accept-all.sh --full` **PASS=20 FAIL=0**（`_tmp/accept-final.log`），
另跑 `uint-check` 18/18、`i32-ops-check` FAIL=0、`m5-random-diff 30 20261204` 30/30。

条件分支仍然更少：RM 343 / RV 371；跳转 376 / RV 393（静态），没有用分支数换指令数。

## 二、逐项根因与修复（按提交顺序）

### 1. LA_CG 被当成有副作用 → MachineLICM 无法把地址物化提出循环（ba6d874）

`RM_Pseudo` 没有给 `hasSideEffects` 赋值，而 RM 仍开着
`guessInstructionProperties`，于是 TableGen 把 `LA_CG`（auipc + 3×addi 的
地址物化伪指令）保守推断成 `UnmodeledSideEffects`。MachineLICM 的
`isSafeToMove()` 直接返回 false，循环里每个基本块每轮都重新物化一次。

验证：Dhrystone main 的循环体里能看到 6 处 `auipc+3×addi`（每处 4 条），
每轮 24 条。显式 `hasSideEffects = 0` 后它们全部被提升到 preheader。

效果：Dhrystone main 45,135 → 37,942（−7,193 = 24/轮 × 300）；总量
164,480 → 157,279（+20.9% → +15.6%）。

### 2. 8 个 callee-saved 通用寄存器（fec5c2c）

旧版 `CSR_RM` 只有 sp，于是"跨函数调用的活值"只能溢出到栈。Dhrystone main
的热循环每轮 10 次调用、循环内约 10 个跨调用活值（合并全局基址、字符串地址、
链表指针、循环计数……），每次调用都 sd/ld 一遍：动态分析显示 main 每轮
**73 条访存 vs RV64GC 43 条**，多出的 30 条几乎全是这种溢出流量。

改成 `CSR_RM = sp + r8-r14 + r19`（避开 r15 csel 条件寄存器、r16 ra、r18 sp、
r63 零寄存器、r21-r28 参数寄存器、r53 序言 scratch），并把同样的 8 个寄存器
从 BL/CALLR 的显式 `Defs` 里去掉（否则隐式定义会"杀死"跨调用活值）。

注意：地址物化能提升（第 1 项）是这项收益的前提——没有 callee-saved 寄存器，
提升出去的值活不过第一次调用，又会退回栈。

效果：Dhrystone main 37,942 → 30,136（差额 +9,711 → +1,905），总量
157,279 → 149,473；CoreMark core_bench_list 123,008 → 114,294，但 CoreMark
总量只降了 625（matrix_test 等热循环没有调用）。

### 3. r63 零寄存器提升为"进程入口不变量"（27934c0）

旧版在**每个用到 r63 的函数序言**发一条 `lu12i r63, 0`，即每次函数调用一条：
Dhrystone 动态 2,170 条，CoreMark 4,494 条。

但 r63 被 `getReservedRegs` 保留，除了这条清零指令，编译器不会写它；而 ELF
入口的机器状态（rmsim 的 `uint64_t r[64] = {}`、spike 的 `XPR.reset()`）
保证所有 GPR 初值为 0。于是把 "r63 == 0" 提升为进程级不变量：入口即成立、
之后没有任何代码破坏它，任何函数都可以直接把 r63 当零用。同时把 R63 从
BL/CALLR 的 Defs 里去掉（调用并不破坏它）。

效果：Dhrystone −2,170（Proc_6/Proc_8/Func_1/Func_2/strcmp 各少 1~2 条/调用），
CoreMark −4,494。

### 4. 跳转表门限从 4 提到 8（27934c0）

RM 上一次间接跳转的代价：边界检查 2 + 下标缩放 2~3 + 表基址物化 4
（auipc+3×addi）+ 取表项 1 + 相加 1 + jalr 1 ≈ 11 条；而小 switch 的比较链
只要 2~4 条。Dhrystone 的 `Proc_6` 是 5 个 case（0..4）的 enum switch，
原先每调用一次多花 ~6 条。

效果：Proc_6 5,700 → 2,100，比 RV64GC 还少 600（RV 用比较链）。这是本轮
单项收益最大的一处（−3,600）。

### 5. 小掩码用 ANDI、`(and (srl X,C),M)` 融合（ef4994c）

选择器原来把**所有 2^k−1 形态的掩码**都展开成 `slli+srli` 两条，即使立即数
明明装得下 11 位 ANDI；i32 的逻辑右移也总要先 `slli 32` 做零扩展。这两点
正好命中 CoreMark `matrix_test` 的 `matrix_mul_matrix_bitextract`
（`(and (lshr tmp,2),15)` 和 `(and (lshr tmp,5),127)`）：

- 掩码 ≤ 1023 时直接用一条 ANDI（原来 2 条移位）；
- `(and (srl X,C),M)` 在 M 的最高位低于 32−C 时直接折成 `srl64 X,C; andi M`
  （原来 `slli32; srli32+C; slli(64-7); srli(64-7)` 四条）。

效果：matrix_test 391,760 → 371,180（差额 +24,520 → +3,940，1.07x → 1.01x）；
CoreMark 总量 922,187 → 890,675。

## 三、每个"根因假设"的验证结论（数据）

1. **LA_CG 副作用**：证实。修复后 main 每轮少 24 条，动态 −7,193。
2. **Proc_6 enum 常量比较链**：**证伪**。Proc_6 的问题不是常量没提出，而是
   switch 被编成了跳转表（5 个 case 也建表）：`li+bltu+下标缩放+4 条表基址
   +lw+add+jalr` ≈ 11 条 vs RV 的比较链 ~5 条。调高跳转表门限后 −3,600。
3. **core_bench_list 回退 4.4k（LSR 代价序副作用）**：本轮的 core_bench_list
   改善来自 callee-saved 寄存器（123,008 → 109,643），**没有**再动
   `isLSRCostLess`：一次 `-pre-RA-sched=source` 实验显示 LSR/调度是互相牵制的，
   单改代价序容易把 strcpy 推回去（见下）。
4. **crc16/crcu32 的 `sext.h` 融合**：部分证实但没做。crc16 的 8 条额外指令里
   主因是 `lshr i16 (符号扩展值), 8` 被合法化成 `(x & 0xFF00) >> 8`，其中
   0xFF00 需要 lu12i+addi 物化（3 条），可以再做一个 `(srl (and X, M), C)`
   的位域提取融合（`slli 64-(C+w); srli 64-w`）来再省 ~2 条/次。
5. **寄存器调度/拷贝（strcmp）**：证实。strcmp 内层循环每字符 7 条 vs RV 6 条：
   调度器把 `addi rd,rs,1` 排在 `lbu` 之前，导致 `mv rs,rd` 的 copy 无法被
   coalesce（rs 在 add 处仍活跃）。用 `-pre-RA-sched=source` 可以让它变成
   in-place `addi rs,rs,1`（strcmp −5,700），但 strcpy 反而 +18,724，所以
   没有全局切换调度策略。

## 四、剩余差距构成（下一轮的具体入口）

### Dhrystone +9,134（145,223 / 136,089 = 1.067x）

| 函数 | RM | RV64GC | 差额 | 主要构成 |
|---|---|---|---|---|
| strcmp | 43,200 | 37,200 | +6,000 | 内层循环 `addi rd,rs,1; …; mv rs,rd`（copy 未合并，+1/字符 = 5,700）+ 300 条入口残余 |
| main | 31,355 | 28,231 | +3,124 | 剩余溢出/地址物化 8 条/轮；main 的 CSM 已从 45,135 降下来 |
| Proc_8 | 9,900 | 9,000 | +900 | 3 条 lu12i+addi 常量物化（200/0x1000 等）、LA 4 条 vs 2 条 |
| Func_2 | 3,900 | 3,300 | +600 | `mv` + `li` 返回值序列 |

### CoreMark +13,651（890,675 / 877,024 = 1.016x）

| 函数 | RM | RV64GC | 差额 | 主要构成 |
|---|---|---|---|---|
| core_bench_list | 109,643 | 103,752 | +5,891 | 链表遍历里的 mv/溢出；指针归纳变量合并不如 RV |
| crc16 | 18,100 | 12,308 | +5,792 | `lshr i16,8` → `and 0xFF00` 常量物化 + 表基址 LA 4 条 vs 2 条 |
| crcu32 | 14,400 | 10,240 | +4,160 | 同上（三处位域提取 + LA） |
| matrix_test | 371,180 | 367,240 | +3,940 | 地址缩放（i32 索引 zext 需要 slli32+srli31 两条） |
| core_bench_state | 45,680 | 43,060 | +2,620 | i16 状态机 |
| crcu16 | 3,740 | 2,720 | +1,020 | 同 crc16 |

（合计大于净值，因为 core_state_transition −9,420、calc_func −892 等比 RV 更好。）

### 最值得先做的三件事

1. **`(srl (and X,M),C)` 位域提取融合**（crc16/crcu32/crcu16 共 −10,972 的大头）：
   把 `(X & 0xFF00) >> 8` 选成 `slli X,48; srli X,56`，并让 0xFF00 只出现在
   AND 里时不物化常量。预计 −2~3 条/次 × 1,044 次 ≈ −2,000~3,000。
2. **strcmp 的 copy 合并**：在寄存器分配前加一个小 pass，把"单-use 的 ALU 定义
   沉到它的 COPY 使用者之前"（机器 SSA 里纯指令后移是安全的），让
   RegisterCoalescer 把它合并成 in-place 更新。预计 −5,700（Dhrystone）。
3. **LA 的绝对地址形式**（lu12i+addi 两条，代替 auipc+3×addi 四条）：
   `R_RM_ADDR` 已在 lld 里实现，只差 CodeGen 侧在"符号在 ±512MB 内"时选它。
   动态收益 = 2 × LA 执行次数（Dhrystone 651 次 → −1,302；CoreMark 1,251 次
   → −2,502）。

## 五、复现与验收

```
# 增量构建（WSL）
bash llvm-target/RM-mc/build-rm-lld.sh \
  /home/milo/rvv-alt/llvm-official/llvm-project-23.1.7.src \
  /home/milo/rvv-alt/llvm-official/build-official

# 同 IR 动态逐函数对比
bash _tools/build-cmp-bench.sh
python3 _tools/dyn-fn-cmp.py dhrystone
python3 _tools/dyn-fn-cmp.py coremark

# 静态 / KPI
python3 _tools/rm-vs-rv-static.py
bash _tools/m5-bench-steps.sh

# 全量验收
bash _tools/accept-all.sh --full
```

本轮临时分析脚本在 `_tmp/`（`fnpc.py` 逐 PC 双列对比、`fnop.py` 逐函数
逐 opcode、`mklog.py` 生成 rmsim/spike 全量日志），未纳入仓库。
