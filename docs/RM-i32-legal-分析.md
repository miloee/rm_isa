# i32 合法化：消除 32 位运算边界上的 slli/srli 对

> 提交：937919d（llvm: make i32 a legal type ...）
> 目标：让 i32 成为 SelectionDAG 的合法类型，32 位运算直接选 W 指令，
> 把 RM 相对 RV64GC 的静态指令数差距从 +28.1% 压到 **+17.6%**。

## 1. 结论

| 指标（-O2，同一份 IR / 同一 llc） | 改前 | 改后 | 变化 |
|---|---|---|---|
| 静态 .text 指令数（CoreMark+Dhrystone+LINPACK） | 5729 | **5258** | **−471（−8.2%）** |
| RM vs RV64GC 指令数 | +28.1% | **+17.6%** | −10.5 个百分点 |
| 条件分支 / 跳转（RM / RV） | 336 / 368 | 338 / 370 | 持平 |
| 动态 CoreMark 10 iter -O2（m5-bench-steps） | 1,345,187 | **1,217,546** | **−9.5%** |
| 动态 Dhrystone 300 runs -O2（m5-bench-steps） | 265,715 | **240,351** | **−9.5%** |
| 动态 CoreMark 10 iter -O0 | 2,489,135 | 2,407,813 | −3.3% |
| 动态 Dhrystone 300 runs -O0 | 433,446 | 407,798 | −5.9% |

模块级（RM -O2 静态指令）：

| 模块 | 改前 | 改后 |
|---|---|---|
| coremark/core_main | 787 | 737 |
| coremark/core_list_join | 979 | 896 |
| coremark/core_matrix | 867 | 674 |
| coremark/core_state | 446 | 407 |
| coremark/core_util | 133 | 156 |
| coremark/portme | 21 | 21 |
| dhrystone/dhry_pack_1 | 828 | 791 |
| dhrystone/dhry_pack_2 | 125 | 120 |
| linpack/linpack | 1543 | 1456 |

（core_util 反而 +23：它是纯 i8/i16 代码，i8/i16 从 i64 提升改为提升到 i32，
旧的 "SIGN_EXTEND_INREG(i64) 融合成 W 指令" 技巧不再命中，属于遗留项，见 §9。）

## 2. 核心不变量：i32 值在寄存器里恒为"符号扩展形态"

```
i32 值 v  ⇒  寄存器 64 位内容 = sext32(v) = (v < 0 ? 0xFFFFFFFF_xxxxxxxx : 0x00000000_xxxxxxxx)
```

选择这个形态（而不是零扩展）的理由：

1. 与 ISA 的 **W 指令约定**一致：addw/subw/mulw/sllw/sraw/divw/remw 的结果都是
   "32 位结果符号扩展到 64 位"（RM-ISA-Manual 第 5 节通用规则第 3 条）；
2. C 的 `int` 是最常见的 32 位类型，符号扩展形态让 `sext` 免费；
3. 64 位的 and/or/xor 作用在符号扩展形态上仍保持该形态（逐位可证：
   `sext(a) & sext(b) = sext(a & b)`，| 和 ^ 同理），所以 AND/OR/XOR 不需要 W 形式；
4. 无符号比较不需要任何修正，见 §4。

由此得到几条"零指令"或"一条指令"的边界规则：

| IR 节点 | 选成 | 指令数 |
|---|---|---|
| `sign_extend i32 -> i64` / `any_extend i32 -> i64` | 直接用操作数（不变量保证高 32 位已正确） | 0 |
| `trunc i64 -> i32` | `addiw rd, rs, 0`（sext.w） | 1 |
| `zext i32 -> i64` | `slli rd, rs, 32; srli rd, rd, 32` | 2 |
| `sext_inreg (i32, i8/i16)` | `sext.b` / `sext.h` | 1 |
| `i32 load` | `lw`（符号扩展正好得到该形态） | 1 |

## 3. 逐指令映射

