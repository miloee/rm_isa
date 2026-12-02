# RM 指令集任务史（「设计可跑 Linux 的自制指令集」）

> 整理时间：2026-12-02 12:08（12:08 校正一次）　整理者：lead（本会话）
> 用途：把这项任务从 2026-11-27 开始以来的全部可考记录汇总到一处，明确「哪些还在、哪些丢了、现在做到哪」。
> 结论先说：**设计会话的 116 轮用户消息完整找回，模型回复只剩索引缓存里的 ~110 字摘要**；
> 设计成果（手册/编码表/向量/汇编器/模拟器/编译器）都在仓库里；编译器实现期的会话正文未在 DSH 存储中找到。
> 三个基准（dhrystone / CoreMark / Linpack）已于 2026-12-02 11:10 前全部跑通并校验；用户随后要求转完整 LLVM 后端。

---

## 一、任务原始需求（2026-11-27 21:08，第 1 轮原文）

> 我想自己做一套可以跑Linux的指令集，自己做编译器和指令。我想先从标量指令集设计出发去设计，想支持64个标量寄存器。最多2src的操作数一个dst。这套指令集需要多一些条件执行的指令使得其不会block流水线。至于各种类型的指令种类，我需要看看你列的列表和arm/x86/riscv共同对比后再做。做完这些后我还要设置特权级和MMU相关的标准。不过我们可以先从第一件事开始

后续第 91 轮的边界纠正（很重要，决定了任务范围）：

> 向量没让你做，特权级也别做，这两个我不是这么考虑的，没有lmul的

第 92 轮：

> 记住一定要遵循我的指令

第 112 轮定名：

> 这个指令集别叫XJ了，叫RM指令集吧，RISCV的MILO（我人名的版本）

---

## 二、时间线（可考部分）

| 时间 | 事件 | 证据 |
|---|---|---|
| 2026-11-27 21:08 | 设计会话开始：`session-2c549e38-1ec6-44b7-b44a-013a1908850a`「设计可跑Linux的自制指令集」，共 **115 轮 / 614 步 / 111 万输出 token** | 会话索引（见「证据地图」） |
| 11-27 ~ 12-01 | 指令集设计讨论与文档成型：前端取向、条件执行机制、编码空间、指令模板、ABI、浮点格式、均衡性、与 x86/ARM/RISC-V/LoongArch/MIPS/POWER 对比 | 116 轮消息表（附录文件）；`RM-ISA-Manual.adoc`、`RM-Encoding-Table.adoc` |
| 12-01 | 越界产物撤回：向量卷/特权卷/MMU 原型/向量模拟器移到 `_t/out-of-scope/`（XJ64 时代的文件仍在） | `_t/out-of-scope/{XJ64-Vector-Manual.adoc,XJ64-Privilege-Manual.adoc,vect.cjs,mmu.cjs,XJ64-ISA-Manual.html}` |
| 12-01 | LLVM 官方 target 尝试（`llvm-target/RM/` 一整套 TD/C++ 后端）放弃，改走「clang 前端 + 自研后端」 | `llvm-target/RM/` 目录保留 |
| 12-01 | RM 编译器落地：clang（RISC-V 前端）→ LLVM IR → `RM-Compiler/rmcc.mjs` → RM 汇编 → `RM-Tools/iss.cjs`；条件执行 pass；汇编器/模拟器 10 项回归 | `memory/2026-12-01.md`「RM 编译器（目标轮次 1）」 |
| 12-02 上午 | dhrystone 2.0 首次跑通：**461,460 步正常停机**，Int_1_Loc=5 / Int_2_Loc=13 / Int_3_Loc=7 等全部正确；修掉两个栈帧 bug（ra 槽被覆盖、alloca 偏移 0 兜底）。11:10 用最终版 rmcc 复跑为 **528,296 步**，校验值仍全对 | `MEMORY.md`、`README.md`、`RM-Compiler/tools/run-dhrystone.mjs` |
| 12-02 09:38:49 | 首次 git 提交 `03277fe`「RM: 64-bit instruction set, compiler backend, assembler/simulator and docs」 | `git log` |
| 12-02 09:50 ~ 11:10 | 本会话（`session-ab13198b-a2f8-4c1a-8501-8571c21ec580`「RM指令集」）：修编译器跑通 CoreMark / Linpack（见第六节） | 本会话 |
| 12-02 11:10 ~ 11:25 | 按用户新指令开始完整 LLVM 后端探索：WSL LLVM 23 建 `build-rm` 基线；给 `Triple.h`/`Triple.cpp`/`TargetDataLayout.cpp` 打 RM 架构补丁（已编译通过）；生成 `llvm-target/RM-mc/` TableGen 骨架（370 条指令定义、46 条待补）；**RM target 尚未注册进 build-rm，llvm-mc 仍是 RISCV-only 基线** | `_tools/verify-llvm-state.sh`、`llvm-target/RM-mc/` |
| 12-02 12:06 | 用户要求：先别干大活，把文档整理正确 | 本会话 |

