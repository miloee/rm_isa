# 嵌入式套件全绿 + 成对访存（ldp/stp）

> 这一轮的目标：把嵌入式基准套件（Mälardalen / TACLe / BEEBS / Embench / MiBench /
> SciMark2 / mbedTLS）修到全绿，并和 ARM / RISC-V 一起做三方对比；最后补上
> `ldp/stp` 成对访存所需的额外 pass。

## 1. 修掉的三个真实误编译

跑嵌入式套件时暴露出来的都是**后端正确性 bug**，不是基准本身的问题。三个都已修好并
有回归覆盖。

### 1.1 FP select 的非法位宽转换（Mälardalen sqrt / lms 段错误）

`ISD::SELECT` 的 FP 分支原来把候选值 `f32` 位转换成 `i64` 再交给 `CSEL`：

```cpp
EVT OpVT = VT.isFloatingPoint() ? MVT::i64 : VT;
TV = DAG.getNode(ISD::BITCAST, DL, MVT::i64, TV);   // f32 -> i64 非法
```

`BITCAST` 只允许同宽转换，`f32 -> i64` 是一个宽度不一致的节点。DAG 里能活下来，
但 `InstrEmitter::constrainRegClass` 会崩（`llc` SIGSEGV，只有 `-O0` 侥幸不崩）。

修法：RM 的 GPR 寄存器类同时承载 `f32/f64`，`csel` 只是"搬寄存器内容"，根本
不需要位转换——直接用原类型做 `CSEL`。

### 1.2 `i1` 载入/存储从未被选中（Mälardalen statemate）

`LOAD`/`STORE` 的选择逻辑对 `MemVT == MVT::i1` 落到 `break`，节点**根本没被
选中**。MIR 里于是出现 `COPY $noreg`，后续 `PeepholeOptimizer` 走 COPY 链时
直接段错误。

修法：`i1` 在内存里占一个字节，按 `i8` 处理——载入用 `lbu`（合法值只有 0/1），
存储用 `sb`。

### 1.3 FP 扩展载入 / 截断存储没有做类型转换（TACLe lms 返回 INT_MAX）

DAG 会把 `fpext (load f32)` 合成一条 `extload f32 -> f64`，把
`fptrunc (store f64)` 合成 `truncstore f64 -> f32`。RM 的 `lw`/`sw` 只搬 32 位
位型、不做类型转换，于是 f32 的位型被当成 f64 用（lms 的 `(int)(1e6*(sum+4.5))`
直接饱和到 `INT_MAX`）。

修法：把这些形式标成 `Expand`（与 RV64 后端的默认行为一致），于是生成
`lw + fcvt.d.s` / `fcvt.s.d + sw`。

### 1.4 大栈帧的帧偏移被截断（TACLe filterbank 越界）

`eliminateFrameIndex` 无条件把帧偏移塞进 `ADDI` 的 11 位有符号立即数。filterbank
有 4 个 `float[256]` 局部数组（帧 4128 字节），偏移 `3080` 被静默截断成 `-1016`，
地址落到栈帧外面。asm 输出不检查立即数范围（直接打印原值），只有 obj 编码才暴露。

修法：

* 偏移超出 `[-1024, 1023]` 时用 `lu12i + addi 链 + add rd, rd, sp` 物化，
  只用目标寄存器本身做累加，不需要额外临时寄存器；
* 访存位移超出 `[-2048*Size, 2047*Size]` 时借一个 scavenger 临时寄存器算基址。

### 1.5 `time` 符号冲突（Mälardalen statemate 链接失败）

运行库的 `time`/`times`/`clock` 空桩改成 weak：statemate 自己把 `@time`
定义成一个 i64 计数器，strong 定义必须能覆盖桩。

## 2. `ldp/stp` 成对访存 pass

### 2.1 为什么需要额外的 pass

RM 的 `ldp/stp` 是**固定连续对**形式：

```
ldp rd, imm(base)   ; rd <- [base+imm],  rd+1 <- [base+imm+8]
stp rd, imm(base)   ; [base+imm] <- rd,   [base+imm+8] <- rd+1
```

