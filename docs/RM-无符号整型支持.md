# 无符号整型（u8/u16/u32）在 RM 上的支持

> 前置：提交 937919d 让 i32 成为合法类型，约定 **i32 值在寄存器里恒为符号扩展形态**
> （`sext32`，高 32 位 = bit31）。详见 `docs/RM-i32-legal-分析.md`。
> 本轮提交：
> - `97a09a8` sim: sign-extend W-suffix results per ISA manual (srlw/divuw/remuw/fcvt.wu)
> - `e35b14a` llvm: drop the addiw canonicalisation workaround for W-suffix results
> - `73ac00a` tests: add unsigned integer differential suite (uint-check)

## 1. 结论

| 指标 | 结果 |
|---|---|
| 模拟器缺陷 | rmsim / spike-rm 的 `srlw`/`divuw`/`remuw`/`fcvt.wu.*` 只做零扩展，已按手册改为 32 位符号扩展 |
| 选择器兼容 addiw | 3 处（`fcvt.wu`、`divuw/remuw`、`srlw`）全部删除，W 指令一条到位 |
| 两个模拟器逐位一致 | ISA 级 37 个用例，两模拟器 `--dump-regs` 转储逐位相同 |
| 无符号差分测试 | `_tools/uint-check.sh`：9 个 section × -O0/-O2，PASS=18 FAIL=0（spike-rm 与 rmsim 都比对） |
| 测试灵敏度 | 同一批 -O2 ELF 放到"零扩展旧模拟器"上跑，sec0 哈希 `0xdf488f62 != 0xe9b27dbc`，sec8 `0x7dc952a0 != 0x4b33a07e` |
| 静态指令数（CoreMark+Dhrystone+LINPACK，-O2） | 5255 条，RM vs RV64GC **+17.5%**（去掉 addiw 前 5258 / +17.6%，见 §6） |

## 2. 模拟器缺陷与修复

`RM-ISA-Manual` §2.4 通用规则 3：**带 w 后缀的运算结果按 32 位符号扩展**；
§3.8 也把 `addw r[rd] = sx((r[rs1]+r[rs2]) & 0xffffffff, 32)` 作为范式。
`addw/subw/sllw/sraw/mulw/divw/remw/addiw` 都是对的（一直用 `sext` 包了结果），
但下面四条漏掉了符号扩展：

| 指令 | 位置 | 修复前 | 修复后 |
|---|---|---|---|
| `srlw` | `RM-Tools/sim/sim.cpp` case 0x13；`_tools/spike-rm/rm/rm_exec_int.cc` | `(uint32)a >> (b&31)`（零扩展） | `sext32((uint32)a >> (b&31))` |
| `divuw` | 同上 case 0x17 | `(uint32)a / (uint32)b`，除零给 `0xffffffff`（零扩展） | 同上再 `sext32`，除零给 `sext32(0xffffffff)` = 全 1 |
| `remuw` | 同上 case 0x19 | `(uint32)a % (uint32)b`（零扩展） | 同上再 `sext32` |
| `fcvt.wu.s/.d` | `sim.cpp` 浮点→整数 kind=1；`_tools/spike-rm/rm/rm_exec_fp.cc` | 32 位结果高半清零 | 32 位结果再 `sext32`（与 RISC-V `fcvt.wu.*` 一致） |

注意 `fcvt.wu` 是第四处：它不是"运算指令"字面意义上的 W 指令，但（a）结果类型带 w、
（b）手册规定"写寄存器的指令总是写满 64 位"、i32 规范形态要求 sext、
（c）与 RISC-V `fcvt.wu.*` 语义一致。选择器原先为它单独补的那条 addiw
（`FP_TO_UINT i32` 分支）与 srlw/divuw/remuw 的三处是同一类兼容代码，因此一并修掉。

**验证**：新增 `_tools/sim-wop-check.py`。它生成一份手写 .s（37 个用例：
`sllw/srlw/sraw/addw/subw/divuw/remuw/fcvt.wu.s/fcvt.wu.d`，覆盖 bit31 置位/清零、
移位量 0/1/4/31/32/33、除零、2^31、2^32-1、2^32-256、2^32、NaN），每个结果写进
独立寄存器，然后
1. 逐项对照按手册语义算出的期望值（两个模拟器都比）；
2. 要求 spike-rm 与 rmsim 的整份 `--dump-regs` 转储逐位相同。

结果：`37/37 match, dumps bit-identical`。差异样例（修复前 → 修复后）：
`srlw 0xffffffff, 0` 给 `0x00000000ffffffff` → `0xffffffffffffffff`；
`divuw 0x80000000, 1` 给 `0x0000000080000000` → `0xffffffff80000000`；
`fcvt.wu.s 2147483648.0f` 给 `0x0000000080000000` → `0xffffffff80000000`。

