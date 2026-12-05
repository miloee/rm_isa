# RM 热循环优化（动态指令数，2026-12-05）

本轮目标：缩小 RM 相对 RV64GC 的**动态**指令数差距。当初静态只差 +17.5%、动态却
差 +38.8%，说明热循环里 RM 吃了额外亏。下面先给出每函数动态热点数据，再逐条说明
根因与修复。

## 一、结论

| 指标 | 改前 | 改后 | 变化 |
|---|---|---|---|
| 静态指令（CoreMark+Dhrystone+LINPACK，RM） | 5255 | **4988** | −5.1% |
| 静态 vs RV64GC | +17.5% | **+11.6%** | |
| 动态 CoreMark −O2（10 iter） | 1,217,544 | **1,055,489** | **−13.3%** |
| 动态 Dhrystone −O2（300 runs） | 240,351 | **197,683** | **−17.8%** |
| 动态 CoreMark −O0 | 2,407,811 | **2,289,688** | −4.9% |
| 动态 Dhrystone −O0 | 407,798 | **388,100** | −4.8% |
| 同 IR 对比（cmpbench）CoreMark RM/RV | 1,111,896 / 877,024 = **+26.8%** | 923,111 / 877,024 = **+5.2%** | |
| 同 IR 对比（cmpbench）Dhrystone RM/RV | 196,709 / 136,089 = **+44.5%** | 164,480 / 136,089 = **+20.9%** | |

- “同 IR 对比” 指 `_tools/build-cmp-bench.sh` 生成的同一份 clang IR、同一 −O2、
  同一 no-op 运行库的两个 ELF，由 `_tools/dyn-fn-cmp.py` 统计，是唯一严格可比的口径；
  “动态 CoreMark/Dhrystone” 是 `_tools/m5-bench-steps.sh` 的标准 KPI（含运行库/printf）。
- 静态条件分支 340（RV 371）、跳转 376（RV 393）仍少于 RV；本轮没有牺牲分支数。

## 二、每函数动态指令数（CoreMark，cmpbench 同 IR 口径）

改前（会话开始时的工具链，编译器尚未做本轮任何改动）：

| 函数 | RM | RV64GC | 差额 | 倍数 |
|---|---|---|---|---|
| matrix_test | 458,700 | 367,240 | +91,460 | 1.25× |
| core_state_transition | 389,170 | 303,410 | +85,760 | 1.28× |
| core_bench_list | 139,697 | 103,752 | +35,945 | 1.35× |
| core_bench_state | 52,580 | 43,060 | +9,520 | 1.22× |
| crc16 | 19,548 | 12,308 | +7,240 | 1.59× |
| **合计** | **1,111,896** | **877,024** | **+234,872** | **1.27×** |

改后：

| 函数 | RM | RV64GC | 差额 | 倍数 |
|---|---|---|---|---|
| matrix_test | 392,120 | 367,240 | +24,880 | 1.07× |
| core_bench_list | 123,008 | 103,752 | +19,256 | 1.19× |
| crc16 | 18,100 | 12,308 | +5,792 | 1.47× |
| crcu32 | 14,400 | 10,240 | +4,160 | 1.41× |
| core_bench_state | 45,900 | 43,060 | +2,840 | 1.07× |
| **合计** | **923,111** | **877,024** | **+46,087** | **1.05×** |

（core_state_transition 从 +85,760 一路降到 +9,640，最后被机器级扩展消除推平；
完整逐函数表可用 `python3 _tools/dyn-fn-cmp.py coremark` 复现。）

Dhrystone 改后（改前逐函数快照取自第 1 条修复之后；会话开始时总动态 196,709）：

