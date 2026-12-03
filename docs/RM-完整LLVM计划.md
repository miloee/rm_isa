# RM 完整 LLVM 后端计划（系统工程）

> 用户 2026-12-02 明确要求：**「我要用完整的 LLVM 的，这是个系统工程，我是直接要拿去用的。你做完现在这部分后要完整做的」**
> 即：先把手头的 dhrystone/coremark/linpack 编译执行收尾（已完成），
> 然后把 RM 从「clang 前端 + 手写 IR→汇编后端(rmcc)」升级为**完整 LLVM 官方 target**，可交付生产使用。
>
> **2026-12-02 12:08 状态校正**：用户 12:06 明确「先别干大活，把文档先整理正确就行了」。
> 本文是**计划**，不是已完成的进度。此前已做的只是探索性起步：
> ① WSL 建了独立 `build-rm` 基线（RISCV-only，llvm-mc 编译成功）；
> ② LLVM 源码 `Triple.h`/`Triple.cpp`/`TargetDataLayout.cpp` 打了 RM 架构补丁（单测编译通过，未提交）；
> ③ 生成了新 TableGen 骨架 `llvm-target/RM-mc/`（370 条定义 + 46 条待补，**未注册进 build**）。
> 旧的 `llvm-target/RM/` 是 12-01 放弃的 Lanai 模板骨架，两者不要混用。
>
> **2026-12-03 状态更新**：M0 与 M1 前半已完成 —— RM 已注册为 LLVM target，
> `llvm-mc -triple=rm --show-encoding` 汇编 **416/416** 条指令且编码与测试向量逐位一致；
> 详见 `docs/RM-LLVM-M1进度.md`，代码在 `llvm-target/RM-mc/`。M1 后半（反汇编器）、M2–M6 未做。

---

## 一、目标与验收

**总目标**：llvm-project 里有一个一等公民的 RM target，配合 LLVM 的 MC/CodeGen/ELF 基础设施，
让 `clang -target <rm-triple>` 直接产出 RM 目标文件/可执行文件；工具链（汇编/反汇编/链接/调试信息）
全部来自 LLVM，不再依赖手写 rmcc。

最终验收（按阶段）：

1. **llvm-mc 级**：416 条指令逐条汇编出的编码 == `RM-Test-Vectors.csv`；反汇编可逆。
2. **CodeGen 级**：现有 4 个回归程序（abs2/sum/fib/vsum）与 data-test 用 LLVM 编译，ISS 结果一致。
3. **基准级**：LLVM 编译的 dhrystone / CoreMark / Linpack，在 RM ISS 上跑出的校验值
   与 rmcc 版、原生 gcc 版一致（CoreMark 全部已知 CRC、Linpack 残差/解向量）。
4. **生产级**：DWARF 调试信息可用、-O2 正确、与 rmcc 做差分测试、能编 musl 子集。
5. **阶段二（可选后续）**：Linux 用户态（syscall ABI、ELF 装载、busybox/musl 移植）。

---

## 二、现状盘点（2026-12-02）

| 资产 | 状态 |
|---|---|
| `RM-ISA-Manual.adoc` / `RM-Encoding-Table.adoc` / `RM-Test-Vectors.csv` | 冻结的 ISA 基线：416 条指令，编码表与汇编器交叉校验过 |
| `RM-Tools/isa_table.json` | 416 条指令的机器可读编码库（可作为 TableGen 生成源） |
| `RM-Tools/asm.mjs` + `iss.cjs` | 自研汇编器/模拟器（含浮点、AMO/CAS、ldp/stp），当前唯一执行平台 |
| `RM-Compiler/rmcc.mjs` | 自研 IR→汇编后端；已完成 3 个基准，可作 **golden reference** |
| `llvm-target/RM/` | 2026-12-01 尝试过的 LLVM 后端骨架（TableGen + C++ 后端 + AsmParser/Disassembler），因与 Lanai 模板 ELF 常量冲突**被放弃**，代码保留 |
| WSL LLVM 23 源码 | `/home/milo/rvv-alt/llvm-project`（2026-11-18 构建，可增量编译） |

> 结论：ISA 和数据都在，缺的是把半成品 LLVM target 修完整并打通 MC→CodeGen→ELF→链接。

---

## 三、工作分解与里程碑

### M0 立项与基线（0.5–1 轮）
- 冻结 ISA v1.0 + RM ABI（寄存器用途、参数/返回、栈布局、对齐、可被调用者保存规则），写进 `RM-ISA-Manual` 附录。
- 建 build 目录：已有 `build-rm` 基线（当前 `LLVM_TARGETS_TO_BUILD=RISCV`）；M0 要把新骨架注册为实验 target 后重新配置 `LLVM_EXPERIMENTAL_TARGETS_TO_BUILD=RM`。
- 解决 ELF 常量冲突：给 RM 分配独立 `e_machine` 与 relocation 常量（或明确复用 EM_RISCV 变体并固定 ABI 标记），写死到 `RMELFObjectWriter`。
- 工具：已有 `llvm-target/RM-mc/utils/gen-rm-instrs.mjs` —— 从 `RM-Test-Vectors.csv` 生成 `RMInstrInfo.td`（已产出 370 条定义、46 条复杂格式待补）；后续 M1 可改为从 `isa_table.json` 生成更完整版本。