一条指令隐含两个寄存器，CodeGen 无法直接选出来——必须让寄存器分配器知道
"这两个值要挨着"。所以需要两个配合：

1. `RMFrameLowering::assignCalleeSavedSpillSlots`：让 callee-saved 槽按
   "寄存器升序 <=> 偏移升序"分配。默认顺序是递增寄存器配**递减**偏移，
   永远凑不出对。
2. `RMPairMem`（新增，跑在 `addPreEmitPass`，即 PEI 之后）：把物理寄存器
   天然相邻、偏移差 8 的两条 `ld`/`sd` 合并成一条 `ldp`/`stp`。

### 2.2 匹配条件与踩过的坑

* `LD` 与 `SD` 在 `.td` 里的**操作数顺序不同**（`SD`: imm/base/value，
  `LD`: rd/imm/base），`ldp`/`stp` 各随其形。第一版按同一顺序取值，结果
  `stp` 出来了、`ldp` 一条都没有。
* 循环推进要小心：不合并时只能前进一条（否则 `Next` 作为下一轮配对起点的
  机会被跳过）；合并时必须在 `erase` 之前取好后续迭代器。
* 基址不能落在这一对寄存器里——`ldp/stp` 只按原值算一次地址，而两条独立指令
  是串行执行的（`ld r8,8(r9)` / `ld r9,16(r9)` 的第二条用的是已覆盖的 r9）。
* 必须放在 PEI 之后：保存/恢复指令是 PEI 才插进来的，帧偏移也要等它消解成
  立即数。

## 3. 结果

### 3.1 静态（同 IR、同 LLVM 23.1.7、-O2、objdump 实数）

主基准（CoreMark + Dhrystone + LINPACK）：

| arch | instr | condbr | jumps |
|------|-------|--------|-------|
| RM | **4046** | **343** | **374** |
| RV64GC | 4471 | 371 | 393 |
| AArch64 | 3982 | 347 | 550 |

* RM vs RV64GC：指令 **−425（−9.5%）**，condbr −28，jumps −19
* RM vs AArch64：指令 +64（+1.6%），condbr −4，jumps **−176**

成对访存 pass 之前是 RM 4144 / +4.1% vs AArch64，pass 之后 4046 / +1.6%。

嵌入式套件（Mälardalen 39 + TACLe 27 + BEEBS 32 个模块）：

| arch | instr | condbr | jumps |
|------|-------|--------|-------|
| RM | 31623 | 2101 | 1297 |
| RV64GC | 29360 | 2201 | 1403 |
| AArch64 | 31292 | 2081 | 3877 |

* RM vs RV64GC：指令 +2263（+7.7%），condbr **−100**，jumps **−106**
* RM vs AArch64：指令 +331（+1.1%），jumps **−2580**

RM 在嵌入式套件上指令数仍多于 RV64GC，两个已知原因：

1. **RV64GC 有压缩指令（C 扩展）**，16 位编码。RM 是固定 32 位。这是编码宽度
   差异，不是编译器优劣。
2. **RM 没有 FP 常量池**。RV64 把浮点常量放进 `.promoted_doubles` 用 `fld`
   一条载入；RM 只能逐条 `lu12i + addi 链` 物化（fft1 278 vs 145）。
3. `i32 -> i64` 零扩展要两条移位，RV64 能用一条字操作（md5 +304）。

这三条是后续可做的方向，不属于本轮范围。

### 3.2 动态（同 IR、同 -O2、同运行时）

| 基准 | RM steps | RV64GC insn | 差异 |
|------|----------|-------------|------|
| CoreMark | 811256 | 877026 | **−7.5%** |
| Dhrystone | 125058 | 136091 | **−8.1%** |
| LINPACK | 28378 | 33177 | **−14.5%** |

LINPACK 动态从 29951 降到 28378（成对访存 pass 的收益）。

## 4. 套件状态