| IR 操作（i32） | 指令 | 说明 |
|---|---|---|
| add / sub / mul | addw / subw / mulw | 结果天然符号扩展 |
| shl（寄存器量） | sllw | 低 32 位左移 + 符号扩展 |
| sra（寄存器量） | sraw | |
| srl（寄存器量） | srlw + addiw 0 | 见 §5：模拟器把 srlw 零扩展 |
| shl（常量 k） | slli k + addiw 0 | 无 slliw，需恢复符号扩展形态 |
| sra（常量 k） | srai k | 符号扩展形态下算术右移仍正确 |
| srl（常量 k） | slli 32 + srli 32+k | 逻辑右移结果 bit31=0，零扩展即正确形态 |
| and / or / xor | and / or / xor（64 位） | 保持形态；小常量折成 andi/ori/xori |
| sdiv / srem | divw / remw | |
| udiv / urem | divuw / remuw + addiw 0 | 见 §5 |
| 与常量 add/sub | addiw imm | 常量折叠（|imm| ≤ 1024） |
| 比较（有/无符号） | slt / sltu，与常量 slti / sltiu | 见 §4 |
| 条件选择 | csel（mv r15 + csel） | CSEL 节点放宽到 i32 |
| i32 -> f32/f64 | fcvt.s.w / fcvt.d.w（有符号），`.wu`（无符号） | 省掉原来先扩成 i64 的移位对 |
| f32/f64 -> i32 | fcvt.w.* / fcvt.wu.* (+addiw) | |
| clz/ctz/popcount | clz(x<<32) / ctz / cpop(zext(x)) | ISA 只有 64 位版本 |
| bswap/rotl/rotr/mulhu/mulhs | 声明 Expand（通用展开用到合法的 i32 移位/位运算） | 无 32 位形式 |

i8/i16 仍然非法，提升到 **i32**（原来是提升到 i64）；它们的载入/截断用
`lb/lbu/lh/lhu`、`zext.b/zext.h/sext.b/sext.h`，掩码 `x & (2^N-1)`
（N<32）仍用 slli/srli 或 zext.b/h 优化。

## 4. 无符号比较为什么不需要修正（关键论证）

常见误区是"W 指令符号扩展，直接 sltu 会错"。在**符号扩展形态**下这是错的结论，
因为映射

```
φ: u32 -> u64,  φ(u) = sext32(u)
   u < 2^31 : φ(u) = u
   u >= 2^31: φ(u) = u + 2^64 - 2^32
```

是严格单调递增的（前段落在 [0, 2^31)，后段落在 [2^64-2^31, 2^64)，段内平移）。
所以 `sltu(sext32(a), sext32(b)) == (a_u < b_u)`，`bltu` 同理。
例：a=0x80000000, b=0x7fffffff ⇒ φ(a)=0xFFFFFFFF80000000 > φ(b)=0x7fffffff，
sltu 为假，与无符号语义一致。

真正需要修正的是**不成立的形态**（提升表示里高 32 位任意），旧的 i64-only
实现因此要在 SETCC 前插入 zext。现在不变量成立，比较类全部一条指令。
附带地：常量比较可以直接用 slti/sltiu（i32 无符号比较的立即数取 [0,1023]，
因 φ 保序，64 位无符号比较与 32 位一致）。

## 5. 模拟器 srlw/divuw/remuw 与 ISA 手册的不一致

RM-ISA-Manual 规则："带 w 后缀的运算结果按 32 位符号扩展"，
但两个模拟器对这三条只做零扩展：

- `RM-Tools/sim/sim.cpp` 的 case 0x13（srlw）= `uint32(a) >> (b&31)`；
- spike-rm `rm/rm_exec_int.cc` 同款；
- divuw/remuw（0x17/0x19）同样少了符号扩展。

选择器对这三条统一补一条 `addiw rd, rd, 0`：

- 若按手册语义（符号扩展），addiw 是幂等的；
- 若按模拟器的零扩展语义，addiw 把结果修正成符号扩展形态。

