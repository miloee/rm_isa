# LLVM M1 重做方案：从 v1.3 表生成 RM 后端（TableGen + MC）

> 目标：把 llvm-target/RM-mc 从旧编码（416 条、7 位 major）迁移到 RM 编码规范 v1.3.1（300 条、4 位 major）。
> 输入：RM-Test-Vectors-v13-full.csv（mnemonic,format,class,encoding,assembly）；RM-Tools/isa-v13.json；docs/RM-编码规范-v1.md。

## 1. 需要改的 LLVM 文件

| 文件 | 改动 |
|---|---|
| RMInstrFormats.td | 按 v1.3 重写格式类：R3(rd,rs1,rs2,funct8,flags2)、I(rd,rs1,funct4,imm11)、LOAD(rd,rs1,funct4,imm12)、STORE、CSR(rd,rs1,funct3,csr12)、SYS(rd,subop,funct3,imm18)、BRANCH(rs1,rs2,funct4,off12)、B1(rs,funct3,off12 → 实际零比较 6/7/8/9/10/11，同一 BRANCH 类)、BT、JAL(rd,off21)、JALR(rd,rs1,imm15)、CSEL/CSELI/CMOV |
| RMInstrInfo.td | 由生成器按 v13-full.csv 重新生成（300 条 def + 伪指令） |
| RMMCCodeEmitter.cpp | 按新位位置编码（class=bits[3:1]，bit0=0）；funct/flags/imm 位置全部更新 |
| RMAsmBackend.cpp / RMFixupKinds.h | BRANCH off12（±8KB）、JAL off21、JALR imm15、BT off12 的 fixup 宽度/位置 |
| RMAsmParser.cpp | 新助记符表（由 td 生成）；伪指令展开（bgt/ret/jr/j/call/fne 等） |
| RMInstPrinter.cpp | 新格式打印（含 ldp/stp、AMO 括号形式、cseli 条件寄存器） |
| RMISelDAGToDAG.cpp | 指令引用改新 mnemonic；LD/ST 立即数缩放；地址物化 |
| RMInstrInfo.cpp（CodeGen） | 分支/调用/返回 opcode 常量更新（JAL/JALR/BRANCH/BT） |
| RMFrameLowering.cpp | 帧槽 ld/st 偏移缩放与超范围物化（imm12×8） |

## 2. 生成器（替换 utils/gen-rm-instrs.mjs）

输入 RM-Test-Vectors-v13-full.csv，输出：
- RMInstrInfo.td：每条指令一个 def，字段（opcode 数值、operands、格式类、isBranch/isCall/isReturn/isTerminator 标志、汇编字符串）；
- 汇编器匹配表（可选：直接生成 AsmMatcher 的 mnemonic 列表）；
- 校验：td 中每条的 InstBits 与 CSV encoding 一致（生成时断言）。

字段映射：
- class 0/1 → R3 格式（flags2 = FP fmt；整数 flags=0）；
- class 2 → I / CSEL / CSELI / CMOV（由 format 列）；
- class 3 → LOAD / STORE（funct 0-7 / 8-12，imm12 缩放）；
- class 4 → CSR / SYS / U；
- class 5 → B2（条件）、B1（零比较）、BT（位测试）——编码同属 class 5，格式类可共用 BRANCH 格式 + funct 决定语义；
- class 6 → JAL / JALR。

## 3. MC 层验收（M1）

1. llvm-mc 汇编 RM-Test-Vectors-v13.csv 全部 300 条 → 0x%08x 与 CSV 完全一致（新 check-encodings.py）；
2. llvm-mc -disassemble 300 条往返一致（新 check-roundtrip.py）；
3. 越界/非法编码报错（bit0=1 的 64 位空间、保留 funct、偏移超范围）；
4. 伪指令（bgt 系列、j/call/jr/ret、li、fld 别名）经 AsmParser 展开后与参考编码一致。

## 4. 验收命令（可复现）

```powershell
# 生成 td
node RM-Tools/utils/gen-rm-instrs-v13.mjs
# 复制到 WSL target 目录后构建
wsl -e bash -lc 'cd /home/milo/rvv-alt/llvm-project/build-rm && make -j18 llvm-mc llc'
# 编码/往返检查（新脚本，读 RM-Test-Vectors-v13.csv）
python3 /mnt/d/dsh_workspace/_tools/check-encodings-v13.py
python3 /mnt/d/dsh_workspace/_tools/check-roundtrip-v13.py
```

## 5. 后续（M2+）

- CodeGen：ISel/FrameLowering 适配新编码（JAL/JALR/BRANCH 常量、偏移缩放、li 序列）；
- 回归：run-llc-add/branch/mem/loop/call 五个端到端用例；
- 上一轮遗留：caller epilogue（ra 恢复）未生成问题在编码迁移后重查。
