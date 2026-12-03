# RM 完整 LLVM 后端 —— M2（CodeGen）进度

> 日期：2026-12-03　状态：**TableGen 地基已接入并通过 llvm-mc 构建验证；CodeGen C++ 写了 6 个文件（WIP，未接入 CMake），llc 尚未构建**

## 一、本轮做了什么

- 写好了 CodeGen 需要的 TableGen 描述（暂未接入 RM.td，因为 CodeGen C++ 还没写）：
  - `llvm-target/RM-mc/RMCallingConv.td`：RM ABI（参数 r21–r28、返回 r21、被调用者保存 ra/sp）；
  - `llvm-target/RM-mc/RMISel.td`：`RMISD::RET` 选择 DAG 节点。
- 规划了 CodeGen 文件清单与顺序（见下）；指令级 flags（branch/call/load/store/return）需要在生成器里补。
  本轮为不破坏已通过的 MC 层，`RM.td`/`RMInstrFormats.td`/`RMInstrInfo.td` 保持 M1 状态不变，flags 改动留到 M2 一起上。

## 二、M2 文件清单（下一步）

1. `RMTargetMachine.h/.cpp` + `RMPassConfig`（注册 TargetMachine、装配 ISel 管线）
2. `RMSubtarget.h/.cpp`（RMGenSubtargetInfo）
3. `RMRegisterInfo.h/.cpp`（reserved regs、eliminateFrameIndex、frame register）
4. `RMInstrInfo.h/.cpp`（copyPhysReg、store/load 栈槽、ADJCALLSTACK 伪指令）
5. `RMFrameLowering.h/.cpp`（prologue/epilogue；大栈帧用 lu12i+add）
6. `RMISelLowering.h/.cpp`（formals/returns/calls、brcond、类型合法化：i64 合法、窄类型 promote）
7. `RMISelDAGToDAG.cpp`（手写 Select；CopyFromReg/CopyToReg 由框架自动保留）
8. `RMAsmPrinter.h/.cpp` + `RMMCInstLower.h/.cpp`（MachineInstr → MCInst）
9. `RMTargetObjectFile.h/.cpp`
10. CMake：加 `-gen-callingconv`、`-gen-sd-node-info`、CodeGen 库与子目录；补 ADJCALLSTACKDOWN/UP 伪指令。

验收：`llc -mtriple=rm -O0` 能把 `define i64 @f(i64 %a, i64 %b) { %r = add i64 %a, %b; ret i64 %r }` 编成 RM 汇编，且该汇编能被 `llvm-mc -triple=rm` 汇编。

## 三、本轮踩的坑（工具链自身）

- 用 PowerShell `git show > file` 恢复文件时默认 UTF-16，把生成器写坏；后改用 Node 的 `execFileSync('git', ['show', ...])` + `fs.writeFileSync(..., 'utf8')` 才可靠。
- 生成器脚本里含 `$` + 花括号的 TableGen 操作数引用，在多层字符串拼接中很容易被截断/转义；以后生成器输出用「先拼好字符串常量再写入」，或把 `.td` 直接作为源文件维护、生成器只在 CSV 变更时跑。
- 旧 Lanai 派生的 CodeGen 备份目录已被后续安装脚本覆盖（`/home/milo/rvv-alt/RM-lanai-old-20261203` 里现在是新骨架）；Lanai 源码本身还在 `llvm/lib/Target/Lanai`，可作参考。以后备份先落到工作区并提交 git。

## 四、当前基线（未受影响）

- M1 仍全绿：`llvm-mc -triple=rm` 汇编 416/416、反汇编往返 416/416（提交 37e7bd6）。


## 五、第二轮进展（2026-12-03 晚）

- 已接入并通过构建验证的 TableGen 改动：
  - `RM.td` 引入 `RMCallingConv.td`、`RMISel.td`；
  - `RMCallingConv.td`：RM ABI（参数 r21–r28、返回 r21、CSR ra/sp）；
  - `RMISel.td`：`RMISD::RET`、`callseq_start`/`callseq_end` 节点；
  - `RMInstrFormats.td`：`RM_Pseudo` 基类 + ADJCALLSTACKDOWN/UP 伪指令；B1/B2/J 加 isBranch/isTerminator/isBarrier；JIRL 加 isCall；RET 加 isReturn/isTerminator。
