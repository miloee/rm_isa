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

## M5 第二轮：C 级差分套件（7/7 PASS）

`bash _tools/m5-c-suite.sh`：7 个 C 程序（算术+除余、循环、全局数组、指针取址/解引用、递归 fib、switch、FP 混合）经
clang 通用 IR → 官方 LLVM 23.1.7 `llc -mtriple=rm -filetype=obj` → `ld.lld -m elf64rm` → `spike-rm` 执行，
返回值与原生 gcc 运行结果**逐项一致（PASS 7/7）**。

过程中修复的三类真实编译器缺陷：

1. **调用破坏寄存器缺失**：`BL` 伪指令只有 `Defs=[R16]`，寄存器分配器不知道跨调用其它寄存器会被破坏，
   导致递归 fib(n-2) 用了调用前的陈旧常量 → 结果错误（fib(10)=512）。
   修复：`BL` 的 `Defs` 列出除 `r16(ra)/r18(sp)` 外的全部寄存器（62 个），跨调用活跃值会被正确保存。
2. **除法/取余未选择**：`sdiv/srem/udiv/urem` 落到默认分支，release 构建里 `llvm_unreachable` 是 UB → llc 自旋/刷屏。
   修复：选择到 RM 的 `div/divu/rem/remu`；并把默认分支改为 `report_fatal_error`（立刻暴露而不是挂死）。
3. **取局部变量地址（FrameIndex 作为值）未选择**：`int *p = &x` 需要把 FrameIndex 物化成地址。
   修复：`ADDI rd, R18, targetframeindex`。

## M5 第三轮：-O1/-O2 生产化（2026-12-04 凌晨）

M5 之前只在 `-O0`（FastRA）验证；本轮补齐 `-O2` 并修复一批真实缺陷：

1. **BL 调用不是终止指令**：伪指令误标 `isTerminator/isBarrier`，-O2 下调用后的返回值 COPY、恢复栈等被排到终止符之后，RA/调度破坏。
2. **调用破坏寄存器**：`jal r16` 会写链接寄存器，r16 必须视为调用破坏（BL Defs 加上 R16；CSR 只保留 sp）；此前 RA 把跨调用值留在 r16，fib 递归返回的就是返回地址。
3. **SP/RA 别名重复寄存器**：`SP`/`RA` 与 `R18`/`R16` 是不同寄存器 ID，却被放进 GPR 可分配类且 `getReservedRegs` 只管 R18 → -O2 把 sp 当普通值写（`mv sp, ...`）。GPR 只保留唯一规范寄存器 R0–R63。
4. **live-in 缺失**：入口参数/ra/sp 没有 live-in 定义，-O2 机器码校验报 undefined physical register；改为参数用 live-in 虚拟寄存器，prologue 里给入口块加 R18/R16 live-in。
5. **RET 必须 use r21**：否则返回值的物理寄存器 COPY 被当死代码删掉（-O2 返回值丢失）。
6. **条件选择**：`SELECT/SELECT_CC` 自定义下降为无分支位掩码序列（`mask=0-cond; fv^((tv^fv)&mask)`），整数比较 SETCC 用 slt/sltu/seqz/snez；FP 比较/分支补齐无序条件；这样 switch/?: 等常见 C 结构在 -O2 可用。
7. **TargetFrameIndex**：它只能作为机器指令的 frameindex 操作数（0 个操作数），选择器应标记跳过而不是读操作数（此前 -O2 直接段错误）。
8. **截断存储**：i8/i16 截断存储此前被静默丢弃，sb/sh 天然截断即可。
9. **跳转表（switch）**：为 `BR_JT`/`ISD::JumpTable` 实现选择器下降（表地址 LA_CG、索引 ×4、`lw` 符号扩展相对偏移、`jalr r0, r0, 0` 间接跳转），并在函数所在代码段发出 4 字节“相对表基址”的标签差表项（`.word .LBB - .LJTI`，同段标签差由汇编器折叠为常量，无需跨段重定位）；`ISD::JumpTable` 选择时强制发出各目标块的标签（`setLabelMustBeEmitted`）。

```
bash _tools/m5-jumpswitch.sh   # t9_switch：-O2 生成 BR_JT（lw + jalr + .LJTI），rmsim 结果 == 原生 gcc
```

