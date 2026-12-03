# RM 完整 LLVM 后端 —— M4（ELF 重定位 + lld 链接）进度

> 日期：2026-12-03　记录：m4-elf 子代理
> 结论先说：**RM 已是能产出标准 ELF 目标文件、并由新建的 ld.lld RM 目标链接成
> 静态 ELF 可执行文件的 target**：`llc -mtriple=rm -filetype=obj` 对全局数组访问、
> 外部函数调用、全局指针初始化分别产生 `R_RM_PCREL_ADDR` / `R_RM_PCREL_21` /
> `R_RM_64` 重定位；`ld.lld` 新增 RM 目标后可用 `-m elf64rm`（或直接从输入
> 文件的 EM_RM 推断）链接出 `e_machine=0x4D52`、带正常 PT_LOAD 与入口的 ET_EXEC。

---

## 一、交付内容

| 项 | 内容 |
|---|---|
| ELF 机器号 | `EM_RM = 0x4D52`（自定义未分配值；llvm/BinaryFormat/ELF.h） |
| ELF 形状 | **ELF64、小端、RELA 重定位**（与现有 DataLayout `e-m:e-p:64:64`、64 位统一寄存器一致；isRela 在 lld 中为 EM_RM 打开） |
| 重定位类型 | `llvm/BinaryFormat/ELFRelocs/RM.def`（注册进 `llvm/lib/Object/ELF.cpp`，llvm-readobj 可打印名字） |
| 目标文件 | `RMELFObjectWriter` 映射 fixup→R_RM_*；`RMAsmBackend` 负责本地可解析 fixup 与常量数据 |
| 符号物化 | CodeGen 的 GlobalAddress → `LA_CG` 伪指令 → `auipc + 3×addi`（16 字节，1 个重定位） |
| 汇编器 | `la rd, symbol` 伪指令（同样展开为 4 条指令）；`auipc/lu12i rd, symbol` 也直接产生地址重定位 |
| lld | `lld/ELF/Arch/RM.cpp` 新 target：R_PC/R_ABS 表达式与 8 种重定位 apply；Driver.cpp 增加 `elf64rm` emulation 与 RELA；Target.cpp 分发 EM_RM |
| 验收脚本 | `_tools/check-elf-v13.py`、`_tools/check-link-v13.sh` |

## 二、重定位类型（RM.def）

| 值 | 名称 | 语义/补丁位置 |
|---|---|---|
| 0 | R_RM_NONE | 无 |
| 1 | R_RM_PCREL_12 | BRANCH/BT off12[15:4] = (S+A-P)/4（±8KB） |
| 2 | R_RM_PCREL_21 | JAL off21[24:4] = (S+A-P)/4（±4MB） |
| 3 | R_RM_PCREL_15 | JALR imm15[18:4] = S+A-P（已定义，暂未由编译器产生） |
| 4 | R_RM_32 | 绝对 32 位数据（.word） |
| 5 | R_RM_64 | 绝对 64 位数据（.quad） |
| 6 | R_RM_ADDR | 绝对地址物化：lu12i + 3×addi（16 字节，见下） |
| 7 | R_RM_PCREL_ADDR | PC 相对地址物化：auipc + 3×addi（16 字节，见下） |

## 三、地址物化约定（为什么是 16 字节 / 1 个重定位）

RM 的 I-ALU 立即数只有 11 位（有符号），而 lu12i/auipc 的 18 位立即数左移 12 位，
因此一个完整地址需要“页 + 低 12 位”两部分；低 12 位又放不进一个 11 位立即数。
后端固定生成如下 4 条指令（编译器与汇编器 la 都走这条路径，顺序紧邻）：

    auipc rd, hi              # R_RM_PCREL_ADDR 挂在这条上
    addi  rd, rd, lo1
    addi  rd, rd, lo2
    addi  rd, rd, lo3

链接器按一个 16 字节序列处理该重定位：

    V  = S + A        (R_RM_ADDR) 或 S + A - P (R_RM_PCREL_ADDR, P=auipc 地址)
    hi = (V + 2048) >> 12        (18 位有符号，写入第 1 条 imm18[21:4])
    lo = V - (hi << 12) ∈ [-2048, 2047]
    lo1 = lo/3, lo2 = (lo-lo1)/2, lo3 = lo-lo1-lo2   (各自在 [-683,683]，写入
                                                      后续 3 条 addi imm11[14:4],
                                                      偏移 +4/+8/+12)

选择 **PC 相对**（auipc）而不是绝对（lu12i）作为默认，是为了让可执行文件可以
放在任意基址（例如 Spike 常见的 0x80000000）；lu12i + R_RM_ADDR 仍然支持，
但只覆盖 ±512MB 的绝对地址范围。

已知约束：该重定位按 16 字节原地补丁，因此这 4 条指令之间不能插入其它指令；
后端用一条 CodeGen 伪指令 LA_CG（Size=16）在 AsmPrinter 里展开，汇编器 la 也按
同样顺序发射，保证紧邻。

## 四、复现命令