- 验证：`build-rm` 重新配置（加 `-gen-callingconv`、`-gen-sd-node-info`）后 **llvm-mc 构建通过**，M1 编码能力不受影响。
- CodeGen C++ 已开始：`CodeGen/RM.h`、`CodeGen/RMRegisterInfo.h/.cpp`（注册信息/帧索引消解）；其余文件待写。

### 下一步（按顺序）

1. `RMSubtarget.h/.cpp`（RMGenSubtargetInfo + TTI）
2. `RMInstrInfo.h/.cpp`（copyPhysReg、栈槽 load/store）
3. `RMFrameLowering.h/.cpp`（空 prologue/epilogue 起步）
4. `RMTargetMachine.h/.cpp` + `RMPassConfig` + TTI
5. `RMISelLowering` / `RMISelDAGToDAG`（先支持 constant/ALU/ret，再 formals/branches）
6. `RMAsmPrinter` + `RMMCInstLower` + `RMTargetObjectFile`
7. CMake CodeGen 库 + 子目录；构建 `llc`，跑首个 IR。

## 六、第三轮进展（2026-12-03 深夜）

- 新增 CodeGen 源文件（**WIP，未加入 CMake，不影响 M1 构建**）：
  - `CodeGen/RM.h`（后端入口）
  - `CodeGen/RMRegisterInfo.h/.cpp`（保留寄存器、帧索引消解）
  - `CodeGen/RMSubtarget.h/.cpp`（RMGenSubtargetInfo 包装）
  - `CodeGen/RMInstrInfo.h/.cpp`（copyPhysReg、栈槽 load/store）
- 尚未写的文件（下一步）：`RMFrameLowering`、`RMISelLowering`、`RMISelDAGToDAG`、`RMAsmPrinter`、`RMMCInstLower`、`RMTargetObjectFile`、`RMTargetMachine`、`RMTargetTransformInfo`、`CodeGen/CMakeLists.txt`。
- 已知接口事实（已核对生成文件）：本版本 `RMGenInstrInfo` ctor 为 `(STI, TRI, CFSetup, CFDestroy, CatchRet, Return)`；`RMGenSubtargetInfo(Triple, CPU, TuneCPU, FS)`；`RMGenRegisterInfo(RA)`；RegisterInfo 的生成文件已拆成 Enums/MCDesc/Header/TargetDesc 四个 .inc，用 `GET_REGINFO_*` 选择。

## 七、第四轮进展（2026-12-03 结束前）

- 新增 WIP 文件（仍未接入 CMake）：`RMFrameLowering.h/.cpp`（目前只支持无栈帧叶子函数，栈帧 TODO）、`RMTargetTransformInfo.h`（BasicTTIImplBase 最小实现）。
- 剩余：`RMISelLowering`、`RMISelDAGToDAG`、`RMAsmPrinter`、`RMMCInstLower`、`RMTargetObjectFile`、`RMTargetMachine`、`CodeGen/CMakeLists.txt`，然后构建 `llc`。

## 八、第五轮进展与阻塞点（2026-12-03）

- 补齐了 CodeGen 剩余源文件（WIP）：`RMISelLowering`、`RMISelDAGToDAG`、`RMAsmPrinter`、`RMMCInstLower`、`RMTargetObjectFile`、`RMTargetMachine`、`CodeGen/CMakeLists.txt`。
- 首次尝试把 CodeGen 接入 CMake 并编译 `llc`，发现**这个 LLVM 版本的 CodeGen API 与传统模板不同**，需要专门适配：
  1. `AsmPrinter` 构造函数变成了 `AsmPrinter(TargetMachine&, std::unique_ptr<MCStreamer>, char &ID)`（不再是 MAI），注册/创建方式也要跟着改；
  2. `RegisterInfo` 生成文件拆成 Enums/MCDesc/Header/TargetDesc 四个 `.inc`；
  3. `GenInstrInfo` 构造函数是 `(STI, TRI, CFSetup, CFDestroy, CatchRet, Return)`；
  4. `GenSubtargetInfo(Triple, CPU, TuneCPU, FS)`。
- 为避免把已全绿的 M1 拖坏，本轮先把 CodeGen 从 CMake 摘除（`rm -rf .../RM/CodeGen` 的构建目录副本），重新验证：**llvm-mc 构建通过**。

### 下一轮要做的适配

