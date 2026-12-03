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

- 编码：`python3 _tools/check-encodings.py` → 416/416（旧编码清单；v1.3 见 300 条向量）
- 反汇编往返：`python3 _tools/check-roundtrip.py` → 416/416（同上，旧编码）
- v1.3 编码/伪指令/标签：`node RM-Tools/utils/test-asm-v13.cjs` → 300/300 + 32/32 + 6/6 = 338/338
- 模拟器三基准（v1.3）：`node RM-Compiler/tools/run-{dhrystone,coremark,linpack}-sim.mjs`（`run-*.mjs` 兼容名指向同一实现）
- rmcc 自测（v1.3）：`node RM-Compiler/tools/run-e2e-sim.mjs`、`node RM-Compiler/tools/run-fp-unify-sim.mjs`


## 编码 v1.0（4 位 major）迁移 —— 主线

> 规范：[RM-编码规范-v1.md](RM-编码规范-v1.md)（4 位 major：bit0 长度 + 3 位 class，8 类：7 用 + 1 预留；payload 28 位）

- [x] 编码规范 v1.0 定稿
- [x] 映射脚本：按 v1.3.1 重新生成编码表（416 旧指令 → 300 条 v1.3 指令，删除 116 条；encode/decode 往返 300/300）
- [x] RM-Test-Vectors-v13.csv + RM-Tools/isa-v13.json（汇编器/模拟器数据源）
- [x] 重新生成 LLVM TableGen（按 RM-Test-Vectors-v13.csv），llvm-mc 编码 300/300、往返 300/300、伪指令 31/31
- [x] asm.mjs 迁移到 v1.3（300/300 编码向量、32/32 伪指令、6/6 标签）
- [x] C++ 模拟器 decode 重写（--check-encoding 300/300；35/35 执行自检）
- [x] rmcc 适配 v1.3：64 位常量走 `li`（movz/movk 已删除）、imm11 立即数拆分、jirl→jalr、jr→ret、帧/偏移阈值按新范围收紧
- [x] 回归：三基准（v1.3 编码 + rmsim 执行）+ rmcc 自测（详见下节「rmcc v1.3 迁移记录」）
- [ ] 回归（LLVM 侧）：编码/往返已 300/300，MC/CodeGen 见 M2/M3 进度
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
- [x] rmcc 迁移到 v1.3（2026-12-03，commit `rmcc(v1.3):`）
- [x] 用 v1.3 工具链重建三基准（dhrystone/CoreMark/Linpack，全部通过，见下节）
## rmcc v1.3 迁移记录（2026-12-03）

### 改了什么（只动 `RM-Compiler/rmcc.mjs` + `RM-Compiler/tools/`）

```
rmcc.mjs
  - loadImm：addi 立即数范围 2047 -> 1023（I-ALU imm11）；lu12i 只有 imm18（±512MB），
    超范围改发 li；低 12 位残差 >1023 时拆成多条 addi（split11）
  - loadImm64：删除 movz/movk（v1.3 已移除），改为 li，交给汇编器展开任意 64 位常量
  - 间接调用 jirl ra, r2, 0 -> jalr ra, r2, 0
  - 返回 jr ra, 0 -> ret
  - 函数序/尾声 addi sp 阈值 2047 -> 1023；alloca 的 addi 阈值同步收紧
tools/
  - run-{dhrystone,coremark,linpack}-sim.mjs：先 mergeIR + rmcc 再汇编/出镜像（原来只读旧 .s），
    并把 rmsim 的 stderr/stats 合并进输出；rmsim 退出码=程序返回值（部分基准 main 是 void），不再当失败
  - run-{dhrystone,coremark,linpack}.mjs：v1.3 下 JS iss.cjs 只能当旧编码 oracle，改为委托 -sim 入口
  - build-all.sh（新）：WSL 内一条命令重建三基准 IR（RM_CLANG 可覆盖）
  - run-e2e-sim.mjs（新）：tests/run.mjs 的 v1.3 版（demo.ll + ifconv.ll -> rmcc -> rmsim）
```

FP 值继续放在统一整数寄存器里（fN 是 rN 的别名），没有用 fmv/fld/fsw；FMA 仍未用
（llvm.fma 仍是 fmul.d + fadd.d），bgt/ble 等别名也未使用（rmcc 只发 slt/sltu + 分支）。

