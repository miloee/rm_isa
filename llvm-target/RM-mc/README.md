# RM-mc —— RM 指令集的 LLVM MC 层（M1，编码规范 v1.3.1）

RM 的 LLVM target 起点：实现 **MC 层（汇编器/反汇编器）**，按
`docs/RM-编码规范-v1.md`（v1.3.1）的 32 位定长布局编码。

当前状态（2026-12-03）：

- 指令字 bit0=0，class=bits[3:1]（8 类），payload=bits[31:4]；
- `RM-Test-Vectors-v13.csv` **300/300** 条编码逐位一致（`check-encodings-v13.py`）；
- 300/300 反汇编往返一致，且反汇编助记符与表完全一致（`check-roundtrip-v13.py`）；
- 31/31 伪指令/别名展开与规范第 4 节一致（`check-pseudo-v13.py`）；
- **M4：ELF 目标文件 + lld 链接已打通**（`_tools/check-elf-v13.py`、`_tools/check-link-v13.sh`）：llc/llvm-mc 产出 ELF64/RELA/RM 目标文件（`e_machine=0x4D52`），`ld.lld -m elf64rm` 链接成静态 ELF 可执行文件；重定位见 `RM.def` / `RMFixupKinds.h`；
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

## M4：ELF 重定位与 lld 链接

- 重定位类型：`llvm/include/llvm/BinaryFormat/ELFRelocs/RM.def`
  （PCREL_12/21/15、32/64、ADDR、PCREL_ADDR）；对象文件为 ELF64 小端 RELA，
  `e_machine = EM_RM = 0xCD52`（0x8000+ 处理器特定区 + `'RM'`）；可执行/共享库的 `e_flags = 0x301`（ABI v1 | 入口 r63=0 | 硬件浮点；`.o` 暂为 0）。
- 符号地址物化：`auipc rd, hi` + 3×`addi`（12 字节），一个 `R_RM_PCREL_ADDR`
  重定位由 lld 一次性补丁四条指令的立即数字段；汇编器提供 `la rd, symbol`，
  CodeGen 用 `LA_CG` 伪指令走同一序列。
- lld：新增 `lld/ELF/Arch/RM.cpp`（静态链接 target），`-m elf64rm` 或从
  EM_RM 输入自动推断；R_PC/R_ABS/数据/地址重定位全部实现。
- 构建：`bash llvm-target/RM-mc/build-rm-lld.sh`（安装 target、打 LLVM/lld
  补丁、配置 `-DLLVM_ENABLE_PROJECTS=lld`、编译 llvm-mc/llc/readobj/objdump/
  objcopy/ld.lld）。
- 验收：`python3 _tools/check-elf-v13.py`、`bash _tools/check-link-v13.sh`。
- 详细设计/决策/缺口：`docs/RM-LLVM-M4进度.md`。

## 已知限制（M4 之后）

- 仅静态链接：无 GOT/PLT/TLS/PIE/动态重定位；
- 地址物化重定位要求 auipc/lu12i 与 3 条 addi 紧邻（LA_CG/la 保证），
  不支持链接器 relaxation/插入指令；
- 绝对地址（lu12i + R_RM_ADDR）只覆盖 ±512MB，推荐用 PC 相对的 la；
- 1/2 字节符号数据重定位不支持；DWARF 段重定位尚未覆盖（M5）；
- 分支 fixup 在汇编期可解析的本地目标仍直接补丁，不产生重定位；
- `llvm-mc -show-encoding` 对含符号的分支只显示 fixup（属 llvm-mc 正常行为）。

## 环境记录

- LLVM 源码：WSL `/home/milo/rvv-alt/llvm-project`（commit `f92d945f91` + 本地 Zc16 补丁）
- 构建目录：`build-rm`