1. 按本版本 `AsmPrinter` 的新构造签名改写 `RMAsmPrinter` 与注册方式（参考同版本其它 target 的 AsmPrinter 接入）；
2. 让 `RMGenDAGISel.inc`（`-gen-dag-isel`）与手写 Select 共存；
3. 重新接入 CMake，构建 `llc`，逐个修编译错误；
4. 验收 `llc -mtriple=rm -O0` 的输出能被 `llvm-mc -triple=rm` 汇编。

## 九、AsmPrinter 新 API 适配（2026-12-03）

- 已确认本版本 AsmPrinter 接入方式：
  - 构造：`AsmPrinter(TargetMachine &TM, std::unique_ptr<MCStreamer> Streamer)`；
  - 注册：在 `<Target>AsmPrinter.cpp` 里 `INITIALIZE_PASS(...)` + `RegisterAsmPrinter<RMAsmPrinter> X(getTheRMTarget());`（模板 allocator 会把 Streamer 传进来）；
  - 初始化由 `LLVMInitializeAllAsmPrinters` 触发，来自 `AsmPrinters.def`；**该 def 由 `llvm/CMakeLists.txt` glob `"${td}/*AsmPrinter.cpp"` 生成，文件必须在 target 根目录**，所以 `RMAsmPrinter.cpp` 要放到 `llvm/lib/Target/RM/` 根下（不能只在 CodeGen/ 子目录）。
- 已按此改写 `CodeGen/RMAsmPrinter.h/.cpp`；安装脚本后续要把它拷到 target 根目录。

## 十、TargetMachine 基类构造适配（2026-12-03）

- 已核对本版本 `CodeGenTargetMachineImpl` 构造签名：
  `(const Target &T, StringRef DataLayoutString, const Triple &TT, StringRef CPU, StringRef FS, const TargetOptions &Options, Reloc::Model, CodeModel::Model, CodeGenOptLevel)`。
- `RMTargetMachine.cpp` 已改为：`CodeGenTargetMachineImpl(T, TT.computeDataLayout(), TT, CPU, FS, Options, getEffectiveRelocModel(RM), getEffectiveCodeModel(CM, CodeModel::Medium), OL)`。
- 注意：本版本 `AsmPrinter` 与 `TargetMachine` 都改成了「Streamer/DataLayout 显式传入」的风格，说明这个 LLVM snapshot 对 CodeGen 做了较大重构；M2 剩余的 CMake 接入要按这些新接口逐个对齐。

## 十一、首次 llc 编译错误清单（2026-12-03，CodeGen 已再次摘出构建）

已修：INITIALIZE_PASS 需先 `#include "RM.h"`（在 llvm 命名空间内声明 initializeRMAsmPrinterPass）；`RMGenSDNodeInfo.inc` 自带 `namespace llvm`，必须放在 `namespace llvm` 之外。

剩余编译错误（下轮逐条修）：
1. `AsmPrinter` 派生类构造缺 `AsmPrinter(..., char &ID)` 默认参数导致的签名问题（`expected ')' before '&'`）。
2. `getPassName` 不再可 override（本版本 AsmPrinter/Pass 接口变化）。
3. `getMachineNode` 返回 `MachineSDNode*`，需要 `SDValue(...)` 包装。
4. `createRMISelDag` 需在 `namespace llvm` 内声明（RM.h 已声明，但 cpp 里定义方式要改成 `llvm::createRMISelDag`）。
5. `TargetLowering` 构造签名变化（不再是 `TargetLowering(TM)`）。
6. `RMTTIImpl::getRegisterBitWidth` 返回类型应为 `unsigned` 且签名随 TTI 版本变化。
7. `getEffectiveRelocModel/getEffectiveCodeModel` 需包含对应头文件。

为保 M1，CodeGen 仍未接入 CMake；llvm-mc 重新验证通过。

## 十二、llc 里程碑与分支阻塞（2026-12-03）

- ✅ llc 构建成功（适配 SelectionDAGISelLegacy、RegisterInfo TARGET_DESC、SubtargetInfo CTOR/TARGET_DESC、AsmPrinter 注册）。
- ✅ 无分支叶子函数端到端：llc 输出 add r21, r21, r22; ret，模拟器执行 f(3,4)=7 通过（tools/run-llc-add.mjs）。
- ✅ 分支 ISel：BR_CC→B2、BR→B，MBB 操作数进 MC lowering。
- ❌ 阻塞：带分支函数在 AsmPrinter 崩溃——分支目标以 MCSymbol 表达式出现，但 MCTargetDesc 没有 fixup/重定位支持（RMFixupKinds 为空、ELFObjectWriter getRelocType 恒 0）。
- 下一步（同时是 M4 的前置）：实现 B1/B2/J 的 PC 相对 fixup（kinds + 发射器 + AsmBackend.applyFixup + ELF reloc type），再回到 load/store/调用。

