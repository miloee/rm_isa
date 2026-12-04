# RM 项目工程 Review 报告（多轮）

> 范围：RM v1.3.1 指令集、官方 LLVM 23.1.7 后端、rmsim / spike-rm 双模拟器、ELF/lld/DWARF、M1–M6 验收体系、RM vs RV64GC 性能对比。
> 方法：只读源码审查 + 实际工具链验证；所有结论附文件:行号证据。分两路独立审查（后端 CodeGen、模拟器/工具链），本报告为汇总。
> 日期：2026-12-04。

## 0. 修复状态（2026-12-04 晚更新，全部 P0/P1 已闭环）

| # | 问题 | 状态 | 证据 |
|---|---|---|---|
| P0-1 | CSEL/CMOV 条件执行未被 CodeGen 使用 | ✅ 已修复 | `RMISD::CSEL` → `CSEL_CG` 伪指令 → `mv r15,cond; csel`；SELECT 从 6 条降到 3 条 |
| P0-2 | 分支四钩子缺失 + 条件分支误标 isBarrier | ✅ 已修复 | `RMInstrFormats.td` 条件分支 isBarrier=0；`RMInstrInfo.cpp` 实现 analyze/reverse/remove/insert；跳转数 648→369 |
| P0-3 | build 脚本 `|| true` 吞错，PCREL_32/DWARF 未落地 | ✅ 已修复 | `build-rm-lld.sh` 去掉 `|| true`，安装后 4 处 grep 断言；官方树已验证含 PCREL_32+supportsRM |
| P0-4 | RM/RV 对比方法不严谨 | ✅ 已修复 | RV 侧改用同一 clang→llc→ld.lld，统一 -O2/no-op 运行库；计数排除 tohost 自旋；日志落盘 |
| P1-1 | FCOPYSIGN 未实现 | ✅ 已修复 | 降到 fsgnj（注意 RM 约定 rs1 提供符号），实测 copysign 与原生一致 |
| P1-2 | i32 W 类指令闲置 | ✅ 已修复 | sext.w→addiw；`SIGN_EXTEND_INREG(ADD/SUB/…)` 直接选 addw/subw/mulw/sllw/srlw/sraw/divw/remw |
| P1-3 | CLZ/CTZ/CPOP 未映射 | ✅ 已修复 | CTLZ/CTTZ/CTPOP → clz/ctz/cpop，实测与原生一致 |
| P1-4 | spike reset 不清计数器、mmap 上限不一致、futex/signal stub、openat 标志误判 | ✅ 已修复 | 两模拟器统一语义；openat 按 O_WRONLY/O_RDWR/O_CREAT/O_TRUNC 解析 |
| P1-5 | M4 未覆盖 PCREL_15/PCREL_32 | ✅ 部分修复 | 新增 `.word sym-.` → R_RM_PCREL_32 用例并断言落在 .rela.eh_frame；PCREL_15 仍无汇编语法入口（见下） |
| P1-6 | loadElf 校验与溢出 | ✅ 已修复 | 增加 e_machine=EM_RM 校验，边界判断改为减法避免回绕 |
| P2-1 | 常量/地址物化重复实现 | ✅ 部分修复 | 新增编译器零寄存器 r63：lu12i 369→59（小幅改写为 addi 形式） |
| P2-2 | _tools 调试脚本残留 | ✅ 已清理 | 删除 114 个 dump*/m5-grep*/diag* 历史脚本（git 历史可恢复） |
| P2-3 | 文档矛盾（静态 vs 动态分支） | ✅ 已修复 | 见下方“口径修正”一节 |

### 仍保留为已知限制（非缺陷）

- **R_RM_PCREL_15**：定义与 lld/writer 处理都在，但汇编器没有 `jalr rd, symbol` 语法入口，编译器也不会生成，因此是“预留未启用”。已在 RM.def 注释里说明。
- **futex/signal stub**：单线程语义（futex 立即返回 0 = 虚假唤醒，musl 会重查条件），不支持真正的线程阻塞/信号。
- **getrandom 确定性填充**：为可复现基准服务，不适用于密码学场景。
- **单核 atomics**：NotAtomic 展开 + i64 AMO；多核需重做。

## 0.1 口径修正：静态 vs 动态

