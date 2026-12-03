# RM-mc —— RM 指令集的 LLVM MC 层（M1，编码规范 v1.3.1）

RM 的 LLVM target 起点：实现 **MC 层（汇编器/反汇编器）**，按
`docs/RM-编码规范-v1.md`（v1.3.1）的 32 位定长布局编码。

当前状态（2026-12-03）：

- 指令字 bit0=0，class=bits[3:1]（8 类），payload=bits[31:4]；
- `RM-Test-Vectors-v13.csv` **300/300** 条编码逐位一致（`check-encodings-v13.py`）；
- 300/300 反汇编往返一致，且反汇编助记符与表完全一致（`check-roundtrip-v13.py`）；
- 31/31 伪指令/别名展开与规范第 4 节一致（`check-pseudo-v13.py`）；
- CodeGen（llc）可编译并生成汇编（M2/M3 仍待完善，不在 M1 验收内）。

## 目录

| 路径 | 内容 |
|---|---|
| `RMInstrFormats.td` | v1.3 格式类：R3 / R2 / R2I / I-ALU / CSEL / CMOV / CSELI / LOAD / STORE / CSR / SYS / U / BRANCH(B2,B1,BT) / JAL / JALR |
| `RMInstrInfo.td` | **自动生成**（300 条 def + 操作数类型），勿手改 |
| `utils/gen-rm-instrs.mjs` | 生成器：读 `RM-Test-Vectors-v13-full.csv`，逐条重算编码并断言与 CSV 一致，失败即非零退出 |
| `MCTargetDesc/` | MCAsmInfo / InstPrinter / MCCodeEmitter / AsmBackend / ELFObjectWriter / 注册 |
| `AsmParser/` | 寄存器（rN/fN/sp/ra/ABI 名）、`imm(base)`、伪指令展开（bgt 系列、j/call/jr/ret、fld/fsw 别名、fmv→mv、li） |
| `Disassembler/` | v1.3 解码（TableGen 生成的 decoder table） |
| `CodeGen/` | 最小 SelectionDAG 后端（常量物化 lu12i+addi；B/BL/RET 展开为 JAL/JALR） |

## 构建与验收

```bash
# 1) 生成 RMInstrInfo.td（Windows 侧需要 node）
node llvm-target/RM-mc/utils/gen-rm-instrs.mjs
# 2) 同步到 WSL 源码树并构建（target 目录：/home/milo/rvv-alt/llvm-project/llvm/lib/Target/RM）
cd /home/milo/rvv-alt/llvm-project/build-rm && make -j18 llvm-mc
# 3) 验收
python3 /mnt/d/dsh_workspace/_tools/check-encodings-v13.py
python3 /mnt/d/dsh_workspace/_tools/check-roundtrip-v13.py
python3 /mnt/d/dsh_workspace/_tools/check-pseudo-v13.py
```

期望输出：

```
total: 300 pass: 300 mismatch: 0 unsupported/error: 0
ALL 300/300 VECTORS PASS
total: 300 pass: 300 mnemonic-exact: 300 mismatch/error: 0
ALL 300/300 ROUNDTRIP PASS
pseudo/alias: 31/31 pass
```

## 已知限制（M2+）

- 符号重定位/目标文件输出仍是最小实现（分支 fixup 已按 off12/off21 接入 AsmBackend）；
- `llvm-mc -show-encoding` 对含符号的分支只显示 fixup（属 llvm-mc 正常行为）；
- CodeGen 尚未完成 ABI/栈帧收尾（例如返回值寄存器分配），不在 M1 验收范围。

## 环境记录

- LLVM 源码：WSL `/home/milo/rvv-alt/llvm-project`（commit `f92d945f91` + 本地 Zc16 补丁）
- 构建目录：`build-rm`
