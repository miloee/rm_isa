# RM 完整 LLVM 后端 —— M4（ELF 重定位 + lld 链接）进度

> 日期：2026-12-03　记录：m4-elf 子代理
> 结论：**RM 已能产出标准 ELF 目标文件，并由新建的 ld.lld RM 目标链接成静态
> ELF 可执行文件；链接产物已在本机 spike-rm 上实际执行（exit=42）。**
>
> - `llc -mtriple=rm -filetype=obj` 对全局数组访问 / 外部函数调用 / 全局指针
>   初始化分别产生 `R_RM_PCREL_ADDR` / `R_RM_PCREL_21` / `R_RM_64` 重定位；
> - `ld.lld` 新增 RM 目标，`-m elf64rm`（或由输入文件 EM_RM 推断）链接出
>   `e_machine=0x4D52`、ELF64 小端 ET_EXEC、带 PT_LOAD/入口的静态可执行文件；
> - `llvm-readobj` 显示 `Format: elf64-rm / Arch: rm`，`llvm-objdump -d` 可反汇编；
> - M1 回归保持 300/300 编码、300/300 往返、31/31 伪指令。

---

## 一、交付内容

| 项 | 内容 |
|---|---|
| ELF 机器号 | `EM_RM = 0xCD52`（0x8000+ 处理器特定区 + 'RM'；第三轮由 0x4D52 改来；llvm/BinaryFormat/ELF.h）；可执行/共享库 `e_flags = 0x301` |
| ELF 形状 | **ELF64、小端、RELA 重定位**（与现有 DataLayout `e-m:e-p:64:64`、64 位统一寄存器一致；lld 对 EM_RM 打开 isRela） |
| 重定位类型 | `llvm/BinaryFormat/ELFRelocs/RM.def`（注册进 `llvm/lib/Object/ELF.cpp`，llvm-readobj 可打印名字） |
| 目标文件 | `RMELFObjectWriter` 映射 fixup→R_RM_*；`RMAsmBackend` 负责本地可解析 fixup 与常量数据 |
| 符号物化 | CodeGen 的 GlobalAddress → `LA_CG` 伪指令 → `auipc + 3×addi`（16 字节，1 个重定位） |
| 汇编器 | `la rd, symbol` 伪指令（同样展开为 4 条指令）；`auipc/lu12i rd, symbol` 也直接产生地址重定位；新增 `.word/.dword/.half` 数据指令别名 |
| lld | `lld/ELF/Arch/RM.cpp` 新 target：R_PC/R_ABS 表达式与全部重定位 apply；Driver.cpp 增加 `elf64rm` emulation 与 RELA；Target.cpp 分发 EM_RM |
| 工具可见性 | `llvm/include/llvm/Object/ELFObjectFile.h` 增加 EM_RM → `Triple::rm` 与 `elf64-rm` 格式名，llvm-objdump 因此可反汇编 RM ELF |
| 验收脚本 | `_tools/check-elf-v13.py`、`_tools/check-link-v13.sh`（+ `_tools/check-linked-elf.py`） |
| Spike 验收样张 | `_tools/rm-m4-demo/make-demo.sh` → `out/demo.elf` |

## 二、重定位类型（RM.def）

| 值 | 名称 | 语义 / 补丁位置 |
|---|---|---|
| 0 | R_RM_NONE | 无 |
| 1 | R_RM_PCREL_12 | BRANCH/BT off12[15:4] = (S+A-P)/4（±8KB） |
| 2 | R_RM_PCREL_21 | JAL off21[24:4] = (S+A-P)/4（±4MB） |
| 3 | R_RM_PCREL_15 | JALR imm15[18:4] = S+A-P（已定义，编译器暂不产生） |
| 4 | R_RM_32 | 绝对 32 位数据（.word） |
| 5 | R_RM_64 | 绝对 64 位数据（.quad） |
| 6 | R_RM_ADDR | 绝对地址物化：lu12i + 3×addi（16 字节） |
| 7 | R_RM_PCREL_ADDR | PC 相对地址物化：auipc + 3×addi（16 字节） |

## 三、地址物化约定（为什么是 16 字节 / 1 个重定位）

RM 的 I-ALU 立即数只有 11 位（有符号），lu12i/auipc 的 18 位立即数左移 12 位，
因此完整地址需要“页 + 低 12 位”；低 12 位放不进一个 11 位立即数。后端固定生成
如下 4 条紧邻指令（编译器与汇编器 la 都走这条路径）：

    auipc rd, hi              # R_RM_PCREL_ADDR 挂在这条上
    addi  rd, rd, lo1
    addi  rd, rd, lo2
    addi  rd, rd, lo3

链接器按一个 16 字节序列处理该重定位：

    V  = S + A        (R_RM_ADDR) 或 S + A - P (R_RM_PCREL_ADDR, P=auipc 地址)
    hi = (V + 2048) >> 12        (18 位有符号，写入第 1 条 imm18[21:4])
    lo = V - (hi << 12) ∈ [-2048, 2047]
    lo1 = lo/3, lo2 = (lo-lo1)/2, lo3 = lo-lo1-lo2   (各在 [-683,683]，写入
                                                      后续 3 条 addi imm11[14:4]，
                                                      偏移 +4/+8/+12)