### 验收

```
bash _tools/m5-c-suite-opt.sh     # C 差分套件 -O2: PASS=8 FAIL=0（含 select/FP select）
bash _tools/m5-c-suite.sh         # -O0 同样 PASS=8
```

-O2 下也跑了 `-verify-machineinstrs`；M1–M4、M6 全部回归通过。

-O2 变参缺口（已修复，2026-12-04 凌晨第二轮）：`mix_vararg` 曾得到 1145（期望 1157，差 12），
双模拟器一致。根因：DAG 的 store-to-load 转发把 `va_start` 写入的游标 `%3` 变成保存区
`FrameIndex(slot0)` 地址，于是 `c = va_arg(ap,int)` 的地址 `%8 = %3 + 24` 被选择器折叠成
"FrameIndex + 24"，而旧的 FrameIndex 分支只把帧索引放进访存立即数域、**丢掉了 +24**，
c 又读回 slot0（a 的槽）。修复（`RMISelDAGToDAG.cpp` 新增 `MaterializeMemOperands`）：
FrameIndex 带非零偏移时先 `addi rt, r18, %frameindex` 物化对象地址、再把偏移放进立即数域；
偏移超出立即数范围或不是访问宽度整数倍时退化为"物化常量 + add"，绝不丢偏移。
验收：`_tools/m6-varargs.sh`（-O0）与 `_tools/m6-varargs-opt.sh`（-O2）均 PASS
（rmsim == spike-rm == 期望文本），C 套件 -O0/-O2 各 8/8、M6 8/8、M1/M4 全绿。
附带修复（上一轮）：i32 的 SEXTLOAD 必须选 `lw`（符号扩展）而不是 `lwu`，否则
`va_arg(ap,int)` 的负数、有符号 int 读取会错。跳转表仍未实现。

## M5 第四轮：调用帧信息 CFI / .eh_frame（2026-12-04 凌晨）

补齐 M5 的“调试信息”另一半：**栈回溯/异常所需的 .eh_frame**。

实现要点：

1. `RMMCAsmInfo::ExceptionsType = DwarfCFI`，并在 `RMTargetMachine` 构造后再设一次（`initAsmInfo()` 会用 `TargetOptions::ExceptionModel`（默认 None）覆盖构造函数的设置；这是本轮踩到的坑）。
2. `RMFrameLowering` 在序言发 `CFI_INSTRUCTION`：`def_cfa_offset StackSize`、`def_cfa_register r18`、`offset r16, -StackSize`；尾声发 `restore r16`。
3. CIE 的 `return_address_register` 来自 MC 层 `MCRegisterInfo::getRARegister()`，而 `RMMCTargetDesc.cpp` 里 `InitRMMCRegisterInfo(X, /*RA=*/RM::R0)` 把 RA 传成了 r0 → CIE 写成 0；改为 `RM::R16` 后 CIE 正确写 16。
4. 新增重定位 **`R_RM_PCREL_32 = 8`**：`.eh_frame` 的 pcrel 编码需要 32 位 PC-relative 数据重定位；`RMELFObjectWriter`（`FK_Data_4` PCRel）、lld（`R_PC` + 32 位写入）、`RelocationResolver`（readobj/dwarfdump 解析）三处同步支持。

### 验收

```bash
bash _tools/m5-cfi-accept.sh
#  .eh_frame + .rela.eh_frame 生成；CIE: return_address_register = 16 (r16)；
#  FDE: DW_CFA_def_cfa_register reg18 / DW_CFA_offset reg16；链接后 spike 运行 fib(10)=55；
#  RESULT: PASS (eh_frame CFI emitted, linked and runs correctly)
```

说明：是否生成 `.eh_frame` 遵循 LLVM 规则——函数/模块带 `uwtable`（clang `-funwind-tables`/`-fexceptions`）时才发；普通 C 代码不加该选项不生成（与主流目标一致）。

## M5 第六轮：rotate/间接调用补齐（C 差分 13/13）

扩充 C 差分套件到 13 个程序（新增 t10_struct 结构体传值/数组、t11_bits 位运算/rotate、t12_fpmath 浮点混合、t13_indirect 函数指针），-O0/-O2 都 13/13 PASS，并补齐两个真实 CodeGen 缺口：