| 套件 | 状态 |
|------|------|
| `accept-all.sh --full` | **22/22 PASS** |
| Mälardalen | **29/29** |
| TACLe | **20/20** |
| BEEBS | **16/16** |
| Embench | **16/16** |
| MiBench small | **7/7** |
| SciMark2 | PASS（五个内核 checksum 三方一致） |
| mbedTLS | PASS（MD5/SHA1/SHA256 三方摘要一致） |

**全部绿了。** 剩下的三个曾是红的一一对应三个真实缺陷，见下面的补充章节。

## 6. 收尾：把最后三个红的也修掉

这一节记录把 Embench 从 15/16 推到 16/16、TACLe 从 19/20 推到 20/20 的过程，
三个问题都是**真实缺陷**，不是"基准太慢"。

### 6.1 分支放松（BranchRelaxation）完全缺失 → nsichneu 死循环

这是**最严重的一个**：不是编译慢，是**静默生成错误代码**。

**症状**：Embench `nsichneu` 在 rmsim 上跑 20 亿步（`--stats` 上限）不结束，
`spike-rm` 超时；但同一份 C 用 gcc 原生编译只要 0.004 秒。

**定位过程**：

1. 把 `LOCAL_SCALE_FACTOR` 从 1232 改成 1 重编译——**还是** 20 亿步。说明不是
   迭代次数问题，是死循环。
2. `rmsim --trace` 采样：PC 在 `0x1654c..0x16608` 之间来回跳，`r21`（外层
   循环上界）在某处被改成 `0x1`。
3. 反汇编看到关键三条：

```asm
1250c:  mv r0, r21          # 外层循环上界 = 1232
1253c:  beq r7, r0, .LBB2_3 # 循环计数器 == 上界就退出
...
# 而 .LBB2_3 在函数最后（0x16638），距 0x1253c 有 16644 字节
```

4. `benchmark_body` 被完全展开成 **16.6 KB** 的单个函数。RM 的条件分支用
   `off12` 编码位移（存 `off/4`，即 ±2048 字节），根本装不下 16644。
5. `RMAsmBackend::fixup_rm_pcrel_12` 里是 `patchImm(Data, 0xFFF, Value >> 2)`
   —— **超范围时高位被静默截掉**，分支落到一个完全无关的地址。

**为什么之前没暴露**：`BranchRelaxation` pass 根本没加进管线。它的前置钩子
在 `TargetInstrInfo` 里默认是：

* `getInstSizeInBytes` → 返回 `~0U`
* `isBranchOffsetInRange` / `getBranchDestBlock` / `insertIndirectBranch`
  → `llvm_unreachable`

没有这些钩子，pass 一加就崩。其它后端（RISC-V / AArch64 / LoongArch …）都
自己在 `addPreEmitPass` 里 `addPass(&BranchRelaxationPassID)`。

**修复**（`RMInstrInfo.cpp` / `RMInstrInfo.h` / `RMTargetMachine.cpp`）：

```cpp
unsigned RMInstrInfo::getInstSizeInBytes(const MachineInstr &MI) const {
  // 不实现时基类返回 ~0U，块大小变成天文数字，放松循环永远收敛不了。
  return get(MI.getOpcode()).getSize();
}

bool RMInstrInfo::isBranchOffsetInRange(unsigned Opc, int64_t Off) const {
  if (Off % 4) return false;
  int64_t W = Off / 4;
  switch (Opc) {
  case RM::B: case RM::BL: case RM::JAL: return isInt<21>(W);   // ±4 MB
  case RM::BEQ: case RM::BNE: case RM::BLT: case RM::BGE:
  case RM::BLTU: case RM::BGEU: case RM::TBZ: case RM::TBNZ:
    return isInt<12>(W);                                        // ±2048 B
  default: return true;
  }
}
```

`getBranchDestBlock` 必须对 `RET` / `BRIND` 返回 `nullptr`（BranchRelaxation 会
对块尾**任意**终止指令调用它），返回 `llvm_unreachable` 会直接段错误。

pass 顺序：`addPreEmitPass()` 里先 `BranchRelaxationPassID`，再 `RMPairMem`。

