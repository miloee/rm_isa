# RM 全局地址物化：从 4 条降到 3 条（12 字节）

> 本轮目标：把 \`auipc + 3×addi\`（4 条 / 16 字节 / 1 个 16 字节重定位）压到
> \`auipc + 2×addi\`（3 条 / 12 字节），同时修掉上一轮"3 条形式导致 spill 帧偏移
> 变 0"的误编译。动态基准不得退化，全部验收保持通过。

## 一、结论

| 项 | 之前 | 现在 |
|---|---|---|
| 物化序列 | \`auipc/lu12i + 3×addi\` | \`auipc/lu12i + 2×addi\` |
| 字节数 / 指令数 | 16 B / 4 条 | **12 B / 3 条** |
| 重定位补丁宽度 | 16 字节（4 个立即数域） | **12 字节（3 个立即数域）** |
| 残差 \`lo = 2047\` | 天然被 3 条 addi 覆盖 | \`addi 1023; bseti rd, rd, 10\`（仍是 3 条） |
| 静态指令数（三基准） | 4647（RV64GC +176 / +3.9%） | **4528（RV64GC +57 / +1.3%）** |

重定位类型 \`R_RM_ADDR\` / \`R_RM_PCREL_ADDR\` 的编号和语义不变（仍然是一个
重定位配一条固定长度序列），只是序列从 16 字节变成 12 字节：**不需要新增
重定位类型，也不需要新的 codegen 伪指令**。

## 二、上一轮误编译的根因（已定位并复现）

上一轮把展开改成 3 条、并且让 lld 按 12 字节补丁，链接后的地址是正确的，
但整机运行错乱：main 里一条 spill store 的帧偏移在**目标文件里**就变成了 0
（\`sd r, 40(sp)\` → \`sd r, 0(sp)\`），压掉保存的 ra。

### 2.1 根因

**真实原因在 MC 汇编器一侧，不在 lld：旧代码对每个地址物化重定位都固定补
16 字节（4 个立即数域），与展开出来的 12 字节序列不匹配。**

\`RMAsmBackend::applyFixup\` 里的 \`patchAddrSeq\` 对 \`R_RM_ADDR\` /
\`R_RM_PCREL_ADDR\` 无条件写 \`+0/+4/+8/+12\` 四个立即数域。第 4 个域
（\`+12\`）的位段是 \`bits[14:4]\`，**正好是紧随其后那条指令的 imm12 域**
（RM 的 LOAD/STORE 立即数也在 \`bits[15:4]\`，并按访问宽度缩放）。而
\`MCAssembler::evaluateFixup\` 对 RELA 目标文件里的未解析重定位仍然会调用
\`applyFixup\`（\`Value = 0\`，加数放在 \`r_addend\`），于是这第 4 次补丁把
**下一条指令的 imm12 清成 0**。

spill store \`sd r, 40(sp)\`：40/8 = 5 = \`bits[14:4] = 0b00000000101\`，被
\`0x7FF << 4\` 掩码清掉后 imm12 变 0 → \`sd r, 0(sp)\`。0(sp) 正是 main 保存
ra 的栈槽，于是返回地址被踩、程序跳飞。

这解释了两个"奇怪"的现象：
* 为什么错误在**目标文件**里就能看到——补丁发生在汇编（写 .o）阶段；
* 为什么把 AsmPrinter 换回 4 条就正常——第 4 个域那时属于第 3 条 addi；
* 为什么 lld 的 12 字节补丁"地址正确"——链接器的确补对了 12 字节，
  但 .o 里后续指令的立即数已经被汇编器改坏了。

### 2.2 最小复现（不依赖 llc，纯 MC 层）

\`\`\`asm
        .section .text
f3:     auipc   r5, gsym          # 12 字节序列（3 条）
        addi    r5, r5, 0
        addi    r5, r5, 0
        sd      r6, 40(sp)        # 期望 imm12 = 5（40/8）
        ld      r7, 0(r5)
        ret
        .section .data
gsym:   .word   0
\`\`\`

\`llvm-mc -triple=rm -filetype=obj\` 之后（修复前）：

\`\`\`
0000000000000000 <f3>:
       0: auipc r5, 0
       4: addi  r5, r5, 0
       8: addi  r5, r5, 0
       c: sd    r6, 0(r18)      <-- 40 被清成 0（24 位补丁越界）
\`\`\`

同样的源码把序列写成 4 条 addi 时，\`sd r6, 40(r18)\` 保持 40。把
\`patchAddrSeq\` 的补丁宽度改成 12 字节后，3 条形式也保持 40。

复现脚本与修复后的对照见 \`_tmp/la3-repro.s\`（本轮验证用）。

## 三、实现

### 3.1 12 字节补丁

\`lo = V - (hi << 12) ∈ [-2048, 2047]\`，两个 11 位有符号立即数之和只能覆盖
\`[-2048, 2046]\`，唯一缺口是 \`lo = 2047\`（\`2047 = 1023 + 1024\`，1024 超出
addi 的 11 位有符号范围）。因此：

* \`lo != 2047\`：\`lo1 = lo / 2\`、\`lo2 = lo - lo1\`，都是 11 位可表示；
* \`lo == 2047\`：第 2 条补成 \`addi rd, rd, 1023\`，第 3 条整字改写成
  \`bseti rd, rd, 10\`（rd 低 12 位从 0 变 0x3FF，bit10 为 0，置位即 +1024，
  且不进位到 bit12）。仍是 3 条 / 12 字节。

\`lo == 2047\` 只可能在符号地址的 \`V mod 4 != 0\` 时出现（P 恒 4 字节对齐），
即"奇数对齐的数据全局变量"这种边缘情况；4 字节对齐的函数/数据永远不会命中。
即便如此也按上面的方式正确编码，不做退化。

同一套逻辑在两处实现，必须保持一致：

* \`llvm-target/RM-mc/MCTargetDesc/RMAsmBackend.cpp\`（汇编器就地解析同段
  PC-relative 引用时用）；
* \`llvm-target/RM-mc/M4/lld/ELF/Arch/RM.cpp\`（链接器用）。

### 3.2 展开点

| 文件 | 改动 |
|---|---|
| \`CodeGen/RMAsmPrinter.cpp\` | \`LA_CG\` 展开成 1 条 auipc/lu12i + **2** 条 addi |
| \`AsmParser/RMAsmParser.cpp\` | \`la\` 伪指令同样展开 2 条 addi |
| \`RMRelocInstrInfo.td\` | \`LA_CG.Size = 12\`（帧/调度/跳表估算依赖它） |
| \`MCTargetDesc/RMFixupKinds.h\` | 注释与语义：补丁跨 12 字节 |
| \`M4/ELFRelocs/RM.def\` | 注释：\`lu12i/auipc + 2×addi\`（12 字节） |
| \`_tools/check-linked-elf.py\` | 解码器改成 3 条序列（含 bseti 分支） |

\`li\` 伪指令（无重定位，长度在汇编期确定）保持原样：它本来就是"最短编码"，
不受这次改动影响。

## 四、验证

\`\`\`
bash llvm-target/RM-mc/build-rm-lld.sh <llvm-src> <build-dir>
python3 _tools/rm-vs-rv-static.py      # 静态
python3 _tools/dyn-fn-cmp.py coremark  # 动态（同 IR 逐函数）
python3 _tools/dyn-fn-cmp.py dhrystone
bash _tools/accept-all.sh --full       # 全量验收
\`\`\`

实测（本机、HEAD 385b4d4 之后）：

| 指标 | 之前 | 现在 |
|---|---|---|
| 静态 TOTAL（RM / RV64GC） | 4647 / 4471（+176，+3.9%） | **4528 / 4471（+57，+1.3%）** |
| 动态 CoreMark（rm/rv） | 873,505 / 877,024（−0.40%） | **872,254 / 877,024（−0.54%）** |
| 动态 Dhrystone（rm/rv） | 135,627 / 136,089（−0.34%） | **135,276 / 136,089（−0.60%）** |
| KPI Dhrystone O2 / O0 | 165,078 / 382,769 | **164,665 / 378,763** |
| KPI CoreMark O2 / O0 | 882,619 / 2,109,326 | **881,355 / 2,107,948** |
| `accept-all.sh --full` | PASS=20 FAIL=0 | **PASS=20 FAIL=0** |

条件分支/跳转不变（343/374，RV64GC 371/393）。

## 五、静态还剩 +57：地址物化已经给不出更多了

关键事实：**三基准里全局地址物化点只有 119 个**（`R_RM_ADDR`/
`R_RM_PCREL_ADDR` 重定位计数，9 个模块合计），不是按动态调用次数估的
"176 个"。所以 4→3 最多省 119，实测正好 −119（4647→4528）；而 2 条形式在
不引入 ISA 改动（addi12）的前提下做不出来——函数地址 4 字节对齐、数据
符号至少也要 `lo = V mod 4096 ∈ [-1024, 1023]` 才能一条 addi 装下，而
链接地址在编译期不可知，代码生成无法选 2 条。

因此**单靠地址物化到不了 ≤0（−176）**。剩余 +57 的构成（同 IR、同
`-O2`、按函数）：

| 模块 | RM | RV64GC | 差额 | 主要构成 |
|---|---|---|---|---|
| linpack | 1320 | 1240 | **+80** | main +59（缺 FMA 收缩：RV 有 20 条 fmadd.d，RM 是 fmul+fadd 两条；另有 mv/常量物化）、matgen +14、fabs +5 |
| core_list_join | 775 | 725 | **+50** | core_list_init +23（含 1 个 9 条指令的 64 位常量物化，RV 3 条）、core_bench_list +14（phi 拷贝/mv）、mergesort +10 |
| core_util | 116 | 111 | +5 | crc16/crcu16/crcu32/crcu8 各 +1 |
| dhrystone pack_2 | 94 | 88 | +6 | Proc_6/Func_2/Func_1 各 +2~3 |
| portme | 16 | 14 | +2 | |
| **负项** | | | core_matrix −33、core_state −45、dhry_pack_1 −8、core_main 0 | |

下一轮若要把静态压到 ≤0，建议按收益/风险排序：

1. **FMA 收缩（linpack −20）**：RM 的 `fmadd.d rd, rs1, rs2` 是两地址累加
   形式（`rd = rd + rs1*rs2`），用带 tied 约束的 codegen 伪指令 + 展开成
   一条 `fmadd.d`（累加值已在 rd 时无额外 mv）就能接住 `ISD::FMA`；
   注意与 `accept-all` 的 FP 套件、random-diff 一起回归。
2. **64 位常量物化的"高位分组"退化路径（core_list_init −6 起）**：
   `MaterializeConst` 对 `zext32` 且 `q > 0x1FFFF` 的 30~32 位常量会掉进
   "lu12i 0 + 3×slli12 + 多块 addi"的兜底（9 条），而同一常量先按 sext32 物化
   再 `slli 32/srli 32` 清零高半只要 4~5 条；顺带检查 `li` 侧相同形态。
3. **core_list_join（+50）**：这是纯寄存器分配/phi 拷贝问题（`mv` 偏多），
   与地址物化无关，收益大但风险也大，建议单独一轮做逐函数 MIR 对比。