### 验收命令与结果

```bash
# 0) 重建 IR（WSL；默认 RM_CLANG=clang）
RM_CLANG=/home/milo/rvv-alt/llvm-project/build/bin/clang bash RM-Compiler/tools/build-all.sh

# 1) 三基准（-sim 是实际实现，不带 -sim 是兼容入口）
node RM-Compiler/tools/run-dhrystone-sim.mjs
node RM-Compiler/tools/run-coremark-sim.mjs
node RM-Compiler/tools/run-linpack-sim.mjs
```

| 基准 | 结果 | 关键输出 |
|---|---|---|
| dhrystone 2.0（100 runs） | PASS | 531,295 步；Int_Glob=5、Bool_Glob=1、Arr_1_Glob[8]=7、Arr_2_Glob[8][7]=110、Int_1/2/3_Loc=5/13/7 全部等于 should be |
| CoreMark 1.0（profile, 10 iter, 1.2K） | PASS | 5,081,215 步；seedcrc=0x4eaf、crclist=0x6a79、crcmatrix=0x5608、crcstate=0xe5a4；Correct operation validated |
| Linpack（double 24x24, 1 rep） | PASS | 218,331 步；check: info=0 norm=1.945618 b0=1.000000 b1=1.000000 bN=1.000000 |
| rmcc 自测 e2e | PASS | PASS 端到端 (abs2/sum/fib/vsum) -> 42, 15, 55, 100；PASS 条件执行 pass: csel=3, 分支=0 |
| rmcc 自测 fp-unify | PASS | FP-UNIFY PASS / RESULT: PASS |

步数与旧编码基线（dhrystone 528,296 / Linpack 205,747）不完全相同是预期的：v1.3 的 I-ALU 立即数只有
imm11（旧 imm12），部分常量由 1 条 addi 变 2 条；64 位 FP 位型常量从 movz/movk（2-4 条）变成
li 展开（最多约 12 条）。语义/校验值不变。

### 剩余 gap / 注意

- 分支范围 ±8KB：rmcc 没有长分支展开。当前三基准所有条件分支目标都在范围内（汇编器会报
  branch off out of range），但超大单个函数（>8KB 的条件跳转跨度）需要后续补「反向分支 + jal」。
- la/li + 符号依赖 asm.mjs 的符号求值修复（本次由 lead 在 RM-Tools/asm.mjs 修好，否则
  la rX, sym 报 Cannot convert sym to a BigInt）。
- tests/run.mjs、tests/data-test.mjs 仍用旧编码的 JS iss.cjs，v1.3 下不能跑；对应能力已由
  tools/run-e2e-sim.mjs + tools/run-fp-unify-sim.mjs 覆盖。
- LLVM 后端（llc）仍按同一编码规范迁移；rmcc 与 llc 的差分测试（M5）未开始。

## M5 进度（2026-12-04 凌晨）
- [x] DWARF：.debug_* 全套 + dwarfdump --verify No errors + 行表/子程序/变量
- [x] C 级差分套件 7/7（clang IR → llc RM → lld → spike-rm vs 原生 gcc）
- [x] 修复：BL 调用破坏寄存器列表、div/rem 选择、FrameIndex 取址、默认选择 fatal error
- [ ] M5 剩余：随机差分/基准差分、.debug_frame/CFI、参数寄存器位置优化
- [ ] M6：Linux 用户态（syscall 完整、动态加载、musl）

## M6 进度（2026-12-04 凌晨）
- [x] 用户态 hello world（crt0 + write/exit 系统调用），rmsim/spike-rm 一致
- [x] libc-lite（puts/print_int/print_hex/malloc+brk）差分一致
- [x] 系统调用 ABI 文档（docs/RM-ABI-syscall.md）
- [x] 编译器补齐：BRCOND、CONDCODE、MULHU/MULHS、i8/i16 load/store
- [x] rmsim ELF 加载（--elf），hello ELF 双模拟器差分通过
- [x] argv/envp 初始栈（--args），rmsim/spike-rm 差分通过
- [x] read(63) stdin，双模拟器差分通过
- [x] openat/close/lseek（宿主文件 fd 表）
- [ ] fstat / 目录操作
- [ ] musl/libc 端口评估、内核（特权级/异常模型）