| 函数 | RM | RV64GC | 差额 | 倍数 |
|---|---|---|---|---|
| main | 45,135 | 28,231 | +16,904 | 1.60× |
| strcmp | 43,500 | 37,200 | +6,300 | 1.17× |
| Proc_6 | 5,700 | 2,700 | +3,000 | 2.11× |
| Proc_8 | 10,200 | 9,000 | +1,200 | 1.13× |
| strcpy | 47,716 | 47,414 | +302 | **1.01×** |
| **合计** | **164,480** | **136,089** | **+28,391** | **1.21×** |

## 三、根因与修复（按提交）

### 1. TableGen 副作用推断：动态差距远大于静态差距的真正原因
`RM.td` 里 `InstrInfo` 没关掉 `guessInstructionProperties`，而 RM 后端用自定义
选择器、所有指令都没有 TableGen pattern，于是 TableGen 把**全部 360 条指令**都标成
`UnmodeledSideEffects`。后果：MachineLICM 不能把循环不变的常量物化（`addi rd,
r63, imm`）提到循环外，调度器也不能重排纯运算——静态指令数几乎不变，但循环体每轮
都多执行若干条“重新物化常量”。这正是“静态只差 +17.5%、动态差 +38.8%”的根源。

修复：在 `RMInstrFormats.td` 的纯运算类（R3/R2/R2I/I/CSEL/CMOV/CSELI/LOAD/STORE/U）
显式 `hasSideEffects = 0`；AMO/CAS 单独用 `RM_R3Mem` 保留 `mayLoad/mayStore/
hasSideEffects = 1`；SYS/CSR/分支/跳转维持保守推断（提交 e133b88）。

效果：静态 5255 → 4979（+17.5% → +11.4%），动态 CoreMark 1,217,544 → 1,119,306、
Dhrystone 240,351 → 213,334；core_state_transition 的 16 个 switch 比较常量全部被提到循环外。

### 2. 零操作数用编译器零寄存器 r63
分支/比较只有寄存器形式，`x == 0` / `cond != 0` 原先每处都先执行一条
`addi rd, r63, 0` 物化零。CoreMark 动态里这类指令有 **81,240 条（7.3%）**，其中 84%
紧跟条件分支。改为在 lowering 阶段直接把常量 0 操作数换成 r63（分支、SELECT_CC 比较、
SELECT 的 0 候选值、BRCOND）。

效果：零物化 81,240 → 10,784（−86%）。

### 3. `(zext i32 x) << k` 融成两条移位（与 RV 同形）
无符号 i32 变址的 DAG 是 `shl(zext(x), k)`：RM 原先发 `slli 32; srli 32; slli k`
三条，RV 是 `slli 32; srli 32-k` 两条。利用 `((x<<32)>>32)<<k == (x<<32)>>(32-k)`
（1≤k≤31）在选择器里融合。CoreMark 动态里这种三元组有 **42,558 条（4.35%）**，全部少一条。
同时把 i8/i16 的 anyext（EXTLOAD）载入也选 `lbu/lhu`（与 RISC-V 后端 prefer unsigned
一致），配合目标 DAG combine 消掉可证明多余的 zext 掩码（提交 78ad3e3）。

效果：动态 CoreMark 1,110,495 → 1,066,846；matrix_test 差额 +62,120 → +24,880。

### 4. LSR：不要让 base+index 看起来免费
RM 的访存只有“基址 + 按宽度缩放的 12 位立即数”，基址+变址要先算一条 `add`。但默认
TTI 把 `Scale==1` 的 r+r 当合法寻址、且 LSR 默认代价序以寄存器数优先，于是把两个指针
归纳变量合并成一个 base+index，循环每轮白付一条 `add`（strcpy 每轮 6 条 vs RV 5 条）。
修复：
- `RMTargetLowering::isLegalAddressingMode` 按 RM 的真实寻址能力建模（只允许基址+
  按宽度对齐、范围内的立即数；r+r 不合法）；
- `RMTTIImpl::isLSRCostLess` 采用与 RISC-V 相同的代价序（指令条数优先，并把
  NumBaseAdds 折算成一个额外寄存器）。

