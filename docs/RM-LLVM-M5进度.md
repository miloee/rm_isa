# RM LLVM M5 进度：DWARF 调试信息（2026-12-03 夜首轮）

## 目标
M5：DWARF 调试信息 + 差分测试 + 生产化。首轮完成 DWARF 基础链路。

## 实现

| 位置 | 改动 |
|---|---|
| `RMRegisterInfo.td` | `DwarfRegNum<[i]>` 给 R0–R63（统一寄存器 1:1 映射到 DWARF 寄存器号）；`DwarfRegAlias` 给 F#N/C#N 与 sp/ra（同一物理寄存器，不重复编号） |
| `RMMCAsmInfo.cpp` | `SupportsDebugInformation = true`（否则 AsmPrinter 不创建 DwarfDebug） |
| `RMISelDAGToDAG.cpp` | 新增 `SIGN_EXTEND_INREG`（C 的 signext 参数）与 `TRUNCATE`（C 显式窄化）选择：slli/srai 或 slli/srli 组合；C 前端 IR 因此可直接编译 |
| `M5/apply-dwarf-relocs.py` | 给 `llvm/lib/Object/RelocationResolver.cpp` 加 RM 解析器（R_RM_32/64/PCREL_*/ADDR），dwarfdump/objcopy 可解 `.debug_*` 中的重定位 |
| 构建脚本 | `build-rm-lld.sh` / `build-official-23.1.7.sh` 自动应用 M5 补丁 |

## 验收（官方 LLVM 23.1.7）

`bash _tools/m5-dwarf-accept.sh`：
- `.debug_abbrev/.debug_info/.debug_str_offsets/.debug_str/.debug_addr/.debug_line/.debug_line_str` 全部生成；
- `llvm-dwarfdump --verify` → **No errors.**（一个 file_names 重复的 warning）；
- DWARF v5 CU（DW_UT_compile，addr_size=4），producer/lang/name/comp_dir/low_pc/high_pc 正常；
- 子程序 `add`/`main`：DW_AT_low_pc、DW_AT_frame_base `DW_OP_reg18 R18`、参数/局部变量名与类型；
- 行表：RM 代码地址 ↔ 源码行映射正确（0x0→line2，0xc→line3 prologue_end …）。

`bash _tools/m5-c-e2e.sh`：C 源码 → clang 通用 IR(-g) → LLVM 23.1.7 `llc -mtriple=rm -filetype=obj` → `ld.lld -m elf64rm` → **spike-rm 执行 main 返回 r21=6**（add(1,2)=3 + 全局 g=3）。

## 剩余（M5 后续 / M6）

1. 参数位置：目前 -O0 下参数以 fbreg 栈槽描述（合法），后续可补 entry-block 的 DBG_VALUE 让 -O0 参数直接描述寄存器；
2. `.debug_frame`/CFI（异常与栈回溯）、DWARF 版本选择开关；
3. 差分测试生产化：C 程序级 rmsim vs spike-rm 随机/基准对比；
4. M6：Linux 用户态（HTIF syscall 完整、ELF 动态加载、musl/libc、系统调用 ABI）。
