# RM Dhrystone/CoreMark 动态差距追赶（2026-12-05 第三轮）

本轮目标：把**同 IR 口径**的动态指令数差距从 Dhrystone +6.7%、CoreMark +1.56%
压到 ≤ RV64GC（0 或更低），同时保持全部验收通过。

## 一、结论

| 指标 | 本轮起点 | 本轮终点 | 变化 |
|---|---|---|---|
| 动态 Dhrystone（cmpbench 同 IR） | 145,223 / 136,089 = **+6.7%** | **135,627 / 136,089 = −0.34%** | −9,596 |
| 动态 CoreMark（cmpbench 同 IR） | 890,675 / 877,024 = **+1.56%** | **873,505 / 877,024 = −0.40%** | −17,170 |
| 静态三基准合计（RM） | 4705 | **4647** | −58 |
| 静态 vs RV64GC | +5.2% | **+176（+3.9%）** | |
| 静态条件分支 / 跳转 | 343 / 376 | **343 / 374**（RV 371 / 393） | 仍少于 RV64GC |
| KPI Dhrystone −O2（m5-bench-steps） | 174,414 | **165,078** | −9,336 |
| KPI CoreMark −O2（m5-bench-steps） | 899,888 | **882,619** | −17,269 |
| KPI Dhrystone −O0 / CoreMark −O0 | 384,068 / 2,150,801 | **382,769 / 2,109,326** | |

**两个基准的动态指令数都已低于 RV64GC**，且条件分支（343 vs 371）与跳转
（374 vs 393）都比 RV64GC 少——不是用分支/指令数换来的。

验收：`_tools/accept-all.sh --full` **PASS=20 FAIL=0**（`_tmp/accept-final.log`），
另跑 `uint-check` 18/18、`i32-ops-check` FAIL=0、C 套件 -O0/-O1/-O2/-O3/-Os
各 17/17、`m5-coremark-llc` PASS、`m5-random-diff 30 20261204` 30/30。

## 二、逐项根因与修复（8 个提交，按顺序）

### 1. strcmp 型 copy 合并（c424f16，Dhrystone −5,700）

strcmp 内层循环：ISel/调度把 `addi rd, rs, 1` 排在读旧值的 `lbu` 之前，
`%next = addi %a, 1` 的活跃区间落在 `%a` 内部，phi 回边拷贝
`%a = COPY %next` 无法 coalesce（每字符 7 条 vs RV 6 条）。

新增寄存器分配前的 pass `RMPreCoalesceSink`：把"唯一使用者是 COPY/PHI 的
纯 ALU 定义"下沉到使用者旁边（只在跨过"读其源寄存器"的指令时动，保证不改变
语义），RegisterCoalescer 就能合并成 in-place `addi %a, %a, 1`。

strcmp 43,200 → 37,500（−5,700，与预测一致）；strcpy 不变（47,414）。
Dhrystone 145,223 → 139,523。

### 2. 位域提取的对称融合 + zext 消除（3b6f436，CoreMark −8,552）

`lshr i16 (x ^ crc), 8` 被合法化成 `(x & 0xFF00) >> 8`：0xFF00 要
lu12i+addi 物化，整段 5 条。利用整数恒等式
`(X & M) >>u32 C == (X >>u64 C) & (M >> C)`（M 的最高位 ≤ bit31 时，64 位移位
带进来的符号垃圾全落在掩码外）折成 `srli` + `andi/zext.b` 两条。

同时把 `isKnownZeroExtended`（原来只认 load/掩码）扩展到 AND/OR/XOR、
常量 SRL、SETCC，并据此：
- i32 SRL 的操作数已知零扩展 → 单条 `srli`（省掉 slli32 对）；
- `zext i32→i64` 与 `(zext x) << k` 在 x 非负已知时退化为恒等/单条 slli。

crc16 18,100 → 13,756、crcu32 14,400 → 11,200、crcu16 3,740 → 3,060、
core_bench_list −220、core_init_state −108；CoreMark 890,675 → 882,123。

### 3. 冗余 i32 sext（ADDIW rd, rs, 0）消除（b4bd098，CoreMark −1,981）

`trunc/…` 产生的 `ADDIW rd, rs, 0` 只喂给"只看低 32 位"的消费者时是冗余的：
W 形式 ALU 自己会把结果规范化成 sext32，窄存储只写低位，zext/sext.b/h 只看低位。
（SW/SH/SB 的**基址**操作数是完整 64 位，排除。）matrix_test 369,220 vs 371,180。

### 4. 比较结果视为已规范 i32（14831d6，matrix_test −3,920）

RMRedundantExtensionElim 的事实集补上 `SLT/SLTU/SLTI/SLTIU/SEQZ/SNEZ → 0/1`，
于是 `slt; addiw 0; csel` 链里那条 sext.w 被删掉。

### 5. 12 个 callee-saved 寄存器（fbe3401，CoreMark −2,053）

RV64GC 有 s0-s11 共 12 个 callee-saved，RM 上一轮只有 8 个。补到 12 个
（r29-r32，r53 仍留给序言/尾声的 sp 调整 scratch）后，
core_bench_list 109,403 → 107,348，Dhrystone main 31,355 → 31,057。