### M1 MC 层（汇编器 / 反汇编，1–2 轮）
- `RM.td`：寄存器类（64 GPR + 64 FP + 条件寄存器复用 r0–r15）、9 种指令格式、416 条指令定义。
- `RMInstrFormats.td` / `RMInstrInfo.td`：编码字段（major/funct/rd/rs1/rs2/imm）。
- `RMAsmParser`：助记符、操作数（含 `ldp/stp`、`csel` 的 cN、`movz/movk` 的 lslN）、伪指令（la/li/j/call/ret）。
- `RMDisassembler` + `RMInstPrinter`。
- **验收**：`llvm-mc -triple=<rm> --show-encoding` 输出 416/416 与测试向量一致；`llvm-mc -disassemble` 往返。

### M2 整数 CodeGen（2–3 轮）
- RegisterInfo：r0–r63（无硬连线零寄存器 → 用 lu12i/addi 落常量）、f0–f63。
- Calling convention：RM ABI（参数寄存器、返回、栈帧、可变参数）。
- FrameLowering：大栈帧（imm12 溢出用 lu12i+add）、ra 保存、alloca、成对 ldp/stp 序言尾声。
- ISel（建议 GlobalISel 或 DAG）：整数 ALU/位操作/乘除/移位/比较、分支、跳转、调用、原子 AMO/CAS。
- 条件执行：把 `select`/小 diamond 降到 `csel/cmov/cseli`（对齐 rmcc 的 if-conversion 语义）。
- 内存：`ld/st` 各宽度、`ldp/stp` 配对优化、GEP。
- **验收**：4 个回归 + data-test + dhrystone（用 LLVM 版编译），结果与 rmcc 一致。

### M3 浮点（1 轮）
- FP 寄存器类与 ABI；fadd/fsub/fmul/fdiv/fsqrt/fmin/fmax/fma/fcvt/fcmp/fmv 的 lowering；
  无 `fld/fsd`（ISA 用 fmv+整数 ld/sd 搬运，编码器/ISel 里如实处理）。
- **验收**：Linpack 用 LLVM 版编译运行，输出与原生 gcc 逐位一致。

### M4 目标文件与链接（1–2 轮）
- ELF object writer + relocation（BRANCH26/BRANCH13/LOAD/STORE 等）；
- 链接：优先接 `ld.lld`（自制 linker script + RM machine），不行先做自研链接器；
- `iss.cjs` 增加「加载 ELF」入口（读 PT_LOAD、入口地址、符号），替换现在的手工汇编路径。
- **验收**：`clang + lld` 产出 RM ELF，ISS 直接加载运行；CoreMark 校验通过。

### M5 生产化（2–3 轮）
- DWARF 调试信息（.debug_info/.line）、.eh_frame（至少 backtrace 可用）。
- -O0/-O1/-O2/-O3 正确性矩阵；别名/volatile/内建函数；异常与 setjmp（可选）。
- 差分测试：同一 C 文件分别用 rmcc 与 LLVM 编译，在 ISS 上比较内存/输出/退出码；随机生成小程序做 fuzz 对比。
- 打包：一键工具链（LLVM+lld+ISS），或发布预编译工具链。

### M6 Linux 用户态（阶段二，依赖 C++ 功能模拟器）
- **先决条件：C++ 功能模拟器**（`RM-Tools/sim/rmsim`，2026-12-03 起替代 JS ISS，~500 Msteps/s）补齐 trap/异常、MMU、特权级、设备模型；
- syscall ABI（编号表、调用约定）、ELF 静态装载、`musl` 移植（startfiles + syscalls）。
- 在 ISS 上跑 `busybox sh` 级别的用户态；再评估内核 port。

---

## 四、风险与对策

| 风险 | 对策 |
|---|---|
| ELF `e_machine` 与现成工具冲突（上次放弃的原因） | 独立 machine 号 + 自写 ELF writer；工具链只用自己的 lld/objcopy；不依赖 GNU binutils |
| TableGen 416 条指令量大、易错 | 由 `isa_table.json` 自动生成 + llvm-mc 与 416 条测试向量逐条比对 |
| 无 RM 硬件，只能模拟 | ISS 作为参考平台；性能暂用 ISS 步数；后续可选做 QEMU 后端 |
| 与 rmcc 行为差异 | rmcc 保留为 golden reference，双编译差分测试 |
| 栈式 vs 寄存器分配差异导致测试值不同 | 对比基准只比「可观测结果」（输出/内存/退出码/CRC），不比指令序列 |
| LLVM 23 实验特性变化 | 固定 LLVM commit；target 目录按官方 target 模板写 |

---

## 五、与现有交付物的关系

- `rmcc.mjs` **不删除**：作为 LLVM 后端未完成期间的可用实现 + 差分 oracle。
- `asm.mjs` / `iss.cjs`：继续作为验证平台；新增 ELF 加载；汇编器在 llvm-mc 就绪后降级为测试工具。
- `RM-Test-Vectors.csv`：直接变成 LLVM MC 的 lit 测试数据。
- 三个基准（dhrystone/coremark/linpack）在 LLVM 后端上重跑一遍作为 M4/M5 验收。

---

## 六、恢复工作后的第一步（当前按用户指令暂停大活）

1. 把 `llvm-target/RM-mc`（新骨架，不是旧的 `llvm-target/RM/`）注册为 LLVM 实验 target，重新配置 `LLVM_EXPERIMENTAL_TARGETS_TO_BUILD=RM` 并编译。
2. 补齐 `RMInstrInfo.td` 里 46 条复杂格式（slli/bitmanip 立即数、AMO/CAS、CSR、fmv 等）。
3. 打通 `llvm-mc -triple=rm64 --show-encoding`，先 10 条再扩到 416 条与 `RM-Test-Vectors.csv` 逐条比对。
4. 把 WSL 源码中未提交的 `Triple.h`/`Triple.cpp`/`TargetDataLayout.cpp` 补丁整理成可复现 patch（当前是探索态，别直接当交付）。