## 十三、控制流打通（2026-12-03）

- ✅ 带分支函数（icmp + br + 常量）端到端：llc 生成带标签汇编 → llvm-mc 汇编成 .o → 模拟器执行 `g(-5) = -1`、`g(5) = 1`（tools/run-llc-branch.mjs）。
- 修复：机器节点 chain 必须放最后（BB 操作数曾被当成 chain）；分支符号表达式解析为 MCExpr；PCRel fixup 标记 + getFixupKindInfo；fixup 数量哨兵；GT/LE 交换操作数转 BLT/BGE；JS 汇编器补 bgt/ble/bgtu/bleu 并支持数字形式 movz 移位。
- 回归：416/416 编码与往返、rmcc 端到端、data-test、三基准全部通过。
- 下一步：load/store、调用与栈帧（M2 剩余），然后 M3 浮点。

## 编码 v1.3 重基线（2026-12-03）

- M1 重新验收（新编码）：**llvm-mc 编码 300/300、反汇编往返 300/300、伪指令 31/31**（脚本 _tools/check-encodings-v13.py、check-roundtrip-v13.py、check-pseudo-v13.py）；
- 模拟器、汇编器均已迁移到 v1.3（RM-Tools/sim --check-encoding 300/300；RM-Tools/utils/test-asm-v13.cjs 338/338）；
- M2 整数端到端（llc → asm.mjs → rmsim）：**add/branch/mem/loop/call 五个用例全部 PASS**（call 用例 r21=43）。

### M3 探测（FP lowering）

- 新增 RM-Compiler/tools/run-llc-fpadd.mjs 与 tests/llc-fpadd.ll（double fadd）；
- 当前 llc 在 SelectionDAG::LegalizeTypes() 崩溃（FP 类型合法化未配置）——M3 待做的第一项：为 f32/f64（以及 h/bf）配置 legal 类型/寄存器类与 lowering（统一寄存器模型）。

## M3 浮点 lowering（统一寄存器模型）——首轮完成（2026-12-03 夜）

### 编译器改动
- RMISelLowering：f32/f64 注册到统一 GPR 寄存器类；FP 算术/比较/转换/扩展合法化；isFPImmLegal 返回 true（FP 常量不再走常量池，改为整数位模式物化）。
- RMISelDAGToDAG：FP 算术（fadd/fsub/fmul/fdiv/fmin/fmax）、fsqrt、fabs/fneg（fsgnjx/fsgnjn）、fcmp（feq/flt/fle，ne/gt/ge 用交换/取反）、sitofp/fptosi（fcvt）、fpext/fptrunc（fcvt.d.s / fcvt.s.d）；通用 64 位常量物化（lu12i 0 + slli 12 + addi 分组）；f64/f32 的 load/store 与 FrameIndex（R18 基准 + 目标帧索引）。
- RM-Tools/asm.mjs：li/la 支持任意 64 位常量（12 位分组展开）；修正“RM 无恒零寄存器”——小立即数也先 lu12i rd,0。

### 验收（llc → asm.mjs → rmsim，统一寄存器模型）
`node RM-Compiler/tools/run-llc-fp.mjs` → **10/10 PASS**：
- fpmix（fmul/fdiv/fadd，f64）、fpcmp（fcmp olt + zext）、fpcvt（sitofp/fptosi，i64↔f64）、fpsqrt（llvm.sqrt.f64）、fpmin（llvm.minnum.f64）、fpabs（llvm.fabs.f64）、f32add、f32mul（含 FP 常量）、fpmem（alloca/store/load f64）、fpcall（跨函数 f64 参数/返回值）。
`node RM-Compiler/tools/run-llc-fpadd.mjs` → PASS（1.5+2.25=3.75）。

### M3 尚未覆盖
- f16/bf16 lowering（类型合法化 + 指令选择）；
- FMA（当前 ISD::FMA → Expand/libcall，ISA fmadd 的 rd 累加语义需要读改写定义）；
- FP 常量 > lu12i+addi 路径已走通用物化，但大常量序列较长（后续可优化为常量池或短序列）；
- NaN/无序比较（目前只做 ordered 语义）、fcsr 舍入模式。