1. **`ISD::ROTL/ROTR`**：选择到 ISA 的 `rol/ror`（此前 t11 的 rotate 直接 cannot select）。
2. **间接调用（函数指针）**：新增 `CALLR` 伪指令（`jalr r16, rs, 0`，isCall + 调用破坏列表）；选择器按 callee 是否为符号决定 `BL` 还是 `CALLR`；`RMMCInstLower` 展开 CALLR。此前间接调用会退化成 `jal r16, r0`（寄存器操作数被当符号）→ 跑飞。

（过程中还修正了 `RMInstrFormats.td` 里 `let isCall/Defs ... in` 的作用域：新增 CALLR 时误让 BL 落在作用域外，调用破坏列表失效。）

## M5 第七轮：真实基准 Dhrystone 经 llc -O2（2026-12-04 凌晨）

把 Dhrystone（`benchmarks/dhrystone` 的 dhry_pack_1/2 通用 IR）用官方 llc -O2 编译，链接最小运行库后在两个模拟器上运行：

- 运行库 `_tools/m5-bench-runtime.c`：变参 `printf`（%d/%u/%x/%s/%c/%f/宽度/补零）、`scanf` 桩（固定 300 runs 使输出确定）、memcpy/memset/strcpy/strcmp/malloc/times/clock/exit，输出走 `rm_write` 系统调用；
- 验收 `_tools/m5-dhrystone-llc.sh`：
  ```
  spike rc=0 bytes=1722  rmsim rc=0 bytes=1722   # 输出逐字节一致
  Dhrystone Benchmark, Version 2.0 (Language: C)
  Int_Glob:            5 / should be:   5
  RESULT: PASS (Dhrystone through llc -O2, spike-rm == rmsim, self-checks ok)
  ```

这验证了 llc -O2 在约 10KB 的真实 C 程序（结构体赋值、指针、字符串、浮点、函数调用）上生成正确代码。

## M5 第八轮：CoreMark 经 llc -O2 + **r16 保留 bug 修复**（2026-12-04 凌晨）

CoreMark（5 个 core_*.c + port_me，clang 通用 IR → 官方 llc -O2 → lld → 双模拟器）跑出：

```
seedcrc          : 0x4eaf
[0]crclist       : 0x6a79
[0]crcmatrix     : 0x5608
[0]crcstate      : 0xe5a4
Correct operation validated.
spike rc=0 bytes=547  rmsim rc=0 bytes=547   # 输出逐字节一致
```

### 过程中发现并修复的严重后端 bug

CoreMark 最初在 `core_init_matrix` 返回时跳到垃圾地址（`jalr r0, r16, 0` 时 r16=0x62）。根因：

- **r16 = ra 没有从可分配寄存器里排除**。只有“有调用”的函数才会在序言保存 ra；叶子函数不保存，
  但寄存器分配器仍可把任意虚拟寄存器分配到 r16 当临时寄存器 → **覆盖函数返回地址**，返回时跳飞。
- 修复：`RMRegisterInfo::getReservedRegs` 同时保留 `R16`（ra）与 `R18`（sp）。
  这样 r16 只作为链接/返回地址寄存器，函数内的跨调用保存仍由 frame lowering 负责。

该 bug 在之前的小测试里不易触发（叶子函数恰好没用到 r16），CoreMark 的 `core_init_matrix` 触发。
修复后：C 差分 13/13×2、M6 8/8、M1/M4/DWARF/CFI/跳转表/Dhrystone 全部保持通过。

## M5 第九轮：指令步数视角的代码质量测量（2026-12-04 凌晨）

用模拟器 `--stats` 的 retired steps 作为确定性性能指标（同一程序、同一输入，步数可复现）：

| 程序 | -O0 steps | -O2 steps | 说明 |
|---|---|---|---|
| Dhrystone（300 runs） | 475,430 | **317,027** | -O2 减少约 33% 指令 |
| CoreMark（10 iter） | （见下） | **2,524,514** | -O2 版本 CRC 全部正确 |

脚本 `_tools/m5-bench-steps.sh`。

### 追加修复：大栈帧的 sp 调整立即数（CoreMark -O0 崩溃根因）