```bash
# 1) 同步 RM target + 打 LLVM/lld 补丁 + 配置（含 lld）并编译
bash /mnt/d/dsh_workspace/llvm-target/RM-mc/build-rm-lld.sh
# 产物：/home/milo/rvv-alt/llvm-project/build-rm/bin/{llvm-mc,llc,
#       llvm-readobj,llvm-objdump,llvm-objcopy,ld.lld}

# 2) M1 回归（编码/往返）
python3 /mnt/d/dsh_workspace/_tools/check-encodings-v13.py
python3 /mnt/d/dsh_workspace/_tools/check-roundtrip-v13.py

# 3) M4 目标文件/重定位检查
python3 /mnt/d/dsh_workspace/_tools/check-elf-v13.py

# 4) M4 lld 链接检查（含 readobj/objdump 输出与 rmsim 执行证明）
bash /mnt/d/dsh_workspace/_tools/check-link-v13.sh
```

## 五、设计决策记录

1. **ELF64 而非 ELF32**：现有 Triple/DataLayout 是 64 位指针（p:64:64、GPR 承载
   i64），对象 writer 在 M1 就按 Is64Bit=true 生成；M4 保持一致，重定位格式用
   RELA。lld 的 -m 名字因此定为 **elf64rm**（对应 elf64lriscv 的风格）。
   若未来把 ABI 改成 32 位指针，需要同时改 DataLayout 与 writer。
2. **lld 不改公共框架**：只改 Driver 的 emulation 表 / getIsRela、Target 的
   setTarget 分发、CMake 源列表，加一个 Arch/RM.cpp（约 180 行），与 AVR/
   Hexagon 这类“最小静态 target”同构；不涉及 GOT/PLT/动态链接。
3. **不改 llvm-mc 既有编码路径**：地址物化指令复用现有 AUIPC/LU12I/ADDI 编码，
   唯一改动是 uimm18 操作数的 EncoderMethod（表达式→地址重定位），由生成器
   utils/gen-rm-instrs.mjs 产出，重新生成的 300 条编码定义与 CSV 仍逐位一致。
4. **地址重定位按“序列”而不是“字段”**：RM 的 11 位立即数放不下 12 位残差，
   与其定义 4 个互相依赖的重定位（且需要记住 auipc 地址），不如让链接器一次
   补丁 16 字节；代价是这 4 条指令必须紧邻（由 LA_CG 伪指令 + la 展开保证）。

## 六、源码清单

workspace（源码真相，提交在 D:/dsh_workspace）：

- llvm-target/RM-mc/MCTargetDesc/RMFixupKinds.h（新增 abs_addr/pcrel_addr）
- llvm-target/RM-mc/MCTargetDesc/RMELFObjectWriter.cpp（fixup→R_RM_*，RELA）
- llvm-target/RM-mc/MCTargetDesc/RMAsmBackend.cpp（本地 fixup 补丁/数据补丁）
- llvm-target/RM-mc/MCTargetDesc/RMMCCodeEmitter.cpp（getUImm18 地址 fixup）
- llvm-target/RM-mc/RMRelocInstrInfo.td（LA_CG / LA / ptraddr）
- llvm-target/RM-mc/RM.td（include 新 td）
- llvm-target/RM-mc/utils/gen-rm-instrs.mjs（uimm18 EncoderMethod）
- llvm-target/RM-mc/AsmParser/RMAsmParser.cpp（la 伪指令展开）
- llvm-target/RM-mc/CodeGen/{RMISel.td,RMISelLowering.cpp,RMISelDAGToDAG.cpp,
  RMAsmPrinter.cpp,RMAsmPrinter.h,RMMCInstLower.cpp}
- llvm-target/RM-mc/CodeGen/CMakeLists.txt（RMAsmPrinter 位于 target 根目录）
- llvm-target/RM-mc/M4/ELFRelocs/RM.def（安装到 llvm/include/...）
- llvm-target/RM-mc/M4/lld/ELF/Arch/RM.cpp（安装到 lld/ELF/Arch/）
- llvm-target/RM-mc/M4/apply-llvm-m4.py（ELF.h/ELF.cpp/lld 的小补丁）
- llvm-target/RM-mc/build-rm-lld.sh（安装+配置+编译）
- _tools/check-elf-v13.py、_tools/check-link-v13.sh

## 七、已知缺口 / 后续

- 地址物化重定位依赖“auipc/lu12i + 3×addi 紧邻”这一 ABI 约定：不支持链接器
  在中间插入指令、拆分或做 relaxation；写汇编时不要手写半截序列（请用 la）。
- 只有静态链接：无 GOT/PLT/TLS/PIE、无动态重定位、无 .eh_frame/异常表；
  R_RM_32/R_RM_64 只用于数据字。
- R_RM_PCREL_15 只是分配了编号，编译器暂不产生（JALR 用寄存器基址）。
- 1/2 字节符号数据重定位不支持（会报错）。
- 绝对地址（lu12i + R_RM_ADDR）范围 ±512MB，只适合低地址镜像；推荐一律用 la。
- DWARF 段的重定位（M5）尚未覆盖，调试信息可能无法链接。
- Spike 侧的 ELF 装载由 spike-rm 子代理实现；本里程碑只保证 ELF 结构/入口/
  PT_LOAD 正常，rmsim 上的扁平镜像执行属于附加验证。