> 注：12-01 22:58 有一条误删 `C:\Users\Administrator` 的事故记录（`memory/2026-12-02.md`），
> 它删掉了 `~/.dsh/sessions` 里的全部会话正文。本任务的历史断档就来自这里。

---

## 三、设计会话的 8 个阶段（116 轮归纳）

完整逐轮消息表见附录：[`docs/RM-设计会话-116轮.md`](RM-设计会话-116轮.md)。

| 阶段 | 轮次 | 主题 | 落定结论 |
|---|---|---|---|
| A 起点与选型 | 1–8 | 三家怎么做条件执行；标量独立设计；补看龙芯/ POWER / 老 MIPS；小端 | 64 位、32 位定长、64 GPR、最多 2src+1dst |
| B 无 flag 条件执行 | 9–17 | NZCV 的代价；不要隐式标志；进位怎么算；两个 GPR 输出 vs 两条指令 | 条件 = 通用寄存器（低位 16 个），无标志；进位用「和 < 任一加数」或高半输出 |
| C ARM/APX/zicond 对比 | 18–28 | CSEL 的三源问题；ARM cond 码是 op 的一部分；x86 APX/CCMP；RISC-V zicond | 条件选择用 GPR 条件 + csel/cmov，不引入标志与专用谓词寄存器 |
| D 编码空间与模板 | 29–45 | x0 当条件/写 x0；16 个条件寄存器；编码空间够不够；major 6 位；标量/向量用最低 2 位区分；1 位够不够 | 32 位标量/64 位向量共用一个取指宽度；major 用 7 位；逃逸区留给向量 |
| E 指令分类与浮点 | 46–63 | 模板分类；分支立即数；浮点并入 R/I 区；fp8（e4m3/e5m3/ue5m3）+ fp16/bf16；比较/转换指令 | 9 种格式；浮点 7 种格式；条件分支含浮点比较 |
| F ABI 与成对访存 | 64–69 | 压栈性能；成对 load/store；连续 2 寄存器（偶数 rd）；ARM 双 rd 做法 | `ldp/stp`，rd 偶数，imm13×8 |
| G 逐条核对与纠偏 | 70–92 | 把讨论逐条列出来与 ARM/MIPS/x86/RISC-V 对照；ldx 删除；FMA 无 rs3；弱内存序；stp.pre/post 去掉；编码均衡；语义简单；**向量/特权级不做** | 编码表收敛；越界产物撤回；形成 3.3 节分区与空间预算 |
| H 对比、增补与定名 | 93–112 | memcpy/strlen 类代码对比；编码占比；条件执行 vs 跳转；加 inc/inv/neg/cmp；常数/布尔算术/专用返回；ccmp/csinc 评估；跳转全集；与 RVG/Zbb/Zicond 比数量；总结特点；改名 RM | 指令数 416；空闲编码 29.7%；改名 RM（RISC-V MILO） |

> 第 79、82–90、113–116 轮是空消息/图片附件，索引里没有文本。

---

## 四、设计定案（从文档反查，作为「会话结论」的权威版本）

| 决策 | 取值 |
|---|---|
| 指令宽度 | 32 位定长（向量/矩阵预留 64 位逃逸区 0x78–0x7F，2^60 编码，不定义字段） |
| 通用寄存器 | 64 个（r0–r63），无硬连线零寄存器 |
| 条件机制 | 条件 = GPR 最低位（r0–r15 即 c0–c15），无标志寄存器；`csel/cmov/cseli` 16 个条件寄存器 |
| 原子 | AMO 9 种 + CAS，带 aq/rl |
| 成对访存 | `ldp/stp`，rd 偶数，imm13×8 |
| 浮点 | 7 种格式（fp8×3 含 e4m3/e5m3/ue5m3、fp16、bf16、f32、f64）；FMA 两地址无 rs3 |
| 编码账目 | R 区 46（用 26）、I 区 42（用 37）、固定区 32（用 27）、逃逸区 8（0），合计 128 主操作码、用 90、空闲 38（29.7%） |
| 指令数 | 编码表 **416 条**，测试向量 416 条（`RM-Test-Vectors.csv` 417 行含表头） |
| 范围外 | 向量/矩阵（只留编码空间）、特权级与 MMU（阶段二）、LLVM 官方 target（已放弃） |