CoreMark 用 `-O0` 编译时在 `core_bench_list` 返回后 sp 漂移 +0x380、随后 `lhu` 读到坏指针。根因：

1. `RMFrameLowering` 的 `adjustSP` 误以为 `addi` 立即数是 **12 位**（[-2048,2047]），实际 ISA 是 **11 位有符号**（[-1024,1023]）。
   帧大小 1280 时 `addi sp, sp, -1280` 被编码成 `+768`（-1280 & 0x7FF = 0x300 = 768 按无符号解释）→ 栈帧错位、返回地址/局部变量互相覆盖。
2. 大偏移路径 `lu12i + add` 的 lu12i 直接放 Amount（未取 hi）、且残余 lo 可能超出 11 位 → 常量物化错误。

修复：`adjustSP` 的 adDi 范围改为 [-1024,1023]；大偏移用 `lu12i hi + 若干 addi 块（±1023/±1024）` 物化常量再 `add`。

修复后：**CoreMark -O0 也完全正确**（CRC 全部一致，且 -O0 与 -O2 输出逐字节相同）：

```
spike rc=0 / rmsim rc=0，seedcrc 0x4eaf、crclist 0x6a79、crcmatrix 0x5608、crcstate 0xe5a4
RESULT: PASS (CoreMark via llc -O0 and -O2: both match rmsim, all CRCs validated, outputs identical)
```

修正后的基准步数：

| 程序 | -O0 steps | -O2 steps |
|---|---|---|
| Dhrystone（300 runs） | 475,802 | **317,027**（-33.4%） |
| CoreMark（10 iter） | 3,568,678 | **2,524,514**（-29.3%） |

（`-O0` 与 `-O2` 的 CoreMark 数值不同属正常：优化改变了指令数，CRC 结果一致。）

## M5 第十一轮：LINPACK（浮点密集基准）经 llc -O2（2026-12-04 凌晨）

LINPACK（`benchmarks/linpack/port_rm/linpack_rm.c`，double 精度、大量 FP 运算）经 clang 通用 IR → 官方 llc -O2 → lld → 双模拟器：

```
LINPACK benchmark, Double precision.
check: info=0 norm=1.945618 b0=1.000000 b1=1.000000 bN=1.000000
spike rc=0 bytes=366  rmsim rc=0 bytes=366
RESULT: PASS (LINPACK via llc -O2: spike-rm == rmsim, norm=1.945618)
```

`norm=1.945618` 与之前 rmcc 黄金结果一致；这是浮点 lowering（统一寄存器 + f64 运算/转换/比较）在真实数值程序上的验证。

顺带修复：选择器缺 `ISD::FREEZE`（LLVM 优化的 freeze 节点）→ 直接透传操作数（对确定性标量运算无额外语义）。运行库 printf 增加 `%.Nf` 精度支持（LINPACK 用 `%.6f`/`%6.2f`/`%9.3f`）。

## M5 第十二轮：随机 C 程序差分测试（2026-12-04 凌晨）

新增 `_tools/m5-random-diff.py`：确定性种子生成自包含 C 程序（64 位整数/无符号算术、rotate、除/余、循环、分支、栈数组、少量 double、静态函数调用），
每个程序分别经 **llc -O0 与 -O2** 编译 → `ld.lld -m elf64rm` → spike-rm 运行，退出码与原生 gcc 比较。

```
python3 _tools/m5-random-diff.py 60 20261204   → PASS=60 FAIL=0
bash _tools/m5-random-diff-multi.sh            → 4 个种子 × 20 = PASS=80 FAIL=0
```

合计 **140/140 随机程序在 -O0 与 -O2 下均与原生 gcc 结果一致**。

（首轮跑出 9 个“失败”经排查是生成器的数组越界 UB 写坏了原生程序栈——修正生成器使索引与数组尺寸一致后全部通过；这不是后端 bug。）

## M5 第十三轮：随机差分包扩展（2026-12-04 凌晨）

随机 C 生成器扩展覆盖：

- **10 参数函数**（前 8 个寄存器 + 2 个栈参数，验证栈参数 ABI）；
- **结构体指针**读写与跨函数传递；
- **double 循环/分支/比较**（如 `if (d > 1000.0)`）与 double→整数转换；
- 数组指针遍历、rotate、除余混合。