这样代码对两种语义都正确，代价是 srlw/divuw/remuw 各多一条（用到的地方很少：
CoreMark 里 lshr i32 共 9 处、udiv i32 4 处）。后续如果修模拟器，可以去掉 addiw。
（常量 srl 走 slli32+srli32，不依赖这条语义。）

## 6. 调用约定

- `RMCallingConv.td` 的 CC_RM/RetCC_RM 加上 i32：i32 实参/返回值用 r21..r28，
  栈参数仍 8 字节槽；
- 调用者传 i32 时寄存器内容就是不变量形态（签名参数由 DAG 的
  getCopyToParts/扩展处理，i32 本身不变）；被调用者按不变量直接使用，
  不做额外扩展。所有 RM 代码都由本后端生成，跨模块一致；
- 汇编入口（crt0 等）传 i32 的地方只有 argc（`lwu r21, 0(r18)`，非负小值，
  零扩展 == 符号扩展形态）；
- i8/i16 形参由类型合法化提升成 i32 后再进 CC（RegisterVT），因此 td 里不需要
  i8/i16 规则。

## 7. 关键代码位置

- `RMRegisterInfo.td`：GPR 加 i32；
- `RMISelLowering.cpp`：`addRegisterClass(MVT::i32)`、i32 的 operation actions
  （ALU Legal / bswap-rotl-rotr-mulhu-mulhs Expand / SELECT,SELECT_CC,BR_CC Custom）、
  SELECT 下降按值类型生成 CSEL；
- `RMISelDAGToDAG.cpp`：常量折叠、W 形式选择、SIGN_EXTEND/ZERO_EXTEND/ANY_EXTEND、
  TRUNCATE(addiw)、SIGN_EXTEND_INREG(i32)、SETCC(含 slti/sltiu)、LOAD 的扩展选择、
  FP 转换的 W 形式、CSEL 值类型；
- `RMISel.td`：CSEL SDNode 类型约束放宽到"值类型一致（i64/i32）+ 条件 i64"。

## 8. 自测

- `_tools/i32-ops-check.sh`（源码 `_tools/i32-ops.c`，可重复运行）：
  20 个边界值两两组合（400 对）×
  有符号/无符号 加/减/乘/除/余/移位/比较 + i32<->i64 符号/零扩展 + trunc +
  f32<->i32 bitcast + 常量比较 + 运行时移位量为 0 的情况；
  在 spike-rm 和 rmsim 上，-O0/-O2 的退出码与原生 gcc 完全一致；
- `llc -verify-machineinstrs` 在 -O0/-O2 下均通过；
- 全量验收 `bash _tools/accept-all.sh --full`：PASS=20 FAIL=0。

## 9. 遗留与后续

1. **core_util +23**：纯 i8/i16 代码。i8/i16 提升到 i32 后，旧的
   `SIGN_EXTEND_INREG(i64 ADD/SUB/...)` → W 指令的融合不再命中；
   若要让位/半字代码也变好，需要把 i8/i16 也做成合法类型（需要 subword 规范形态
   与更多 sext/zext 融合），风险较大，本轮未做。
2. 残留 `slli 32 / srli 32` 对约 60 组：来自 i32→i64 的零扩展（数组下标、
   地址计算）。RV64 同样需要 slli+srli，属于 ISA 没有 zext.w 的固有成本。
3. 地址物化仍是 auipc+3×addi（4 条）：静态指令里 addi 有 438 条来自这里，
   是剩余 +17.6% 的最大结构性来源，需要 ISA 级 addi12 提案
   （docs/RM-ISA-改进提案-addi12.md）。
4. 常量移位 shl 的 addiw、srlw/divuw/remuw 的 addiw 属于"恢复符号扩展形态"的
   固定成本；如果 ISA 增加 slliw/srliw/sraiw 或修正模拟器语义，可再省。
5. 回退：`git revert 937919d`（或 `git checkout 937919d~1 -- llvm-target/RM-mc`
   后重建）即可回到 +28.1% 的 last-good。