### 6. `x >= 1` / `x <= -1` 分支折成与零比较（2439b70，Dhrystone −600）

SelectionDAG 会把 `x > 0` 规范成 `x >= 1`，于是分支要把常量 1 物化进寄存器
（`addi r, r63, 1`）再比较。用整数恒等式
`x >= 1 ⇔ x > 0`、`x <= -1 ⇔ x < 0`、`x < 1 ⇔ x <= 0`、`x > -1 ⇔ x >= 0`
（含无符号）折回零比较，直接用编译器零寄存器 r63：一条 `blt r63, x`。
Dhrystone Func_2 3,900 → 3,300（与 RV64GC 持平）。

### 7. 16 个 callee-saved 寄存器（9bc8c0c，Dhrystone −2,098）

12 个之后 main 的热循环每轮仍有 ~12 条 `ld rX, off(sp)`（RV 只有 1 条）。
再加 r33-r36 后 main 31,057 → 28,959、core_bench_list −708。
Dhrystone 139,225 → 136,527。

### 8. 大位移按访问宽度折进访存立即数（8e3c691，Dhrystone −900）

`FoldMemAddress` 用的是固定 ±2000 **字节** 的上限，但 RM 访存立即数是
12 位有符号、按访问宽度缩放，4 字节访问能到 ±8188 字节。Dhrystone Proc_8 的
`store (add ptr, 5000)`（5000/4 = 1250 装得下）原来被留成
lu12i+addi+add 三条。修复后 Proc_8 9,900 → 9,000（与 RV64GC 持平），
Dhrystone 136,527 → **135,627（低于 RV64GC）**。

## 三、尝试后回退：LA 三条指令的绝对地址物化

原计划把 LA 从 `auipc + 3×addi`（4 条）压到 `lu12i + 2×addi`（3 条，
新增 12 字节补丁的重定位 R_RM_ADDR3 + codegen-only 的 LU12I_ADDR3），
静态链接的镜像地址远在 lu12i 的 ±512MB 内，链接产物验证正确
（crc16 的 LA 确实变成 3 条、地址算对）。

但整机运行错乱：main 里一条 spill store 的帧偏移在**对象文件**里就变成了 0
（`sd r, 0(r18)`），正好压在 main 保存 ra 的栈槽上，返回地址被改成 300，
程序跳到 0x10000。对照实验：`eliminateFrameIndex` 调试打印显示同一指令应为
偏移 40；把 AsmPrinter 换回 4 条形式（其余改动保留）同一位置就是 40。
即触发点在"3 条展开 + Size=12 + 新 opcode"这一组改动上，但根因未定位。

按"失败就回退、不留半成品"的约定整体回退（含 reloc/lld/测试工具的改动），
差异 −651（Dhrystone）/ −1,251（CoreMark）留给后续。注意：现在的 -0.34% /
-0.40% 已经是在**没有**这项收益的前提下达到的。

## 四、剩余差距构成（下一轮入口）

Dhrystone 已经低于 RV64GC（−462），但按函数看还有两处正的：

| 函数 | RM | RV64GC | 差额 | 构成 |
|---|---|---|---|---|
| main | 28,959 | 28,231 | +728 | 每轮 ~2.4 条：残余 spill 与 phi 拷贝 |
| strcmp | 37,500 | 37,200 | +300 | 入口把 0 物化进两条路径（RV 只物化一条） |
| 其余 | | | ≈0 | Proc_8/Func_1/Func_2/strcpy/printf 均已持平或更好 |

CoreMark 仍未平的项（合计 +9,000 左右，被 core_state_transition −9,420、
core_matrix 系列比 RV 少等抵消）：

| 函数 | RM | RV64GC | 差额 | 构成 |
|---|---|---|---|---|
| core_bench_list | 106,638 | 103,752 | +2,886 | 链表遍历的 phi 拷贝/残余 spill |
| core_bench_state | 45,680 | 43,060 | +2,620 | i16 状态机：每条目 +~1 条 |
| crc16 | 13,756 | 12,308 | +1,448 | **全是 LA 4 条 vs 2 条**（2/次 × 724 次） |
| crcu32 | 11,200 | 10,240 | +960 | LA 2/次×320 + i32 SRL16 截断 +1/次×320 |
| crcu16 | 3,060 | 2,720 | +340 | 全是 LA（2/次 × 170 次） |
| core_init_state | 3,574 | 3,298 | +276 | 初始化循环 |

所以下一轮最值钱的还是 **LA 地址物化**：crc16/crcu16 的全部残余、crcu32 的
2/3、以及 core_bench_list/main 里的一部分都是它。只要把 4 条做到 2 条，
CoreMark 还能再降 ~2,500、Dhrystone ~650；3 条则是它的一半。
但必须先解决第三节那个"3 条形式导致 spill 帧偏移变 0"的根因
（建议先在最小复现上做：一个带 LA + 溢出 + call 的函数，用 -stop-after 逐 pass 比
MIR，确认是哪一步把 `SD %stack.N` 的偏移改掉）。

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