新增固定回归用例：`t15_stackargs`（10 参数求和）、`t16_fpmix`（double 循环+分支+类型转换），C 差分套件 **16/16**（-O0/-O2）。

结果：
```
python3 _tools/m5-random-diff.py 40 777        → PASS=40 FAIL=0
bash _tools/m5-random-diff-multi.sh            → 4 seeds × 30 = PASS=120 FAIL=0
```
本轮扩展后的随机程序 **160/160** 全部与原生 gcc 一致（-O0 与 -O2 各自比较）。

期间发现并绕过的**测试生成器 UB**：数组只初始化前 n 个元素但被按更大长度读取（未初始化读）→ 与编译器优化相关的不确定结果；生成器改为全零初始化并约束读取长度。

### 新发现的已知 ABI 缺口

结构体**按值传递/返回**（含 sret 隐藏返回指针）目前不支持：llc 会在 `TargetLowering::LowerCallTo` 崩溃。当前 libc/基准只用结构体指针，不受影响；记为待办（需要为 CC_RM 增加按值聚合的拆分/内存传递规则）。

## M5 第十四轮：结构体按值传递/返回（sret）ABI（2026-12-04 凌晨）

上一轮记录的 ABI 缺口（结构体按值传递/返回会崩溃）已修复：

- 新增 **`RetCC_RM`**：返回值与参数同一组寄存器，按顺序使用 **r21, r22, …**；
- `LowerReturn`：用 `CCState::AnalyzeReturn` 得到每个返回部分的寄存器，依次 `CopyToReg`（支持 {i64,i64} / {f64,f64} 等多值返回）；
- `LowerCall`：用 `AnalyzeCallResult` 按同样顺序从 r21, r22, … `CopyFromReg` 取回多个返回值。

clang 对 `{i64,i64}` 的按值返回会在 IR 里表示成 `[2 x i64]`（返回值 2 个标量），超过 16 字节的结构体则走 **sret 隐藏指针**——两种路径都已支持。

新增 `t17_structabi.c`：结构体按值传参、按值返回（2×i64）、3×u64（sret）、2×double（{f64,f64} 返回）混合，C 差分套件 **17/17**（-O0/-O2）。

随机生成器也重新启用结构体按值传递/返回，扩展后的随机程序 **160/160** 依旧全部与原生 gcc 一致。

（t17 首版曾因 `(unsigned long)负double` 的 UB 导致 gcc -O2 结果不同，已改为保证非负的转换。）

## M5 第十五轮：全优化级别矩阵（2026-12-04 凌晨）

把 C 差分套件参数化（`CSUITE_OPT`，llc 只接受 O0–O3，`-Os` 的 IR 用 llc -O2 生成），矩阵结果：

| 级别 | C 差分 |
|---|---|
| -O0 | 17/17 PASS |
| -O1 | **17/17 PASS** |
| -O2 | 17/17 PASS |
| -O3 | **17/17 PASS** |
| -Os | **17/17 PASS** |

随机 C 差分也支持 `RANDOM_OPTS` 指定优化级别：`RANDOM_OPTS=O1,O3` 下 30/30 PASS。

这覆盖了 LLVM 优化管线的不同阶段（含 -O3 的 loop/instcombine 等会引入 freeze 等节点），是后端稳健性的额外证据。

## M5 第十六轮：基准的全优化级别矩阵（2026-12-04 凌晨）

CoreMark 验收脚本支持 `CM_LEVELS`（任意多个级别），LINPACK 支持 `LP_OPT`，一次矩阵结果：

| 基准 | -O0 | -O1 | -O2 | -O3 |
|---|---|---|---|---|
| CoreMark（10 iter） | PASS（CRC 全对） | PASS | PASS | PASS |
| CoreMark 输出 | 各级别与 rmsim 逐字节一致，且四个级别之间输出完全相同 | | | |
| LINPACK norm | 1.945618 | 1.945618 | 1.945618 | 1.945618 |

指令步数（确定性性能指标，`_tools/bench-steps-matrix.sh`）：

| CoreMark 10 iter | -O0 | -O1 | -O2 | -O3 |
|---|---|---|---|---|
| simulated steps | 3,569,115 | **2,524,951** | 2,524,951 | 2,524,951 |

即 -O1 起性能已到平台期（O2/O3 未再减少指令数）。

