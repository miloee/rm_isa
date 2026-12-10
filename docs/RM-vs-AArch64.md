# RM vs AArch64 对比（同 IR / 同 LLVM 23.1.7 / -O2）

> 用同一个 LLVM 23.1.7 源码树单独编了一个只含 AArch64 的 llc
> （`_tools/build-aarch64-llc.sh` → `/home/milo/rvv-alt/llvm-official/build-aarch64`），
> 这样 RM / RV64GC / AArch64 三条后端吃的是**同一份 clang IR、同一个优化器版本、
> 同样的 -O2**，差异只来自 ISA 和后端选择。纯标量 AArch64（不开 SVE/NEON）。

## 1. 总量对比

| 后端 | 静态指令 | 条件分支 | 跳转 |
|---|---|---|---|
| **RM** | 4189 | **343** | 374 |
| RV64GC | 4471 | 371 | 393 |
| AArch64 | 3982 | 347 | 550 |
| RM vs AArch64 | **+207（+5.2%）** | −4 | −176 |

分基准：

| 基准 | RM | RV64GC | AArch64 | RM−A64 |
|---|---|---|---|---|
| CoreMark | 2362 | 2452 | 2238 | +124 |
| Dhrystone | 713 | 779 | 724 | −11 |
| LINPACK | 1164 | 1240 | 1284 | **−120** |

RM 在 LINPACK 上比 AArch64 还少 120 条（AArch64 的 linpack main 有 221 条跳转，
长调用 `bl` 和尾部合并吃掉了它的优势；RM 靠 2 条指令的地址物化和 `fmadd` 反超）。
差距集中在 CoreMark（+124）。

## 2. AArch64 领先的原因（逐项）

1. **成对访存 `stp/ldp`**：ARM64 的函数序言/尾声和结构体拷贝用一条存两个寄存器。
   RM 的 ISA 里其实也有 `ldp/stp`（"load/store pair"，`ldp ±16KB`），但 **CodeGen
   从来没用过**（`grep ldp llvm-target/RM-mc/CodeGen` 为空）。这是 RM 最直接可补的一块。
2. **三操作数 ALU**：AArch64 `add rd, rs1, rs2` 直接出结果，RM 的两地址约束会产生
   `mv`（本轮之前 `mv` 是最大单项；现在已压到 591 条 vs A64 的 mov/csel/orr 996 条，
   这一项 RM 已经不比 ARM 差）。
3. **更宽/更规整的立即数**：ARM64 的 `addi` 12 位、`ldr/str` 12 位缩放、还有
   逻辑立即数；RM 是 11 位 I-ALU + 12 位缩放访存。
4. `cbz/cbnz/tbz/tbnz` 与三操作数 `csel`：RM 用 `beq/bne/blt/bge` + `csel(经 r15)`，
   条件分支数反而更少（343 vs 347）。

## 3. 下一步可做

- **`ldp/stp` 成对访存形成**：需要寄存器对约束（rd 与 rd+1 连续、偏移对齐），
  LLVM 里对应 "load/store pair" 形成 pass 的思路；序言/尾声先做最省事
  （按 CFI 顺序把相邻的 `sd` 合成 `stp`）。
- 更宽的 ALU 立即数（11→12 位）在同一次改动里能顺带把 I-ALU 的残余 addi 也减掉。

## 4. 复现

```
bash _tools/build-aarch64-llc.sh      # 单独编 AArch64 llc（不动 RM 工具链）
python3 _tools/cmp-arm.py             # 三家对比表
python3 _tools/cmp-arm-class.py       # 按指令类别的差异
```
