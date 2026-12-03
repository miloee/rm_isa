# RM 完整 LLVM 后端 —— M2（CodeGen）进度

> 日期：2026-12-03　状态：**刚开始，地基文件已就位，尚未接入构建**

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