脚本：`_tools/m5-bench-levels.sh`（跑完 CoreMark 与 LINPACK 的 O0–O3 矩阵）。

## M5 第十七轮：C11 atomics lowering（2026-12-04 凌晨）

LLVM 此前对 RM 的 atomic 节点直接报 `cannot select`。本轮接入了标准 IR 展开路线：

1. `RMTargetMachine` 的 IR pass 管线加入 `createAtomicExpandLegacyPass()`（默认管线不会自动加，目标需显式添加）；
2. `RMTargetLowering` 声明 `setMaxAtomicSizeInBitsSupported(64)`、`setMinCmpXchgSizeInBits(32)`；
3. 四类 atomic 的展开策略返回 `AtomicExpansionKind::NotAtomic`：
   - atomic load/store → 普通 load/store（单核）
   - atomicrmw → load-op-store 序列
   - cmpxchg → load/cmp/store（含 expected 回写）

验证：`m6/atomictool.c`（fetch_add / load / store / cmpxchg）经 llc -O2 编译后在 rmsim 与 spike-rm 上输出与退出码完全一致（M6 第 17 项）。

注：这是**单核正确**实现；多核应改为 AMO/fence 直接 lowering 或 libatomic 调用（已记入 musl 评估文档）。

## M5 第十八轮：i64 atomic RMW 直接用 AMO 指令（2026-12-04 凌晨）

在上一轮 NotAtomic 展开的基础上，把 **i64 的常见 atomic RMW 直接选择到 ISA 的 AMO 指令**：

- `atomicrmw add/and/or/xor/min/max/umin/umax/xchg i64` → `amoadd.d / amoand.d / amoor.d / amoxor.d / amomin.d / amomax.d / amominu.d / amomaxu.d / amoswap.d`；
- i32 及其他宽度/操作（sub/nand 等）仍走 NotAtomic 展开（单核正确）；
- AMO 指令 def 补上 `mayLoad/mayStore`，选择器在 `Select()` 中为这些节点构造带 chain 的机器节点。

验证：`atomictool.c` 的 i64 fetch_add/and/or/xor/exchange 反汇编中可见 `amoadd.d / amoand.d / amoor.d / amoxor.d / amoswap.d`，且双模拟器输出一致。

## M5 第十九轮：atomic fence（2026-12-04 凌晨）

`__atomic_thread_fence` / `__atomic_signal_fence` 之前会触发 `cannot select node: ch = AtomicFence`。
修复：

- `FENCE`/`FENCE_I` 指令 def 加 `hasSideEffects = 1`（屏障，不能与周围内存操作重排）；
- 选择器新增 `ISD::ATOMIC_FENCE` case：构造带 chain 的 `FENCE` 机器节点。

验证：fence 测试程序反汇编中可见 `fence` 指令；atomictool 加入 `__atomic_thread_fence`/`__atomic_signal_fence` 后双模拟器输出仍一致。

## M5 第二十轮：全阶段一键验收入口（2026-12-04 凌晨）

新增 `_tools/accept-all.sh`：一条命令串起 M1–M6 的全部可复现验收（每个套件打印 PASS/FAIL 与耗时），

```
bash _tools/accept-all.sh          # 默认：M1 + M4 + M5 核心差分/调试信息/基准 + M6，约 18 秒
bash _tools/accept-all.sh --full   # 追加：C 套件全优化级别、随机差分多种子、基准多级别矩阵，约 47 秒

ACCEPTANCE: PASS=19 FAIL=0  elapsed=47s
ALL STAGES PASS
```

其中 M1 使用 v1.3.1 规范的 300 条向量（416 条旧向量集对应重做编码前的规范，已废弃）。

## 剩余（M5 后续 / M6）

1. 参数位置：目前 -O0 下参数以 fbreg 栈槽描述（合法），后续可补 entry-block 的 DBG_VALUE 让 -O0 参数直接描述寄存器；
2. `.debug_frame`/CFI（异常与栈回溯）、DWARF 版本选择开关；
3. 差分测试生产化：C 程序级 rmsim vs spike-rm 随机/基准对比；
4. M6：Linux 用户态（HTIF syscall 完整、ELF 动态加载、musl/libc、系统调用 ABI）。