文档规模：`RM-ISA-Manual.adoc` 1549 行（标量卷）、`RM-Encoding-Table.adoc` 416 条指令、`RM-README.adoc` 项目总览。

---

## 五、编译器 / 模拟器实现史

### 5.1 架构（定案）

```
C 源码
  -> clang（WSL: /home/milo/rvv-alt/llvm-project/build/bin/clang，LLVM 23）生成 LLVM IR
  -> RM-Compiler/rmcc.mjs：IR 解析 / 条件执行 pass / 指令选择（栈式） / 帧分配 / 汇编
  -> RM 汇编
  -> RM-Tools/iss.cjs（自带汇编器 + 模拟器）执行与校验
```

- 汇编器：`RM-Tools/asm.mjs`（段/符号/伪指令/数据镜像）+ `isa_table.json`（416 条指令编码库）
- 模拟器：`RM-Tools/iss.cjs`（64 位、1MB 内存、64 GPR + 64 f 寄存器、AMO/CAS、浮点、CSR/ecall）
- 前端只借 clang 产出 IR，**RM 的编码、汇编、执行、结果全部由自研工具完成**（另见第六节「用的是自己的编译器和模型」）。

### 5.2 已修的关键 bug（前 3 轮，见 `MEMORY.md`）

1. IR 调用指令尾部属性 `#7` 未剥离 → 调用被静默丢弃
2. 跨行 `switch` 解析丢终结指令 → 死循环
3. 栈帧槽位用负偏移 → 局部数组被 malloc 覆盖；改帧内正偏移
4. `la/li` 大立即数 hi/lo 拆分未舍入 → 地址差 0x1000
5. 模拟器 `slli/srli/srai` 把 rs2 当寄存器读（应为移位量）
6. 汇编器 `lu12i` 操作数语义错
7. 模拟器 `ecall` 不是无条件停机
8. i32 归一化误用 32 位 W 形式（应用 64 位寄存器移位）
9. 常量表达式 GEP（`load i32, ptr getelementptr(...)`）未展开
10. 未定义符号应报错
11. **Round 3 栈帧二连**：ra 槽被最后一个值槽覆盖（frame 公式改为 `ceil((off+16)/16)*16`）；alloca 的 `|| -8` 兜底在偏移 0 时误判（改为 `has()`）

### 5.3 本会话（2026-12-02 09:50 之后）为 benchmarks 做的扩展

| 改动 | 原因 |
|---|---|
| FP 代码生成（`fp1/fp2/fpcmp`：fadd/fsub/fmul/fdiv/fneg/feq/flt/fle/fne、sitofp/uitofp/fptosi/fptoui/fpext/fptrunc、fsqrt、llvm.fma/fabs） | 原后端把浮点结果置 0；Linpack 与 printf `%f` 需要 |
| 64 位立即数 `loadImm64`（lu12i/addi 之外用 movz/movk 按 16 位拼） | 双精度字面量的位模式超出 32 位 |
| 间接调用（`jirl` + 函数指针），汇编器补 `jirl` 立即偏移语义 | CoreMark 的 `cmp` 回调 |
| `llvm.assume` 忽略、`freeze` 当拷贝、volatile load/store 解析 | CoreMark IR 形态 |
| 全局初始化器支持（`[N x ptr]`、`[N x i16/i32]`、`zeroinitializer`） | CoreMark 的 `switch.table`、CRC 表、`mem_name` |
| 跳过 `external` 全局声明（不再重复发数据、不再产生 `.quad` 空行） | 合并多模块 IR 时 `_out`/`_outlen` 重复 |
| 多模块 IR 合并 `tools/merge-ir.mjs`：private/internal 符号加模块后缀 | 没有 llvm-link；`@.str`/`.str` 同名私有符号会互相覆盖 |
| **switch default 边漏搬 phi**（`emitEdge(bb.label, ins.def)`） | 条件/格式分派读错 spec 的根因 |
| LLVM 字符串转义 `\XX` 正确解析（`\0A`=换行） | 输出串里换行变 NUL |
| sext/zext 按源类型位宽归一化（i8/i16 符号扩展） | 有符号半字节比较 |
| `define` 行解析改为括号配对（`internal fastcc ... captures(...)`） | static 函数体被漏解析 |
| 新增 `lib/rm_printf.c`（定参 printf/ee_printf，支持 %s/%c/%d/%u/%x/%X/%p/%f + 宽度/精度） | RM 后端不支持可变参数 |

