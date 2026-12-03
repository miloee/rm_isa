# RM-mc —— RM 指令集的 LLVM MC 层（M1）

这是 RM 的 **完整 LLVM 官方 target** 的起点：目前实现 MC 层（汇编器），
已能通过 `llvm-mc -triple=rm` 汇编/反汇编 `RM-Test-Vectors.csv` 里
**416/416** 条指令：编码逐位一致，反汇编往返 416/416 通过。

> 旧的 `llvm-target/RM/` 是 2026-12-01 放弃的 Lanai 模板骨架，不要混用。
> 本目录的代码通过 `build-rm-mc.sh` 安装到 WSL LLVM 源码树的 `llvm/lib/Target/RM`。

## 目录

| 路径 | 内容 |
|---|---|
| `RM.td` / `RMRegisterInfo.td` / `RMInstrFormats.td` / `RMInstrInfo.td` | TableGen 描述；`RMInstrInfo.td` 由生成器产生 |
| `utils/gen-rm-instrs.mjs` | 从 `RM-Test-Vectors.csv` 生成 416 条指令定义 |
| `utils/check-encodings.mjs` | 编码校验器（Node，需在能执行 llvm-mc 的环境里跑；WSL 里请用 `_tools/check-encodings.py`） |
| `MCTargetDesc/` | MCAsmInfo / InstPrinter / MCCodeEmitter / AsmBackend / ELFObjectWriter / target 注册 |
| `AsmParser/` | 手写 parser（寄存器、立即数、`imm(base)`、`lslN`），配合 TableGen 生成的 matcher |
| `TargetInfo/` | `RegisterTarget<Triple::rm>`（"rm" 架构） |
| `patches/llvm-rm-arch.patch` | 对 LLVM 源码的架构补丁：`Triple::rm`、64 位 ELF DataLayout、实验 target 列表 |
| `build-rm-mc.sh` | 一键安装 + 配置 + 编译 llvm-mc |

## 复现

```bash
# WSL 内：
bash /mnt/d/dsh_workspace/llvm-target/RM-mc/build-rm-mc.sh
# 校验 416 条编码：
python3 /mnt/d/dsh_workspace/_tools/check-encodings.py
# 期望输出：total: 416 pass: 416 mismatch: 0 unsupported/error: 0
```

## 当前限制（后续里程碑）

- 无 ELF 重定位/目标文件输出（M4）；无 llvm-objdump 专属适配；
- 无 CodeGen（M2/M3）：`clang -target rm` 还不能用；
- 汇编器暂不处理符号/重定位（分支只能写数值偏移）；
- `movz/movk` 的反汇编打印会把 `lslN` 印成数字（仅影响打印，不影响编码）。

## 环境记录

- LLVM 源码：WSL `/home/milo/rvv-alt/llvm-project`（commit `f92d945f91` + 本地 Zc16 补丁）
- 构建目录：`build-rm`（RISCV-only 基线 + RM 实验 target）
- 首次通过日期：2026-12-03