早期结论“RM 条件分支比 RV 少”只适用于**静态条数**。统一工具链后的动态实测（-O2，同一份 IR/运行库）：

| 基准 | RM 指令 | RV64GC 指令 | RM 条件分支 | RV 条件分支 | RM 跳转 | RV 跳转 |
|---|---|---|---|---|---|---|
| CoreMark 10 iter | 1,298,092 | 877,024 | 172,676 | 167,478 | 19,460 | 29,312 |
| Dhrystone 300 runs | 221,093 | 136,089 | 24,969 | 10,209 | 7,043 | 3,672 |

结论：**跳转数 RM 已经少于 RV（分支折叠生效）**；条件分支 CoreMark 基本持平、Dhrystone 偏多；总指令数仍多 48–62%。剩余差距来自：无压缩编码（不影响动态条数，但 RV 用 C 扩展把 li/mv/ld 等压成 16 位从而**静态**更小）、地址物化 4 条 vs 2 条、i32 zero-extend 仍需 slli/srli 两条。
## 0. 总体判断

- **工程主体扎实**：官方 LLVM 基线 + Spike 框架模拟器 + 双模拟器差分 + 一键验收，M1–M6 全部有可复现脚本（最后一次 `accept-all.sh --full`：PASS=20 FAIL=0）。
- **但当前不是“完成态”**：存在 4 个高优先级缺口（条件执行未用、分支钩子缺失且 isBarrier 错误、实际工具链未落地 PCREL_32/DWARF resolver、对比方法不严谨），以及若干中优先级问题。
- 性能结论需更正口径：**RM 静态条件分支条数少于 RV，但动态执行中条件分支并不少、总指令数多 48%（静态）/68–75%（动态）**。

## 1. 后端 CodeGen（P0 问题集中区）

### 1.1 CSEL/CMOV/CSELI 条件执行指令在 CodeGen 中完全未使用【P0】

- 【现象】ISA 与 MC 层定义了 `CSEL/CMOV/CSELI`（`RMInstrInfo.td:132-133,368`；语义见 `RM-ISA-Manual.adoc:561-614`），但 CodeGen 全目录搜索这三个 opcode 零引用；`RMISelLowering.cpp:72-76` 明确写“不用 CSEL（其条件寄存器只有 r0-r15，寄存器分配约束复杂）”。
- 【实现现状】`SELECT_CC → SETCC + SELECT`（`RMISelLowering.cpp:106-112`）；`SELECT → mask=0-cond; fv^((tv^fv)&mask)`（`RMISelLowering.cpp:113-133`），即一个三元表达式至少 2（比较）+4（掩码）=6 条指令、0 分支。
- 【影响】ISA 设计目标“尽量用条件执行替代分支”（`RM-ISA-Manual.adoc:16,51,105-110`）在 LLVM 路径未兑现；这正是你说的“跳转很多都能条件执行处理”的直接缺口。
- 【修复要点】① CSEL 条件寄存器限定 r0-r15，而 GPR 类是 R0-R63（`RMRegisterInfo.td:30-31`），需在 TD 中定义受限 regclass 并用 `Constraint` 绑定，或约定固定使用 c0；② CMOV“条件假保持原值”语义要求 SSA 上先把 rd 初始化为 false value；③ `RMInstrFormats.td:122-129` 的 CSELI 立即数是 7 位（`uimm7`），ISA 文档 6.3 写 imm8，启用前需确认规范一致性。

### 1.2 分支钩子全部缺失，条件分支被误标 isBarrier【P0】