### 5.4 回归状态（基准跑通后）

- `node RM-Compiler/tests/run.mjs`：PASS（端到端 + 条件执行 pass）
- `node RM-Compiler/tests/data-test.mjs`：PASS（全局/字符串/结构体/switch/printf）
- `node RM-Tools/tests.cjs`：10/10 PASS（含浮点）
- dhrystone 最终版 528,296 步全对；CoreMark / Linpack 见第六节（这里不再重复中途的 461,460 步）
- 浮点冒烟：`tests/fp.c` → 输出 `A7.000000B / C77D`（3.5×2=7.0、%d 77）

---

## 六、当前进度：三个基准已完成 + 完整 LLVM 转向

### 三个基准（全部跑通，2026-12-02 11:10 前）

| 基准 | 配置 | ISS 步数 | 校验结果 |
|---|---|---|---|
| dhrystone 2.0 | 100 runs | 528,296 | Int_Glob=5、Bool_Glob=1、Arr_2_Glob[8][7]=110、Int_1/2/3_Loc=5/13/7 全对 |
| CoreMark 1.0 | profile 1.2K / 1 iter | 594,986 | seedcrc=0x4eaf；crclist/crcmatrix/crcstate=0x6a79/0x5608/0xe5a4，与官方已知值一致 |
| CoreMark 1.0 | 2K performance / 2 iter | 4,162,564 | 0xe714/0x1fd7/0x8e3a，与官方已知值一致 |
| Linpack (double 24×24) | 1 rep | 220,267 | info=0、norm=1.945618、b[0]=b[1]=b[N]=1.000000，与原生 gcc 逐位一致 |

- 移植文件：`benchmarks/coremark/port_rm/{portme.c,flags.h,core_portme.h}`、`benchmarks/linpack/port_rm/linpack_rm.c`
- 构建/运行：`RM-Compiler/tools/{build-coremark.sh,run-coremark.mjs,build-linpack.sh,run-linpack.mjs}`
- 跑通过程修掉 12 个编译器/工具链 bug（清单见 `MEMORY.md` 的 2026-12-02 段）。

### 完整 LLVM 后端（用户新指令，探索刚开始）

> 用户 11:10 原话：「我要用完整的 LLVM 的，这是个系统工程，我是直接要拿去用的。你做完现在这部分后要完整做的」
> 12:06 补充：「继续整理清楚就行了，先别干大活，把文档先整理正确就行了」

- **已做（探索性质，不是交付）**：
  - WSL LLVM 23 源码 `/home/milo/rvv-alt/llvm-project` 新建独立构建目录 `build-rm`（RISCV-only 基线，llvm-mc 已编译成功）；
  - 给 `Triple.h` / `Triple.cpp` / `TargetDataLayout.cpp` 打了 RM 架构补丁（加 `Triple::rm`，64 位、ELF、小端），`LLVMTargetParser` 编译通过；
  - 在 `llvm-target/RM-mc/` 生成一套干净的 TableGen 骨架：`RM.td` / `RMRegisterInfo.td` / `RMInstrFormats.td` / `RMInstrInfo.td`（从 `RM-Test-Vectors.csv` 自动生成的 370 条指令定义，46 条复杂格式待补）。
- **没做/待做**：RM target 还没注册进 `build-rm`（`LLVM_TARGETS_TO_BUILD=RISCV`），llvm-mc 还不能汇编 RM；AsmParser / Disassembler / CodeGen / ELF / lld 都还没接上。
- 完整计划见 `docs/RM-完整LLVM计划.md`（M0–M6）。用户要求当前只做文档整理，暂停大活。

---

## 七、证据地图（文件在哪）

