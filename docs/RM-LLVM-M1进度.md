# RM 完整 LLVM 后端 —— M1（MC 层）进度

> 日期：2026-12-03　记录：lead
> 结论先说：**RM 已是 LLVM 的一等 target：`llvm-mc -triple=rm` 可汇编全部 416 条指令，
> 编码与 `RM-Test-Vectors.csv` 逐位一致（416/416，0 不符）；反汇编往返也 416/416 通过（mnemonic 一致、再汇编编码相同）。**

---

## 一、这次到底做成了什么

| 项目 | 结果 |
|---|---|
| LLVM target 注册 | `RegisterTarget<Triple::rm>`，`-triple=rm` 可用（64 位、ELF、小端） |
| 指令定义 | 416 条全部进入 TableGen（`RMInstrInfo.td` 由 `RM-Test-Vectors.csv` 自动生成） |
| 汇编器（llvm-mc） | `llvm-mc -triple=rm --show-encoding` 成功 |
| 编码正确性 | **416/416 与测试向量一致，0 mismatch** |
| 反汇编 | `llvm-mc -triple=rm -disassemble` 可用；**416/416 往返一致**（mnemonic 正确、再汇编编码相同） |
| 构建 | WSL `build-rm/bin/llvm-mc`（RISCV 基线 + RM 实验 target） |

复现命令（WSL）：

```bash
bash /mnt/d/dsh_workspace/llvm-target/RM-mc/build-rm-mc.sh
python3 /mnt/d/dsh_workspace/_tools/check-encodings.py
# total: 416 pass: 416 mismatch: 0 unsupported/error: 0
python3 /mnt/d/dsh_workspace/_tools/check-roundtrip.py
# total: 416 assemble-ok: 416 mnemonic-ok: 416 roundtrip-ok: 416
```

## 二、实现结构（都在 `llvm-target/RM-mc/`，已提交 git）

- `RM.td` / `RMRegisterInfo.td` / `RMInstrFormats.td`：寄存器（r0–r63、f0–f63、c0–c15 + sp/ra 别名）和 12 种指令格式。
- `RMInstrInfo.td`：**自动生成**，416 条指令定义（R/R2/CSEL/CMOV/I/CSELI/U/B2/B1/J/P/BT/MZ/SYS）。
- `utils/gen-rm-instrs.mjs`：从测试向量 CSV 生成 TableGen，零手写指令表。
- `MCTargetDesc/`：MCCodeEmitter（字段编码 + 分支 ×4 / 成对访存 ×8 缩放）、AsmBackend、ELF writer、InstPrinter、target 注册。
- `Disassembler/`：TableGen 解码表 + 手写寄存器/立即数解码（含分支 ×4、成对访存 ×8 还原）。
- `AsmParser/`：手写 parser（寄存器名、立即数、`imm(base)` 括号内存操作数、`lslN` 修饰符），配合 TableGen 生成的 matcher。
- `patches/llvm-rm-arch.patch`：对 LLVM 源码的架构补丁（`Triple::rm`、64 位 ELF DataLayout、`LLVM_ALL_EXPERIMENTAL_TARGETS` 加 RM）。
- `build-rm-mc.sh`：安装 target → 打补丁 → cmake → 编译 llvm-mc 的一键脚本。

## 三、过程中踩掉的问题（供后续参考）

1. LLVM 的 `HWEncoding` 是 `bits<16>`，寄存器编码参数必须同宽。
2. MC-only target 也必须有一个 `LLVMRM` 库，否则 `llvm_expand_pseudo_components` 报 “Target RM is not in the set of libraries”。
3. `Triple` 需要新增 `rm` 架构枚举 + 名称/解析/DataLayout/异常处理等 switch 分支（补丁已保存）。
4. TableGen：`AsmOperandClass` 必须用 `def` 而不是 `class`；内建 `ImmAsmOperand` 已存在，不要重复定义。
5. asm 模板里操作数后跟括号时要用 `${imm12}` / `${rs1}` 花括号形式，否则操作数名会把 `(` 或 `)` 吃进去。
6. `MCTargetAsmParser` 已有一个 `const MCSubtargetInfo *STI` 成员，派生类不要再用同名成员遮蔽它（生成代码会 `*STI`）。
7. 生成的 asm writer 在本版本是 `printInstruction(MI, Address, O)`（不带 STI）。
8. 内存操作数 `16(r9)` 需要在 parser 里把 `(`、`)` 也作为 Token 操作数压入，TableGen matcher 才能匹配。
9. 本版本 MCELFObjectWriter 的 `getRelocType(const MCFixup&, const MCValue&, bool)` 签名与旧版不同。

## 四、还没做（后续里程碑）

- **M1 剩下**：llvm-objdump 支持（反汇编本身已完成）；以及把反汇编打印的 `lslN` 修饰符恢复成标准写法。
- **M2**：CodeGen（寄存器分配、调用约定、帧布局、ISel），让 `clang -target rm` 能出汇编。
- **M3**：浮点 lowering。
- **M4**：ELF 目标文件/重定位 + lld 链接，ISS 直接加载 ELF。
- **M5**：DWARF、差分测试、生产化。
- **M6**：Linux 用户态（syscall ABI、musl）。

## 五、文档与记录

- 计划与验收标准：`docs/RM-完整LLVM计划.md`
- 本文：M0/M1 实施记录
- 代码：`llvm-target/RM-mc/`（含补丁、生成器、构建脚本、README）
- WSL 源码树 `llvm/lib/Target/RM/` 与 `build-rm/` 是本地构建产物，可随时由 `build-rm-mc.sh` 重建。