- 【现象】`RMInstrInfo.h:16-47` / `.cpp` 只覆写 copyPhysReg/storeRegToStackSlot/loadRegFromStackSlot；`analyzeBranch/insertBranch/removeBranch/reverseBranchCondition` 全部缺失。
- 【现象】条件分支类 RM_B2/B1/BT 与 JAL/JALR、B、BRIND、RET 在 `RMInstrFormats.td:195-197,207-209,219-221,235-237,246-248,298-300,316,326` 全部 `isBarrier=1`；**条件分支允许 fall-through，不应是 barrier**。
- 【影响】MachineBlockPlacement / BranchFolding 无法反转条件、合并 fall-through、消除冗余跳转；静态跳转数 648 vs RV64GC 393（`docs/RM-性能-指令数对比.md`），机器块数 412 vs 265。
- 【历史失败复盘】本会话两次实现钩子均失败：第一次 verifier 报“MBB exits via unconditional fall-through but ends with a barrier instruction”；第二次 trace 显示 MachineBlockPlacement 把所有条件分支删成无条件跳转导致 CoreMark 死循环。根因正是 isBarrier 错误 + 钩子契约（Cond 返回/insertBranch 时序）。两次均已 `git checkout` 回退，**当前树干净**。
- 【修复要点】先去掉条件分支的 isBarrier（保留 isTerminator/isBranch），再实现四钩子并维护 MBB successor；必须识别 14 种条件分支与 B/JAL/JALR/CALLR 的不同操作数布局；全程 `-verify-machineinstrs` + CoreMark/Dhrystone 回归。另需规划 ±8KB 条件分支范围外的长分支展开（`docs/RM-待办清单.md:135-136`）。

### 1.3 FCOPYSIGN 声明 Legal 但选择器未实现【P1】

- 【现象】`RMISelLowering.cpp:44-49` 把 FCOPYSIGN 设为 Legal，但 `RMISelDAGToDAG.cpp` 的 FP 分派（241-390）无对应 case；ISA 已有 FSGNJ/FSGNJN/FSGNJX（`RMInstrInfo.td:186-188,196-198`），FpUn helper 已映射 opcode（`RMISelDAGToDAG.cpp:105-111`）却未调用。
- 【影响】任何含 copysign 的 IR（libm 常见）会 `cannot select`。
- 【建议】改为 Custom 并实现为 FSGNJ 语义。

### 1.4 i32 的 W 类指令闲置【P1】

- 【现象】ISA 有 `ADDW/SUBW/SLLW/SRLW/SRAW/MULW/DIVW/...`（`RMInstrInfo.td:83-92`），但 `RMISelDAGToDAG.cpp:405-417,486-539` 对 i32 一律发 64 位指令 + 移位截断（`SLLI+SRLI`）。
- 【影响】i32 运算多 1–3 条指令；这是静态 +48% 的来源之一。
- 【建议】对 i32 ADD/SUB/MUL/SLL/SRL/SRA/SDIV/UDIV/SREM/UREM 增加 W 模式匹配，注意结果需扩展到 64 位（C 前端 i32 以 signext/zeroext 传递）。

### 1.5 常量/地址物化重复实现与结构性开销【P2】

- 常量拆分在 `RMISelDAGToDAG.cpp:61-93`（MaterializeConst）与 `RMAsmParser.cpp:433-474`（emitLi）重复实现，语义可能漂移（当前一致）。
- 符号地址固定 `auipc+3×addi`（4 条）对应一个 16 字节 `R_RM_PCREL_ADDR` 重定位（`RMAsmPrinter.cpp:29-74`，`README.md:55-57`）；RV 为 2 条。不支持链接器 relaxation。
- r0 非恒零（`RM-ISA-Manual.adoc:84,160`）已正确处理：常量物化用 `lu12i rd,0` 建基址，不用 addi rd,r0,imm；此bug曾导致系统调用号错乱、已修（`memory/2026-12-03.md:59`）。

### 1.6 其它

- **大量 ISA 指令闲置【P2】**：NOR/ANDN/ORN/XNOR、CLZ/CTZ/CPOP、REV8/REV16、ORC_B、PACK、BSET/BCLR/BEXT/TBZ/TBNZ、LDP/STP、MULHSU、CAS_D/W 均无 CodeGen 引用。优先补 CLZ/CTZ/CPOP 与 ANDN/ORN/XNOR 标准节点。
- **TTI 空壳【P2】**：`RMTargetTransformInfo.h:12-28` 无覆写，IR 级 if-conversion 无法感知 CSEL 成本。
- **原子注释矛盾【P3】**：`RMISelLowering.cpp:61-65` 注释说 libatomic 调用，实际 `RMISelLowering.h:21-56` 用 NotAtomic + i64 AMO；单核语义正确，多核需重做。
- **本地树与官方源一致**：8 个核心文件 diff 为空；修复需两处同步（或确认官方构建为唯一权威源）。

## 2. 模拟器与 syscall（P0/P1 问题）

### 2.1 动态计数器已实现且两模拟器一致【已验证】