## 3. 删除选择器的兼容 addiw

`llvm-target/RM-mc/CodeGen/RMISelDAGToDAG.cpp` 三处：

| IR 节点 | 指令 | 删除的兼容指令 |
|---|---|---|
| `ISD::FP_TO_UINT`（i32） | `fcvt.wu.s/.d` | `addiw rd, rd, 0` |
| `ISD::UDIV/UREM`（i32） | `divuw/remuw` | 共用的 `addiw rd, rd, 0` |
| `ISD::SRL`（i32，寄存器移位量） | `srlw` | `addiw rd, rd, 0` |

保留的 addiw 都是真需要的，不属于这次兼容代码：
- 常量 `i32 shl`：`slli k` 是 64 位左移，结果不是 W 形态 → `slli + addiw 0`；
- 常量 `i32 srl`：走 `slli 32 + srli 32+k`，不碰 srlw；
- `i64 -> i32` 截断：`addiw rd, rs, 0` 就是 sext.w；
- `f32 -> i32` bitcast：`fmv.x.w` 只保证低 32 位，高半是 FP 指令清零的；
  手册对 `fmv.x.w` 只说"低 32 位互搬"，不适用 W 后缀规则，所以仍补 addiw。

代码生成核对（`-O2`，section 8 目标文件）：

    srlw   r1, r21, r2            (无 addiw)
    divuw  r21, r21, r22          (无 addiw)
    remuw  r21, r21, r22          (无 addiw)
    fcvt.wu.s r1, r1              (无 addiw)

## 4. 无符号差分测试 `_tools/uint-check.sh`

设计：**同一份 `_tools/uint-tests.c` 编译两遍**
- 原生：`gcc -O1 -DNATIVE`，`main` 打印 32 位哈希；
- RM：`clang -O0/-O2 -S -emit-llvm` → `llc -mtriple=rm` → `ld.lld`，
  `main` 直接 `return` 同一个 32 位哈希；用 spike-rm `--dump-regs` 取 r21
  的低 32 位（不加 `--syscall`），并与 rmsim 交叉比对；同时比较退出码（r21&0xff）。

输入来自固定种子的 xorshift32（`volatile` 种子，-O2 不会把整个循环常量折叠），
`pick()` 按 1/8 概率注入边界值 0、1、2^31-1、2^31、2^31+1、2^32-1、2^32-2。
每个类型 200 组。

| section | 覆盖 |
|---|---|
| 1 arith | u8/u16/u32 加/减/乘/除/余；除数 0 按 C UB 跳过；常量除数 1/3/7/10/2^k/0x80000000/0xffffffff（强度削减） |
| 2 cmp | u8/u16/u32 的 ult/ule/ugt/uge/eq/ne 全部谓词 + 常量比较 |
| 3 shift | u32/u64 左移、逻辑右移；运行时移位量与常量 0/1/15/30/31（u64 加 32/63）；有符号 sra 对照 |
| 4 conv | u8/u16/u32→u64/i64 零扩展；i8/i16 符号扩展对照；i64→u32/u16/u8 截断；u32↔float/double（fcvt.s.wu/fcvt.d.wu/fcvt.wu.s/fcvt.wu.d）；u64→f64/f32；f64→u64；i32↔u32 bitcast；有符号 int↔float 对照 |
| 5 ovf | `__builtin_{add,sub,mul}_overflow` 的无符号版（u8/u16/u32）：结果与溢出标志都进哈希；溢出结果再进分支 |
| 6 load | lbu/lhu/lwu（含 lb/lh/lw 对照）从 256 字节缓冲读；无符号加载再进除法/取余/移位/比较（丢掉零扩展会变） |
| 7 mixed | C 整型提升：int 与 unsigned 混合算术变无符号、无符号比较、`-1 < 0u`、窄类型提升 |
| 8 canon | **规范形态探针**：把 i32 W 指令结果再经 `sext i32->i64`（后端零指令）和有符号比较读回；寄存器若被零扩展，哈希就变 |

**灵敏度**（关键）：section 8 的探针在 -O2 下能抓住模拟器零扩展缺陷。
把同一批 -O2 ELF 放到修复前的 rmsim 上跑：

| ELF | 修复后 rmsim | 修复前 rmsim |
|---|---|---|
| s0.O2.elf | `0xffffffffe9b27dbc` | `0xffffffffdf488f62` |
| s8.O2.elf | `0x000000004b33a07e` | `0x000000007dc952a0` |

