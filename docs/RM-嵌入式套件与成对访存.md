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
| TACLe | 19/20（matrix1 是 clang 的 UB 优化，见下） |
| BEEBS | 16/16 |
| Embench | 15/16（slre 编译期慢、nsichneu 需约 2e9 步，见下） |
| MiBench small | **7/7** |
| SciMark2 | PASS（五个内核 checksum 三方一致） |
| mbedTLS | PASS（MD5/SHA1/SHA256 三方摘要一致） |

**matrix1 说明**：clang `-O2` 把 `matrix1_return()` 里 `C[i] (i <= 100)` 的
越界读当作 UB，直接生成了一个 `for(;;);` 死循环（IR 层就是 `20: br label %20`）。
同一份 IR 用 RV64 后端编译出来也是 `j .` 自循环——不是 RM 后端的问题。

**slre / nsichneu 说明**：这两个是**编译/运行时间**问题，不是正确性。

* `slre`：`llc -O2` 在它上面要 60–95 秒。定位结果是 Loop Strength Reduction
  在把 `slre_match` 内联后的超大函数上爆炸——`-O1`/`-O0` 正常，
  `-disable-lsr` 后 0.02 秒；`opt -passes=loop-reduce` 单独跑同一文件也是
  0.02 秒（说明是 llc 的 IR 管线到达 LSR 时的函数形态问题，不是 LSR 本身）。
  试过三种 LSR 代价序（LLVM 默认 / Insns 优先 / NumBaseAdds 折算寄存器）
  都慢，`-lsr-complexity-limit` 也无效。属于**预存缺陷**：上一轮 Embench
  全量跑同样在这里超时（当时的上限是 700 s）。
* `nsichneu`：本身就是约 2×10⁹ 步的大基准（rmsim 的 `--stats` 正好在 2e9
  步上限收住，`spike-rm` 跑 600 s 还没完）。原生构建同样要跑很久。

## 5. 复现

```bash
bash _tools/accept-all.sh --full        # 22/22
python3 _tools/cmp-embedded.py          # 主基准三路静态
python3 _tools/cmp-embedded2.py         # 嵌入式套件三路静态
bash _tools/cmp-dyn-stats.sh            # CoreMark/Dhrystone 动态
bash _tools/linpack-dyn-fixed.sh        # LINPACK 动态
```