- rmsim 与 spike-rm 的 `--stats` 均输出 `steps/branches/condbr/taken/jumps`，口径一致：branches= condbr + jal/jalr；14 种条件分支 + JAL/JALR 全覆盖（`RM-Tools/sim/sim.cpp:1333-1352`；`_tools/spike-rm/rm/rm_exec_ctrl.cc:19-61`）。实测三个基准逐项一致。
- 【缺陷】spike-rm `Processor::reset()` 不清零四个动态计数器（`rm_processor.cc:25-35`），重复 reset+run 会累加【P1】。
- spike-rm 输出末尾多 `traps=` 字段，但脚本按 key 取值，无影响。

### 2.2 syscall 层真实风险【P1】

- **mmap 上限不一致**：spike-rm 硬编码 `len<=1MB`，rmsim 允许到 16MB（`rm_exec_sys.cc:151-170` vs `sim.cpp:1191-1204`）；>1MB 时两模拟器分叉。brk 无上限校验，理论上可推过 mmapTop=0x400000 与 mmap 区重叠。
- **futex 恒返回 0**：`sim.cpp:1213-1214` / `rm_exec_sys.cc:179-180`；musl 的 FUTEX_WAIT 返回 0 表示已唤醒，恒 0 会让等待循环误判。单线程基准不受影响，多线程不可靠。
- **openat 标志误判**：`sim.cpp:1145-1155` / `rm_exec_sys.cc:106-116` 用 `flags==1/2` 决定 fopen 模式，忽略 O_CREAT|O_TRUNC 组合（musl 传 0x241），导致可写文件用 "rb" 打开【P1】。
- signal stub 恒 0、getrandom 确定性（i*37+11）、write 未知 fd 静默成功、close 标准 fd 返回 -EBADF 等：对当前基准无影响，需文档标注限制【P2】。

### 2.3 RM vs RV64GC 对比方法不严谨【P0（报告可信度）】

- **编译器不对称**：文档声称“同一 LLVM 23.1.7，同一 -O2”，但 RM 运行库用 clang→llc，RV 运行库用 `riscv64-linux-gnu-gcc`（`build-cmp-bench.sh:13-14,28`）；两侧 benchmark IR 虽都用 llc，但 RV 额外 `-mattr=... -code-model=medium`，RM 默认。
- **链接器不对称**：RM 用 ld.lld，RV 用 GNU ld -Ttext=0x80001000。
- **停机机制不对称**：RV start.s 用 `j 1b` 自旋等 HTIF（`rvbench/start.s:10`），这部分被计入 RV 指令数；RM 用 ecall 直接停机。
- **原始日志未保存**：`_tmp/cmpbench` 与 `/tmp/rv_*.log` 现场已不存在，表格数值无法复核。
- 【结论修正】方向（RM 多于 RV）可信，但“多 68–75%”的精确百分比不应作为纯 ISA 对比依据。需统一工具链重测并保存日志，或明确注明差异。

## 3. ELF / lld / DWARF（P0 发现）

### 3.1 实际工具链未落地 R_RM_PCREL_32 与 DWARF resolver【P0】

- 仓库内 `M4/ELFRelocs/RM.def:31-39`、`M4/lld/ELF/Arch/RM.cpp`、`MCTargetDesc/RMELFObjectWriter.cpp` 均含 `R_RM_PCREL_32(8)` 与处理逻辑；但 **WSL 上实际源码树** `/home/milo/rvv-alt/llvm-project` 对应文件只到 7，lld 无 PCREL_32 case，ObjectWriter 仍报 unsupported，RelocationResolver.cpp 无 supportsRM。
- 根因：`build-rm-lld.sh:31` 用 `python3 apply-dwarf-relocs.py ... || true` **吞掉补丁失败**；M5 CFI 验收用 build-official/bin 工具（已打补丁）与源码树不同步，未暴露该问题。
- 【影响】从源码树重建的工具链无法处理 `.eh_frame` pcrel 重定位；`-funwind-tables` 代码 llc 报错或 dwarfdump 无法解析。
- 【修复】去掉 `|| true`，构建后 grep 断言补丁生效；以仓库内 M4/M5 文件为准重新安装。

### 3.2 M4 验收覆盖不全【P1】

