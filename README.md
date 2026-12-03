# RM 指令集（RISC-V MILO）

从零设计的一套 64 位指令集，目标是能跑 Linux，核心取向是**减少跳转**：小段条件逻辑用条件选择（`csel`/`cmov`）完成，而不是产生分支。条件是普通通用寄存器（`r0`–`r15`），没有标志寄存器——这是它和 x86/ARM 最根本的区别。

向量与矩阵只在编码空间里预留（逃逸区 `0x78`–`0x7F`），具体设计不在此定义。

## 目录

| 路径 | 内容 |
|---|---|
| `RM-ISA-Manual.adoc` | 标量卷：编程模型、编码、指令分类、ABI、扩展路线、空间预算 |
| `RM-Encoding-Table.adoc` | 完整编码表，逐条含语义与示例编码 |
| `RM-Test-Vectors.csv` | 编码测试向量 |
| `RM-Compiler/` | 自研编译器后端：LLVM IR → RM 汇编（含条件执行 pass） |
| `RM-Tools/` | 汇编器 `asm.mjs`；**C++ 功能模拟器 `sim/`（新，推荐）**；JS ISS `iss.cjs`（保留作 oracle） |
| `llvm-target/RM/` | 旧 LLVM 官方后端骨架（12-01 放弃，留作参考） |
| `llvm-target/RM-mc/` | RM 的完整 LLVM MC 层（M1 已通过：汇编 416/416 编码一致、反汇编往返 416/416） |

## 流水线

```
C 源码
  -> clang（RISC-V 前端）生成 LLVM IR
  -> RM-Compiler/rmcc.mjs：IR 解析 / 条件执行 pass / 指令选择 / 帧分配 / 汇编输出
  -> RM 汇编
  -> RM-Tools/iss.cjs：汇编 + 执行 + 结果校验
```

## 快速开始（WSL / Linux）

需要 `clang`（能生成 RISC-V IR 即可）和 Node.js 18+。

```bash
# 1. C -> LLVM IR（合并成 build/merged.ll）
bash RM-Compiler/tools/build.sh RM-Compiler/tests/abs2.c ...

# 2. IR -> RM 汇编
node RM-Compiler/rmcc.mjs RM-Compiler/build/merged.ll RM-Compiler/build/out.s

# 3. 汇编 + 运行
node RM-Compiler/tests/run.mjs
```

`clang` 不在 PATH 时，用环境变量指定：

```bash
RM_CLANG=/path/to/clang bash RM-Compiler/tools/build.sh ...
```

## 测试

```bash
node RM-Compiler/tests/run.mjs        # 端到端 + 条件执行 pass
node RM-Compiler/tests/data-test.mjs  # 全局/字符串/结构体/switch/printf
node RM-Tools/tests.cjs               # 指令级 10 项
node RM-Compiler/tools/run-dhrystone.mjs   # dhrystone 全流程
node RM-Compiler/tools/run-coremark.mjs    # CoreMark（需先 build-coremark.sh）
node RM-Compiler/tools/run-linpack.mjs     # Linpack（需先 build-linpack.sh）

# C++ 模拟器（推荐，~500 Msteps/s）：
cd RM-Tools/sim && make
node RM-Compiler/tools/run-dhrystone-sim.mjs
node RM-Compiler/tools/run-coremark-sim.mjs
node RM-Compiler/tools/run-linpack-sim.mjs
```

> 当前是 **clang 前端 + 自研 rmcc 后端 + 自研 ISS** 的可用链路。
> 完整 LLVM 官方 target 的计划见 [`docs/RM-完整LLVM计划.md`](docs/RM-完整LLVM计划.md)；
> 2026-12-03：`llvm-target/RM-mc/` 已作为 LLVM 实验 target 编译通过，`llvm-mc -triple=rm` 可汇编全部 416 条指令；详见 [RM-LLVM-M1进度.md](docs/RM-LLVM-M1进度.md)。

## 当前状态

**三个基准全部跑通并校验通过**（clang 前端 + 自研 rmcc 后端 + 自研 ISS；2026-12-02）：

| 基准 | 配置 | ISS 步数 | 校验结果 |
|---|---|---|---|
| dhrystone 2.0 | 100 runs | 528,296 | Int_Glob=5、Bool_Glob=1、Ch_1/Ch_2、Arr_1_Glob[8]=7、Arr_2_Glob[8][7]=110、Int_1_Loc=5、Int_2_Loc=13、Int_3_Loc=7 全部正确 |
| CoreMark 1.0 | profile 1.2K / 1 iter | 594,986 | seedcrc=0x4eaf；crclist=0x6a79、crcmatrix=0x5608、crcstate=0xe5a4（与官方已知值一致，"Correct operation validated"） |
| CoreMark 1.0 | 2K performance / 2 iter | 4,162,564 | crclist=0xe714、crcmatrix=0x1fd7、crcstate=0x8e3a（与官方已知值一致） |
| Linpack (double, 24×24) | 1 rep | 220,267 | info=0，norm=1.945618，解向量 b[0]=b[1]=b[N]=1.000000（与原生 gcc 参考输出逐位一致） |

- 条件执行 pass 生效：`sel` / `maxv` / `cmpb` 三个菱形全部消成分支为 0 的 `csel` 序列。
- 汇编器/模拟器：10/10 指令级测试通过，编码表与汇编器交叉校验一致。
- 后端已支持：浮点（fadd/fsub/fmul/fdiv/fsqrt/fcmp/fcvt/fmv）、64 位立即数、间接调用（jirl）、全局指针/数组初始化器、多模块 IR 合并（重命名 private 符号）、并行 phi 拷贝、大栈帧（>2KB，imm12 溢出处理）。
- 下一步：按用户要求改用**完整 LLVM** 做 RM 官方后端（见 `docs/RM-完整LLVM计划.md`）；当前 rmcc 后端保留为参考实现/对照。

更详细的设计决策与编码预算见 `RM-README.adoc` 与 `RM-ISA-Manual.adoc`。