**教训**：分支位移截断是**静默**的——asm 输出不检查立即数范围，只有 obj 里
的编码才暴露。这类 bug 只能靠"跑起来"发现，静态指令数完全看不出来。

### 6.2 LSR 公式搜索爆炸 → slre 编译 95 秒

**症状**：同一份 clang IR，RV64 后端 0.03 秒，RM 后端 95 秒。

**定位**：`-disable-lsr` 后 0.02 秒。逐个 hook 排查发现是
`RMTargetLowering::isLegalAddressingMode` 的建模比 RISC-V 更严：

| | 旧 RM 模型 | RISC-V 模型 |
|---|---|---|
| 无基址寄存器 | 非法 | **合法**（"i" 形式）|
| `BaseOffs` 判定 | `±2047*Size`（按宽度缩放）| `isInt<12>`（不缩放）|
| `Scale == 1` 且有基址 | 非法 | 非法 |

LSR 的**公式搜索空间完全由这个钩子决定**。更严的模型让 LSR 为每个 use 枚举
大量 base/offset 组合去凑，在 `slre_match`（61 个基本块、40 个 phi）上指数
爆炸。

**修复**：改成 RISC-V 形状的模型。两处关键点：

* 允许 `!HasBaseReg`——RM 有软件零寄存器 r63，`ld rd, imm(r63)` 是一条合法的
  绝对地址访存。
* `BaseOffs` 用 `isInt<12>` 判定，不按访问宽度缩放。LSR 查询的已经是**字节**
  偏移；能不能装下由选择器的 `FoldMemAddress`（用 `[-2048*Size, 2047*Size]`）
  判断。

**结果**：slre 95 秒 → **0.03 秒**，而且**全部基准的静态指令数逐模块完全不变**
（访问模式本来就都能装进真正的访存立即数）。

### 6.3 TACLeBench matrix1 的越界读（基准自身的 bug）

`C` 声明为 `int C[X*Z]`（100 个元素），但 `matrix1_return()` 用
`for (i = 0; i <= X*Z; i++) checksum += C[i]` —— 读 `C[100]`，越界一个。
期望 checksum 是 1000（100 个元素 × 10），说明作者本意是 `i < X*Z`。

clang `-O2` 把这段 UB 优化成 IR 层死循环（`20: br label %20`）；**同一份 IR
用 RV64 后端编译出来也是 `j .` 自循环**，所以从来不是 RM 的问题。

**修复**：新增 `_tools/patches/`，TACLe 驱动启动时幂等地 `patch -p1` 应用。
把基准的意图写清楚之后，三方跑的是同一份有定义的代码。

### 6.4 xgboost：gnu89 的 for-init 作用域

`xgboost.c` 在外层 `for (size_t i = ...)` 里嵌套 `for (uint8_t i = 1; ...)`。
`-std=gnu89` 下 for-init 里的声明泄漏到外层作用域，直接"redefinition with a
different type"。改成 `-std=gnu99`（正常的 for-init 作用域），同时加
`-Wno-implicit-function-declaration -Wno-implicit-int` 让依赖隐式声明的内核
继续编译。

### 6.5 运行库补齐

`m5-bench-runtime.c` 补了 `memmove` / `strchr` / `strrchr` / `isdigit` /
`isxdigit` / `isspace` / `isalpha` / `isalnum`（wikisort 与 slre 需要的），
`rm_math.c` 补了 `sqrt`（牛顿迭代）—— 之前没提供是因为注释说"后端尚不支持
FP setcc 选择"，但那条限制在本轮修 FP select 时已经消掉了。

## 7. 复现

```bash
bash _tools/accept-all.sh --full        # 22/22
python3 _tools/cmp-embedded.py          # 主基准三路静态
python3 _tools/cmp-embedded2.py         # 嵌入式套件三路静态
bash _tools/cmp-dyn-stats.sh            # CoreMark/Dhrystone 动态
bash _tools/linpack-dyn-fixed.sh        # LINPACK 动态
```