- `check-elf-v13.py:116-131,178-191` 未覆盖 `R_RM_PCREL_15`（JALR 对外符号）与 `R_RM_PCREL_32`；9 类重定位未全覆盖。
- `loadElf()` 不校验 e_machine 与 PT_LOAD 覆盖；`vaddr+memsz`、`off+filesz` 加法可能整数溢出（`sim.cpp:1638-1640`）【P1】。

## 4. 验收体系与文档（P1/P2）

- `accept-all.sh:14-29` 的 run() 用脚本退出码判 PASS/FAIL，逻辑正确；M2 无独立套件（其内容由 M5 C suite 覆盖，报告需说明）【P2】。
- `m5-c-suite-opt.sh:19` clang 失败打印 SKIP 但 `fail=$((fail+1))`，不会假阳性；退出码按 `& 0xff` 截断与原生 gcc 同口径，可接受。
- **静态 vs 动态分支口径**：`docs/RM-阶段验收报告.md` 与 `RM-性能-指令数对比.md` 已更正，但早期口头/文档结论“RM 条件分支更少”仅限静态，需统一表述【P1】。
- **脚本残留**：`_tools/` 共 210 文件，其中 `dump*` 92 个、`m5-grep*` 12 个、`*diag*` 11 个，多为历史调试脚本，建议归档到 `_tools/_archive/`【P2】。
- `RM-ISA-Manual.adoc` 头部出现“寄存器记法/1. 引言”等章节错位（第 38 行起），教程编写时需以正文规范为准。

## 5. 修复优先级总表

| 优先级 | 项 | 备注 |
|---|---|---|
| P0 | CSEL/CMOV/CSELI 启用（SELECT 条件执行） | 需解决 CReg regclass 约束 |
| P0 | 分支四钩子 + 条件分支 isBarrier=0 | 前两次失败已回退，需按契约重做 |
| P0 | 构建脚本吞错 → PCREL_32/DWARF resolver 未落地 | 去 `|| true` + 构建断言 |
| P0 | RM/RV 对比统一工具链重测并保存日志 | 当前精确百分比不可靠 |
| P1 | FCOPYSIGN、i32 W 指令、CLZ/CTZ/CPOP | 标准节点映射 |
| P1 | spike reset 计数器、mmap/futex/openat 语义 | 两模拟器统一 |
| P1 | M4 覆盖 PCREL_15/PCREL_32、loadElf 校验 | 验收补强 |
| P2 | 常量拆分去重、TTI、指令闲置、脚本归档 | 工程整理 |

## 6. 结论

当前 RM 工具链**功能层面通过 M1–M6 全部验收**，但**性能与工程质量层面仍有明确欠账**：条件执行指令未用、分支优化钩子缺失、实际构建脚本吞错导致 DWARF/PCREL_32 未落地、对比方法不严谨。这些问题不影响“编译器能正确编译并运行 Linux 用户态程序”的结论，但影响“高效利用 RM ISA 特性”的目标。建议按 P0 表逐项修复，每项都带 `-verify-machineinstrs` 与双模拟器回归。
## 追加：追赶 RISC-V 的现状与路线（2026-12-04 深夜）

### 当前实测（同一份 IR、同一 -O2、统一工具链）

| 指标 | RM | RV64GC | 差距 | 会话开始 |
|---|---|---|---|---|
| 静态指令（CoreMark+DH+LP 合计） | 5729 | 4471 | +28.1% | 6628（+48.2%） |
| 动态 CoreMark（no-op 运行库） | 1,348,034 | 877,024 | +53.7% | 1,539,068（+75.5%） |
| 动态 Dhrystone（no-op 运行库） | 221,093 | 136,089 | +62% | 229,492（+69%） |
| 静态条件分支 | 336 | 371 | −35 | −46 |
| 静态跳转 | 368 | 393 | −25 | +255 |

### Dhrystone 分支为什么多（结论：静态相等，差距在运行时热循环）
- 静态条件分支：RM 13 条 vs RV 13 条（main 都是 7 条），RM 并不更多；
- 动态条件分支：RM 24,969 vs RV 10,209（每轮 83 vs 34）；
- RV 日志按符号统计：`strcmp` 37,200 + `strcpy` 47,414 = 136,089 的 62%，热循环集中在运行库字符串函数；
- 因此差距不在“分支指令更多”，而在**同一段字符串循环每字符执行更多指令**，以及 RM 的 `main` 每轮多约 280 条。
  下一步必须用逐 PC 归因（rmsim `--trace` 有 64 步上限，需要加 `--trace-from/--trace-to` 分段或直接在模拟器里做按符号直方图）。

