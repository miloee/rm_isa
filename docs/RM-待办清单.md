# RM 项目待办清单（2026-12-03 定格）

> 用途：把剩余工作拆到文件级，便于下一次连续推进；完成一项勾一项并提交 git。

## 已完成（可复核）

- [x] M1 全绿：`llvm-mc -triple=rm` 汇编 416/416、反汇编往返 416/416。
- [x] 三基准在 rmcc 上跑通校验；C++ 模拟器（~500 Msteps/s）同样跑通。
- [x] C++ 模拟器：整数/FP(f32,f64)/AMO/CAS/CSR/syscall/trap。

## M2 CodeGen（进行中）

- [x] TableGen：calling conv、RMISD::RET、callseq、Pseudo/ADJCALLSTACK、分支/调用/返回 flags（已接入构建，llvm-mc 绿）。
- [x] CodeGen 源文件（WIP）：RM.h、RegisterInfo、Subtarget、InstrInfo、FrameLowering、TTI、ISelLowering、ISelDAGToDAG、AsmPrinter、MCInstLower、TargetObjectFile、TargetMachine、CodeGen/CMakeLists。
- [x] 已对齐本版本重构 API：`AsmPrinter(TargetMachine&, unique_ptr<MCStreamer>)`、`CodeGenTargetMachineImpl(T, DataLayoutString, ...)`。
- [x] ADR-001 统一寄存器：ISA 附录 Z、C++/JS 仿真器、rmcc 去 fmv 全部完成（Linpack 205,747 步）。
- [ ] 去掉 `RMISelDAGToDAG.cpp` 里的 `#include "RMGenDAGISel.inc"`（纯手写 Select，不需要 dag-isel 表；或加 `-gen-dag-isel` 后二选一）。
- [ ] LLVM target 按统一寄存器改：单一 RegisterClass（i64+全部 FP 格式）、单 ABI、MC 层 FP 寄存器类合并。
- [ ] `CMakeLists.txt` 重新加 `add_subdirectory(CodeGen)`，`make llc` 并逐个修错。
- [ ] 验收：`llc -mtriple=rm -O0` 编 `define i64 @f(i64 %a, i64 %b)` → RM 汇编，且 `llvm-mc -triple=rm` 能汇编。

## M3 浮点 lowering

- [ ] ISelLowering：setOperationAction fadd/fsub/fmul/fdiv/fsqrt/fcmp/fcvt/fmv；FP 寄存器类参与选择。
- [ ] FrameLowering/InstrInfo：FP 值经 fmv.x.d/fmv.d.x + ld/sd 落栈（ISA 无 fld/fsd）。
- [ ] 验收：Linpack 用 llc 编出并跑通。

## M4 ELF/重定位 + lld

- [ ] MCTargetDesc：RMFixupKinds + ELF 重定位类型；RMELFObjectWriter 完整实现。
- [ ] 分支/调用/ld/st 的重定位与 fixup。
- [ ] `clang/lld` 产出 RM ELF；C++ 模拟器加 ELF 装载（`--elf`）。

## M5 生产化

- [ ] DWARF 调试信息、.eh_frame、-O0..-O3 正确性矩阵、与 rmcc 差分测试、打包工具链。

## M6 Linux 用户态

- [ ] 模拟器：trap/syscall 分发、MMU/特权级（待 RM 标准）、设备（UART/定时器/中断）。
- [ ] syscall ABI、ELF 静态装载、musl/busybox 移植。

## 验证命令备忘

- 编码：`python3 _tools/check-encodings.py` → 416/416
- 反汇编往返：`python3 _tools/check-roundtrip.py` → 416/416
- 模拟器三基准：`node RM-Compiler/tools/run-{dhrystone,coremark,linpack}-sim.mjs`


## 编码 v1.0（4 位 major）迁移 —— 主线

> 规范：[RM-编码规范-v1.md](RM-编码规范-v1.md)（4 位 major：bit0 长度 + 3 位 class，8 类：7 用 + 1 预留；payload 28 位）

- [x] 编码规范 v1.0 定稿
- [x] 映射脚本：按 v1.3.1 重新生成编码表（416 旧指令 → 300 条 v1.3 指令，删除 116 条；encode/decode 往返 300/300）
- [x] RM-Test-Vectors-v13.csv + RM-Tools/isa-v13.json（汇编器/模拟器数据源）
- [x] 重新生成 LLVM TableGen（按 RM-Test-Vectors-v13.csv），llvm-mc 编码 300/300、往返 300/300、伪指令 31/31
- [x] asm.mjs 迁移到 v1.3（300/300 编码向量、32/32 伪指令、6/6 标签）
- [x] C++ 模拟器 decode 重写（--check-encoding 300/300；35/35 执行自检）
- [ ] rmcc/LLVM 适配：lu12i+addi 常量、mv 替代 fmv、整数访存替代 FP 访存
- [ ] 回归：编码/往返、三基准、LLVM MC/CodeGen
- [ ] ISA 手册编码章节更新

## 待 review / 待确认

- [ ] B1 的 off16（±128KB）与 funct3 布局是否接受
- [ ] load imm9（±256B）、store imm10（±1KB）、ALU imm8（±128B）缩小是否接受（编译器 materialize 兜底）
- [ ] J 格式无 rd：j/jal 各占一个 major 是否接受（若要 jal rd,off 需改 J 格式为 rd6+off19）
- [ ] CSR 用 6 个 major（每操作一个）是否接受，或进一步压缩（csr 地址位宽换 funct）
- [ ] 融合 FP 比较分支：暂不加，0x6A 预留
- [x] 不设 16 位压缩；bit0=1 表示 64 位指令（向量/扩展），方案后续单独设计
- [ ] 64 位指令支持：模拟器/LLVM MC 长度处理（M6 之后向量阶段）
- [ ] M2 遗留：caller epilogue（ra 恢复）未生成，待修

## M2/M3 进度（2026-12-03 晚）
- [x] M2 整数端到端：add/branch/mem/loop/call 五用例 PASS（编码 v1.3）
- [x] M3 FP lowering 首轮：f32/f64 全部打通（run-llc-fp.mjs 10/10 PASS）
- [x] M3 第二轮：f16/bf16 lowering（run-llc-fp16 4/4 PASS）、llvm.fmuladd → fmul+fadd（fp 套件 11/11）
- [ ] M3 收尾（可选）：fmadd 指令级 FMA（td 读改写 + 两地址约束）、NaN/无序比较、fcsr 舍入
- [ ] M4：ELF 重定位 + lld（object 输出、符号 fixup、pcrel 重定位、静态链接）
- [ ] rmcc 迁移到 v1.3（当前 rmcc 仍生成旧编码）
- [ ] 用 v1.3 工具链重建三基准（dhrystone/CoreMark/Linpack）