-O0 不敏感是**预期现象**：clang -O0 把每个 i32 值都落栈（`sw`）再读回（`lw`），
`lw` 本身就是符号扩展加载，等于替模拟器补了规范化。所以 -O0/-O2 都要跑，
这条缺陷只会在 -O2 暴露。

几个测试本身的坑（都已处理）：
- 64 位值不能进 `li` 伪指令（只有 lu12i+addi 范围）→ 常量放 .data 用 ld 读；
- `divuw` 的 32 位商只有"除数为 1"时才 bit31 置位（除数为 0 属 C UB），
  所以用 `noinline` 函数 + `volatile` 除数 1 强制 -O2 保留真 divuw；
- `x % y` 若编译器能证明 `x < 2y` 会自己展开成 cmp+sub（remuw 消失），
  所以除数范围故意不可推断；
- 任务描述里"无符号数移位量 32/63/64 是 well-defined"在 C 里不成立：
  移位量 ≥ 类型宽度就是 UB。C 级只在类型宽度内测；ISA 的 5/6 位移位量取模
  由 `_tools/sim-wop-check.py`（srlw shamt=32/33）和既有 i32 测试覆盖。

## 5. 顺带发现、但本轮未修的既有问题

1. **`llc -verify-machineinstrs` 对 void 函数报错**（与无符号无关）：
   `RET` 伪指令静态带 `Uses = [R21]`（`RMInstrFormats.td`），void 函数的 r21
   从未定义，机器码校验器报 `Using an undefined physical register`。
   值返回函数不受影响。修法是给 void 返回加一条不带 `Uses` 的 `RETV` 伪指令
   （`RMISD::RET` 再分一个 void 变体），属于独立改动，本轮没做。
   为绕开它，`uint-tests.c` 的辅助函数都返回哈希（不写 void 函数），
   这样 -O0 也能开 `-verify-machineinstrs`。
2. **`slliw/srliw/sraiw` 缺失**：常量 `i32 shl` 仍需 `slli + addiw` 两条，
   属于 ISA 提案问题，与本轮无关。

## 6. 验收与数字

全绿：`bash _tools/accept-all.sh --full` → **PASS=20 FAIL=0**。

| 验收项 | 结果 |
|---|---|
| `bash _tools/uint-check.sh` | **PASS=18 FAIL=0**（9 sections × -O0/-O2，spike-rm + rmsim 都比） |
| `python3 _tools/sim-wop-check.py` | 37/37 用例符合手册语义，两模拟器 `--dump-regs` 逐位一致 |
| `bash _tools/m5-c-suite.sh` | 17/17 |
| `bash _tools/m5-c-suite-opt.sh` | 17/17 |
| `bash _tools/m5-coremark-llc.sh` | PASS（O0/O2 每级 CRC 一致） |
| `bash _tools/m5-dhrystone-llc.sh` | PASS |
| `bash _tools/m5-linpack-llc.sh` | PASS（norm=1.945618） |
| `python3 _tools/m5-random-diff.py 30 20261204` | PASS=30 FAIL=0 |
| `bash _tools/accept-all.sh --full` | PASS=20 FAIL=0 |
| `bash _tools/i32-ops-check.sh`（附带回归） | FAIL=0 |

### 静态指令数（同一份 LLVM 23.1.7 / 同一份 IR / -O2，CoreMark+Dhrystone+LINPACK）

| | RM | RV64GC | RV64 |
|---|---|---|---|
| 指令数 TOTAL | **5255** | 4471 | 4512 |
| 条件分支 | 338 | 371 | 371 |
| 跳转 | 370 | 393 | 393 |

RM vs RV64GC：**+784（+17.5%）**。

去掉 3 条兼容 addiw 之前是 5258 / +787（+17.6%），即静态少 3 条指令
（-0.06 个百分点）——数量小是因为 -O2 下寄存器形态的 srlw/divuw/remuw 本来就不多；
真正的收益是把"模拟器语义 == 手册 == 选择器规范形态"三者对齐，不再为模拟器缺陷
付固定成本，也不再让后续优化（例如给 ISA 加 slliw/srliw/sraiw）被这条兼容代码拖住。

### 动态步数（`_tools/m5-bench-steps.sh`，spike-rm `--stats` 的 steps=）

| 基准 | 本轮 -O0 | 本轮 -O2 | i32 合法化时（937919d 之后） |
|---|---|---|---|
| Dhrystone 300 runs | 407,798 | 240,351 | 407,798 / 240,351 |
| CoreMark 10 iter | 2,407,811 | 1,217,544 | 2,407,813 / 1,217,546 |

即 CoreMark 动态少 2 步（-O0/-O2 各 2），Dhrystone 没执行到被删的那几条；
和静态少 3 条吻合。性能实质不变，这一轮的收益是语义正确性与后续优化空间。