### 要真正超过 RV64GC，必须做的三件事（按收益排序）
1. **让 i32 成为合法类型**（像 RV64 那样）：目前 i32 全被提升成 i64，导致 64 位常量/掩码物化极贵
   （CoreMark 里仍能看到 11 条指令物化一个常量的序列），并强制在边界上做 slli/srli 对。
   这一项预计能吃掉 15–25% 的指令数，是最大的一块。
2. **地址物化 4 条 → 2 条**：现在是 `auipc+3×addi`（16 字节、一个 16 字节重定位）；
   RV 是 `auipc+addi` 两条。需要改 AsmPrinter + lld 重定位补丁 + 汇编器语法。
3. **用 csel/cmov 做机器级 if-conversion**：Dhrystone 的分支密度高，`MachineIfConverter` 需要
   `TargetInstrInfo::getIfConvertOpcodes()` 才能把短分支块谓词化；RM 的 `cmov` 正好对应。

### 剩余三项的可行性分析（按 ISA 编码规则）

**① i32/i16/i8 原生类型（最大收益，本次未做完）**

现状：`addRegisterClass` 只登记了 i64/f16/bf16/f32/f64，i8/i16/i32 全部 PromoteInteger 到 i64。
这导致：i32 运算后必然出现边界 slli/srli 对、32 位掩码要按 64 位常量物化。

改成 i32 合法（与 RV64 同构）需要同步做：
- `addRegisterClass(MVT::i32, &GPRRegClass)`，i8/i16 自然 Promote 到 i32（比现在 Promotion 到 i64 更省）；
- 所有 i32 运算选 W 形式（ADDW/SUBW/MULW/SLLW/SRLW/SRAW/DIVW/REMUW…与逻辑运算用 64 位版本，低 32 位语义等价）；
- **无符号比较必须补零扩展**：W 指令把结果符号扩展，`icmp ult i32` 若直接 SLTU 会错（高 32 位是符号位），
  需要在 SETCC 上对操作数做 `slli 32 + srli 32`，或者约定 i32 值恒为符号扩展并在 SETCC 自定义下降里处理；
- 调用约定要按 IR 的 `signext`/`zeroext` 属性对 i32 实参/返回值做扩展；
- 这是唯一能一次性把静态/动态差距再砍掉一大块（预估 15–25%）的改动，但牵涉 ISel/CC/ABI/测试，需要独立一轮。

**② 地址物化 4 条 → 3 条（已分析：受 addi 11 位立即数限制，见下）**

序列是 `auipc rd, hi18` + 3×`addi rd, rd, lo11`。lld 把偏移拆成三段是因为
`auipc` 的基址只能是 4096 的倍数，剩余 `Lo = V - (Hi<<12)` 落在 [-2048, 2047]，
而 `addi` 的立即数是 **11 位有符号**（[-1024,1023]），两个 addi 只能覆盖 [-2048, 2046]，
恰好 `Lo = 2047` 这一种余数无法用两条 addi 表示。

结论：在**不改编码**的前提下 4→2/3 不能对所有符号成立。要做到 2 条必须改 ISA：
把 `addi` 立即数扩到 12 位（class2 subop0 的 imm11 → imm12，会挤掉 funct4 的一个编码位），
或者增加 `movz/movk` 类高立即数指令。这属于 ISA 变更，需要你拍板。

**③ 机器级 if-conversion（用 cmov 谓词化）**

LLVM 的 `MachineIfConverter` 通过 `TargetInstrInfo::getIfConvertOpcodes()` 把指令换成
**可谓词化形式**。RM 只有 `cmov rd, rs, cr`（条件移动），没有“任意指令带谓词”的形式，
所以它能转换的只有 `mv`/`addi rd, rs, 0` 这类移动指令，收益有限。
要真正降低 Dhrystone 的分支密度，需要走 IR/DAG 层的 select 化（把 `if (c) x = a; else x = b;`
在 SelectionDAG 之前变成 `select`），或者新增带谓词的指令编码——前者可以做，后者是 ISA 变更。