效果：strcpy 57,078 → 47,716（1.01×，与 RV 持平）；Dhrystone 动态 −7.2%。

### 5. 机器级冗余扩展消除（i8/i16 循环携带值）
core_state_transition 热循环每轮 `lbu` 之后还跟一条 `zext.b`（8 位状态机）。DAG 层
看到的是 `CopyFromReg`，无法证明高位为零；但机器 SSA（寄存器分配前）里每个虚拟寄存器
只有一个定义，可以按定义点传播“零扩展到几位 / 符号扩展到几位”的事实：生产者取
lbu/lhu/lwu/lb/lh/lw/addiw/zext/sext/andi-mask/mv/phi(meet)。当 `zext.b` 的源已知零扩展
到 ≤8 位时该指令是恒等，直接删除并把使用改到源寄存器。新增 `RMRedundantExtensionElim`
pass（`addPreRegAlloc` 注入）。

- 关键坑：`MachineRegisterInfo::replaceRegWith` 不维护 kill 标志，删除后源寄存器会被标成
  “本块最后一次使用”而实际跨块还有使用——机器校验器报 “Virtual register killed in block,
  but needed live out”，−O0 下寄存器分配器据此提前复用寄存器，CoreMark −O0 的 CRC 直接算错。
  修法：替换后对涉及的源寄存器统一 `clearKillFlags`。

效果：CoreMark −O2 再降 1.1%（1,066,829 → 1,055,489），Dhrystone −O2 降 3%（strcmp
49,500 → 43,500）；CoreMark −O0 与 −O2 的 CRC/输出全部正确。

### 6. 允许寄存器重命名
`Target` 未开 `AllowRegisterRenaming` 时，TableGen 给所有指令打
`ExtraSrcRegAllocReq/ExtraDefRegAllocReq`，寄存器分配器不能消除 COPY。打开后（与 RISC-V
一致）配合上面的改动降低多余 `mv`。

## 四、剩余差距与后续方向

- **matrix_test** +24,880（1.07×）：i16 内层循环仍用 `addw/mulw` 维持 i32 符号扩展形态，
  差距主要来自地址计算/位域提取的残余序列；
- **core_bench_list** +19,256（1.19×）：**比本轮早期（+14,826）略有回退**，是 LSR 代价序调整的
  副作用（个别链表循环被展开成更多指针增量），可再单独调代价序；
- **crc16 / crcu32**（1.47× / 1.41×）：CRC 位循环是 i16 运算+比较，`sext.h` 每条都真需要
  （运算结果确实要截断成 16 位），需要 ISA 层面的 W 指令或更好的 `sext.h(addw)` 融合；
- **Dhrystone main**（1.60×）：全局地址物化 `auipc+3×addi`（4 条）vs RV 的 `auipc+addi`
  （2 条），是 RM 编码格式的结构性代价（32 位 PC 相对地址拆成 4 个立即数域）；
- **Proc_6**（2.11×）：enum 常量比较链每轮仍在循环内物化常量，下一步可查 MachineLICM 为何
  没提到循环外。

## 五、复现

```
# 动态逐函数对比（RM 用 rmsim --trace，RV 用 spike --log-commits）
bash _tools/build-cmp-bench.sh
python3 _tools/dyn-fn-cmp.py coremark
python3 _tools/dyn-fn-cmp.py dhrystone

# 指令混合 / 冗余模式统计
bash _tools/dyn-prof.sh coremark 1300000
python3 _tools/dyn-mix.py _tmp/cmpbench/log/coremark.rm.tr.log
python3 _tools/dyn-zero.py _tmp/cmpbench/log/coremark.rm.tr.log
python3 _tools/dyn-redundant.py _tmp/cmpbench/log/coremark.rm.tr.log

# 标准 KPI
bash _tools/m5-bench-steps.sh
python3 _tools/rm-vs-rv-static.py
```

验收：`bash _tools/accept-all.sh --full` 全绿（见当次日志 `_tmp/accept-final.log`）。