| 内容 | 位置 |
|---|---|
| ISA 设计会话索引（116 轮 prompt + ~110 字回复摘要） | `C:\Users\Administrator\.dsh\storages\session_projcache\sessions\session-2c549e38-1ec6-44b7-b44a-013a1908850a.json`（record.rows.turnOutline） |
| 116 轮逐条消息表（已导出） | `docs/RM-设计会话-116轮.md` |
| 事故会话完整转录（1894 事件，可解压重放） | `C:\Users\Administrator\.dsh\sessions\--D-dsh_workspace--\session-9b243e8a-…\session.v4.jsonl.zstd` |
| 本会话（benchmarks）转录 | `C:\Users\Administrator\.dsh\sessions\--D-dsh_workspace--\session-ab13198b-…\session.v4.jsonl.zstd` |
| 旧会话历史重建（事故前索引，含插件会话） | `docs/DSH-会话历史-重建.md` |
| 设计文档 | `RM-ISA-Manual.adoc`、`RM-Encoding-Table.adoc`、`RM-Test-Vectors.csv`、`RM-README.adoc` |
| 越界撤回件（XJ64 向量/特权/MMU） | `_t/out-of-scope/` |
| 放弃的旧 LLVM target | `llvm-target/RM/`（Lanai 模板，已放弃） |
| 新 LLVM target 骨架（探索中） | `llvm-target/RM-mc/`（TableGen 骨架，未注册进 build） |
| LLVM 独立构建目录 | WSL `/home/milo/rvv-alt/llvm-project/build-rm`（RISCV-only 基线，llvm-mc 已编译） |
| 编译器/模拟器 | `RM-Compiler/`、`RM-Tools/` |
| 长篇记忆 | `MEMORY.md`、`memory/2026-12-01.md`、`memory/2026-12-02.md` |
| git 提交 | `03277fe`（2026-12-02 09:38:49） |

> 当前工作区有未提交改动：`RM-Compiler/rmcc.mjs`、`RM-Tools/asm.mjs`、`RM-Tools/iss.cjs`、`RM-Compiler/tests/demo.s`，
> 以及新增的 `build-coremark/`、`build-linpack/`、`lib/rm_printf.c`、`tools/build-coremark.sh`、`tools/run-coremark.mjs`、
> `tools/build-linpack.sh`、`tools/run-linpack.mjs`、`tools/merge-ir.mjs`，以及新目录 `llvm-target/RM-mc/`（见 `git status`）。

---

## 八、历史里丢了什么、还缺什么

1. **设计会话的模型回复正文**：只剩 ~110 字摘要。原始 jsonl 位于被删的 `~/.dsh/sessions`，C 盘 NVMe + TRIM，无法恢复。
2. **编译器 Round 1–3 的会话转录**：DSH 现有存储里没有对应 session（`9b243e8a` 是事故恢复会话，`ab13198b` 是本会话）。
   这轮工作的过程只留有 `MEMORY.md` 的摘要、git 提交与产物文件；如果以后要复盘细节，以 `MEMORY.md` + 代码为准。
3. **LLVM 官方 target 时期的讨论/失败细节**：只有 `llvm-target/RM/` 目录和记忆里一句「Lanai 改名在 ELF 常量等处大量冲突」。
4. **完整 LLVM 后端尚未实现**：新骨架 `llvm-target/RM-mc/` 和 WSL 里未提交的 Triple 补丁都只是探索；按用户 12:06 指令暂停，M0–M6 未执行。

---

## 九、下一步（按用户 12:06 指令：先整理文档，不动大活）

1. 文档已校正：本文件第六、七、九节与 `README.md`、`docs/RM-完整LLVM计划.md` 已对齐到真实状态。
2. 用户说「先别干大活」后，再开工时按 `docs/RM-完整LLVM计划.md` 的 M0/M1 走：
   先把 `llvm-target/RM-mc` 注册为实验 target（`LLVM_EXPERIMENTAL_TARGETS_TO_BUILD=RM`），
   再用 `llvm-mc -triple=rm64 --show-encoding` 跑 416 条测试向量。
3. 注意：WSL LLVM 源码里的 `Triple.h` / `Triple.cpp` / `TargetDataLayout.cpp` 已有未提交补丁；
   `llvm-target/RM/` 是旧的废弃骨架，`llvm-target/RM-mc/` 才是新实验骨架，别混用。
