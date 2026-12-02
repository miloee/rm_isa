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
| `RM-Tools/` | 汇编器 + 模拟器（`asm.mjs` / `iss.cjs`） |
| `llvm-target/RM/` | 曾经尝试的 LLVM 官方后端（已放弃，留作参考） |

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
```

## 当前状态

- dhrystone 2.0 跑通：461,460 步正常停机，全部校验值正确（含 `Int_1_Loc`/`Int_2_Loc`/`Int_3_Loc`）。
- 条件执行 pass 生效：`sel` / `maxv` / `cmpb` 三个菱形全部消成分支为 0 的 `csel` 序列。
- 汇编器/模拟器：10/10 指令级测试通过，编码表与汇编器交叉校验一致。
- 下一步：寄存器分配（当前是栈式分配）、libc 桩补全、coremark / linpack。

更详细的设计决策与编码预算见 `RM-README.adoc` 与 `RM-ISA-Manual.adoc`。