默认用 **PC 相对**（auipc）而不是绝对（lu12i），使可执行文件可放在任意基址
（例如 Spike 的 0x80000000）；`lu12i + R_RM_ADDR` 仍支持，但只覆盖 ±512MB。

## 四、复现命令

```bash
# 1) 同步 RM target + 打 LLVM/lld 补丁 + 配置（含 lld）并编译
bash /mnt/d/dsh_workspace/llvm-target/RM-mc/build-rm-lld.sh
# 产物：/home/milo/rvv-alt/llvm-project/build-rm/bin/{llvm-mc,llc,
#       llvm-readobj,llvm-objdump,llvm-objcopy,ld.lld}

# 2) M1 回归（编码/往返/伪指令）
python3 /mnt/d/dsh_workspace/_tools/check-encodings-v13.py
python3 /mnt/d/dsh_workspace/_tools/check-roundtrip-v13.py
python3 /mnt/d/dsh_workspace/_tools/check-pseudo-v13.py

# 3) M4 目标文件/重定位检查
python3 /mnt/d/dsh_workspace/_tools/check-elf-v13.py

# 4) M4 lld 链接检查（readobj/objdump + rmsim 执行）
bash /mnt/d/dsh_workspace/_tools/check-link-v13.sh

# 5) 生成 spike-rm 用的样张 ELF
bash /mnt/d/dsh_workspace/_tools/rm-m4-demo/make-demo.sh
#   → _tools/rm-m4-demo/out/demo.elf（+ readobj.txt / objdump.txt）
#   spike: /home/milo/rvv-alt/riscv-isa-sim/riscv-isa-sim/build/rm-spike \
#          _tools/rm-m4-demo/out/demo.elf --dump-regs --stats   # exit=42
```

## 五、设计决策记录

1. **ELF64 而非 ELF32**：现有 Triple/DataLayout 是 64 位指针（p:64:64、GPR 承载
   i64），对象 writer 在 M1 就按 Is64Bit=true 生成；M4 保持一致，重定位格式用
   RELA。lld 的 -m 名字因此定为 **elf64rm**（对应 elf64lriscv 的风格）。
   若未来把 ABI 改成 32 位指针，需要同时改 DataLayout 与 writer。
2. **lld 不改公共框架**：只改 Driver 的 emulation 表 / getIsRela、Target 的
   setTarget 分发、CMake 源列表，加一个 Arch/RM.cpp（约 160 行），与 AVR/
   Hexagon 这类“最小静态 target”同构；不涉及 GOT/PLT/动态链接。
3. **不改 llvm-mc 既有编码路径**：地址物化指令复用现有 AUIPC/LU12I/ADDI 编码，
   唯一改动是 uimm18 操作数的 EncoderMethod（表达式→地址重定位），由生成器
   utils/gen-rm-instrs.mjs 产出；重新生成的 300 条编码定义与 CSV 仍逐位一致。
4. **地址重定位按“序列”而不是“字段”**：RM 的 11 位立即数放不下 12 位残差，
   与其定义 4 个互相依赖的重定位（且要记住 auipc 地址），不如让链接器一次补丁
   16 字节；代价是这 4 条指令必须紧邻（由 LA_CG 伪指令 + la 展开保证）。
5. **对象 writer 用 RELA**：ELF64 下 RELA 是常规选择，lld 直接读 r_addend；
   MCELFObjectWriter 在未解析时把字段置 0，链接器只做 16 字节原地补丁。

## 六、源码清单

workspace（源码真相，提交在 D:/dsh_workspace）：

- llvm-target/RM-mc/MCTargetDesc/RMFixupKinds.h（新增 abs_addr/pcrel_addr）
- llvm-target/RM-mc/MCTargetDesc/RMELFObjectWriter.cpp（fixup→R_RM_*，RELA）
- llvm-target/RM-mc/MCTargetDesc/RMAsmBackend.cpp（本地 fixup 补丁/数据补丁）
- llvm-target/RM-mc/MCTargetDesc/RMMCCodeEmitter.cpp（getUImm18 地址 fixup）
- llvm-target/RM-mc/MCTargetDesc/RMMCAsmInfo.cpp（.word/.half 指令名）
- llvm-target/RM-mc/RMRelocInstrInfo.td（LA_CG / LA / ptraddr）
- llvm-target/RM-mc/RM.td / RMISel.td（include 与 RMISD::ADDR）
- llvm-target/RM-mc/utils/gen-rm-instrs.mjs（uimm18 EncoderMethod）
- llvm-target/RM-mc/AsmParser/RMAsmParser.cpp（la 展开、数据指令别名）
- llvm-target/RM-mc/CodeGen/{RMISelLowering.cpp,RMISelDAGToDAG.cpp,
  RMAsmPrinter.cpp,RMAsmPrinter.h,RMMCInstLower.cpp,CMakeLists.txt}
- llvm-target/RM-mc/M4/ELFRelocs/RM.def（安装到 llvm/include/...）
- llvm-target/RM-mc/M4/lld/ELF/Arch/RM.cpp（安装到 lld/ELF/Arch/）
- llvm-target/RM-mc/M4/apply-llvm-m4.py（ELF.h/ELF.cpp/ELFObjectFile.h/lld 小补丁）
- llvm-target/RM-mc/build-rm-lld.sh（安装+配置+编译）
- _tools/check-elf-v13.py、_tools/check-link-v13.sh、_tools/check-linked-elf.py
- _tools/rm-m4-demo/make-demo.sh

## 七、验证结果（2026-12-03，最终构建后）

    $ python3 _tools/check-encodings-v13.py
    total: 300 pass: 300 mismatch: 0 unsupported/error: 0
    ALL 300/300 VECTORS PASS

    $ python3 _tools/check-roundtrip-v13.py
    total: 300 pass: 300 mnemonic-exact: 300 mismatch/error: 0
    ALL 300/300 ROUNDTRIP PASS

    $ python3 _tools/check-pseudo-v13.py
    pseudo/alias: 31/31 pass

    $ python3 _tools/check-elf-v13.py
    llc object: 3 relocations: R_RM_64, R_RM_PCREL_21, R_RM_PCREL_ADDR
    llvm-mc object: 8 relocations: R_RM_PCREL_ADDR, R_RM_PCREL_ADDR,
      R_RM_PCREL_ADDR, R_RM_ADDR, R_RM_PCREL_12, R_RM_PCREL_21,
      R_RM_32, R_RM_64
    ALL RM M4 ELF OBJECT CHECKS PASS

    $ bash _tools/check-link-v13.sh
    linked ELF: machine=0x4D52 entry=0x11158 .text@0x11158 words=33
    address materialisations: 0x121DC, 0x121E4, 0x121E8, 0x121F8, 0x121FC
    relative calls: 0x111A8
    rmsim output: [OK]
    PASS: linked executable ran on rmsim and printed OK
    ALL RM M4 LINK CHECKS PASS

Spike 交叉验证（rm-spike 由 spike-rm 子代理构建）：

    $ rm-spike _tools/rm-m4-demo/out/demo.elf --dump-regs --stats
    r5=0x121ba r6=0x2a r7=0x121be r8=0x121b4 r9=0x52 r18=0x121c6
    r21=0x2a pc=0x111b4
    steps=23  exit=42  traps=0

（r6=42 为 .data 中 40+2，r9='R' 为 msg 首字节，r21=42 为退出码；
spike 提示 tohost/fromhost 符号缺失属其 HTIF 提示，不影响运行。）

## 八、已知缺口 / 后续

- **地址物化重定位的 ABI 约束**：R_RM_ADDR/R_RM_PCREL_ADDR 按 16 字节原地补丁，
  auipc/lu12i 与紧随的 3 条 addi 必须连续且顺序固定（LA_CG/la 保证）；不支持
  链接器 relaxation、拆分或在中间插指令。手写汇编请用 la。
- 只有静态链接：无 GOT/PLT/TLS/PIE、无动态重定位、无 .eh_frame/异常表；
  R_RM_32/R_RM_64 只用于数据字。
- R_RM_PCREL_15 只分配了编号，编译器暂不产生（JALR 用寄存器基址）。
- 1/2 字节符号数据重定位不支持（会报错）。
- 绝对地址（lu12i + R_RM_ADDR）范围 ±512MB，只适合低地址镜像；推荐一律用 la。
- DWARF 段重定位（M5）未覆盖，调试信息可能无法链接。
- **与 M4 无关但实测发现的 M2 遗留**：llc 对“向全局变量 store”的代码生成有缺陷
  （store i32 5, ptr @result 只生成地址物化、缺少 sw；且返回值未落到 r21）。
  因此 check-link 的 llc 对象只用于“链接 + 符号解析 + 调用”验证，运行结果不依赖
  其返回值/存储；此问题登记到 M2/M3 待办。
- llvm-readobj 对未知机器号的 JSON 输出格式不合法（Type 后缺逗号），验收脚本
  改用 LLVM 文本输出解析；不影响 readobj 文本/其它工具。

## M4 补充：链接器高级功能（2026-12-04 凌晨）

`ld.lld -m elf64rm` 额外验证并通过：

| 功能 | 验证 |
|---|---|
| `-r` 可重定位链接 | 两个目标文件 `-r` 合并后再最终链接，ELF 在双模拟器上运行、退出码 42 |
| `--gc-sections` | 未被引用的 `.text.dead` 被回收（readobj 中不出现），程序仍正确运行 |
| `-s` strip | `.symtab` 被移除，程序仍正确运行 |

脚本 `_tools/m5-lld-extra.sh`。
