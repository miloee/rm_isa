# rmsim —— RM 功能模拟器（C++，ISA 编码规范 v1.3.1）

> 用户要求：功能模拟器不要用 JavaScript，要有速度，后面要能跑 Linux。
> 这是 C++ 版；JS 的 `RM-Tools/iss.cjs` 只保留为旧编码的交叉验证 oracle。

## 现状

| 项目 | 结果 |
|---|---|
| 语言/构建 | C++17，单文件 `sim.cpp`；`g++ -O2 -std=c++17 -Wall -Wextra`（WSL） |
| 编码 | **RM 编码规范 v1.3.1**：bit0=长度（0=32 位标量），class=bits[3:1]（8 类），payload=bits[31:4] |
| 译码自检 | `./rmsim --check-encoding RM-Test-Vectors-v13.csv` → **300/300 pass** |
| 覆盖 | 8 类全实现：R3 整数（ALU/位操作/一元/索引访存/AMO/CAS）、R3 FP（s/d/h/bf 算术/FMA/比较/转换/fclass）、ALU/CSEL、LOAD/STORE（缩放 imm12、ldp/stp）、SYSTEM（CSR/SYS/lu12i/auipc）、BRANCH、JAL/JALR |
| 速度 | 约 **105 Msteps/s**（`--stats`，30M 步循环，逐条译码分发） |
| 旧基线 | dhrystone/CoreMark/Linpack 的 `.bin` 是**旧编码**镜像，需用 v1.3 工具链重新编译后才能在本模拟器上跑 |

## 用法

```bash
# WSL 里编译
wsl -e bash -lc 'cd /mnt/d/dsh_workspace/RM-Tools/sim && g++ -O2 -std=c++17 -Wall -Wextra -o rmsim sim.cpp'

# 译码自检（对 CSV 每一行校验 mnemonic/class/操作数编号）
./rmsim --check-encoding /mnt/d/dsh_workspace/RM-Test-Vectors-v13.csv

# 运行扁平面镜像
./rmsim --image a.bin --out-addr 22e00 --stats
```

- `--image FILE`：加载扁平面镜像到 0（1MB 内存）。
- `--check-encoding CSV`：逐行译码 `RM-Test-Vectors-v13.csv`，校验 mnemonic、class、
  操作数（rN/fN 归一、内存操作数拆 imm+base、csrr*i 的 rN 按 5 位立即数），
  输出每行 PASS/FAIL 与 `check-encoding: N/N pass`；不是 300/300 时退出码非 0。
- `--entry HEX`：入口 pc（默认 0）。
- `--max-steps N`：步数上限。
- `--trace [--trace-from N --trace-to M]`：指令级跟踪（打印译码后的汇编形式）。
- `--dump-regs` / `--stats`：停机时打印非零寄存器 / 步数与速度。
- `--out-addr HEX`：停机后把该地址的 NUL 结尾字符串打印到 stdout（RM 程序的 `_out` 缓冲区）。
- `--syscall`：ecall 按 Linux 风格 ABI 处理（r28=syscall 号，r21-r23 参数；
  支持 write/exit/brk），默认 ecall = 停机、退出码 = r21 & 0xff。

一键验收（编译 + 300/300 + 冒烟 + 执行自检）：

```bash
node RM-Tools/sim/check-v13.mjs
```

## 编码模型（v1.3.1）

| class | 类 | payload 布局 |
|---|---|---|
| 0 | R3 整数 | rd6, rs1 6, rs2 6, funct8, flags2；funct8 = group3<<5 \| op5 |
| 1 | R3 FP | 同形；flags2 = fmt（s=0,d=1,h=2,bf=3）；funct8 = group2<<6 \| op6 |
| 2 | ALU/CSEL | rd6, rs1 6, subop1, 15 位 |
| 3 | LOAD/STORE | rd6, rs1 6, funct4, imm12（按访问宽度缩放） |
| 4 | SYSTEM | rd6, subop1, 21 位（CSR / SYS / lu12i / auipc） |
| 5 | BRANCH | rs1 6, rs2 6, funct4, off12（×4） |
| 6 | JAL/JALR | rd6, subop1, 21 位（off21×4 / imm15） |
| 7 | 预留 | — |

寄存器是 6 位统一寄存器文件 r0..r63（ADR-001）：FP 与标量共用同一组寄存器，
FP 值就是寄存器位型（f64 满 64 位，f32 低 32 位，f16/bf16 低 16 位，fp8 低 8 位），
写回高位清零。注意 `r0` 是条件寄存器 `c0`，**不是硬连零**；只有 JAL/JALR 规定
rd=0 表示不链接。

## 执行语义要点

- 整数按 64 位、FP 按 s/d/h/bf 四种格式执行（e4m3/e5m2/ue5m3 只参与 fp↔fp 转换）。
- 加载立即数按访问宽度缩放：lb/lbu ×1、lh/lhu ×2、lw/lwu ×4、ld/ldp ×8、sb ×1、sh ×2、sw ×4、sd/stp ×8。
- 分支偏移 off12×4，JAL off21×4，JALR imm15；JAL/JALR 且 rd=0 时不写链接寄存器。
- AMO/CAS：`amo<op>.w/.d rd, rs2, (rs1)`，rd = 旧值；`cas.w/.d rd, rs2, (rs1)`
  用 rd 既作期望值又作结果（成功才写 rs2）。
- FP：`fmin/fmax` 遇 NaN 传播 NaN；`fsgnj/fsgnjn/fsgnjx` 按 RM 约定用 rs1 的符号
  注入 rs2 的尾数（与旧 ISS 一致）；FMA 是两地址累加形式
  （fma: rd+=rs1×rs2、fms: rd-=rs1×rs2、fnma: rd=-(rd+rs1×rs2)、fnms: rd=-(rd-rs1×rs2)）。
- 整数↔FP 转换：fp→int 截断并向目标宽度饱和，NaN 取最大值；整数↔fp8 不支持
  （规范附录 B.3），fp8 只做 fp↔fp 量化/反量化；ue5m3 无符号，负值饱和到最小正值。
- CSR 用 4096 项数组，CSR funct3 编号为寄存器/立即数成对（csrrw/csrrwi/…）。
- SYS：ecall/ebreak/wfi/fence/fence.i/pause/rdcycle/rdtime；wfi/fence/pause 为 NOP，
  rdcycle/rdtime 返回已退休步数。

## 架构（参考 spike 的分层思想）

- `Sim` = 架构状态（`r[64]`、`mem[1MB]`、`csr[4096]`、pc、steps）；
- `decodeInsn()` = 按 class 译码成 `Insn`（sub/op/fmt/寄存器/立即数 + 汇编形式操作数）；
- `execute()` = `switch(class)` → `switch(sub/op)` 分发；
- 后续拆分：`Processor`（hart）、`MMU`（页表/TLB）、`Trap`（异常/中断）、
  `Device`（UART/CLINT/PLIC/HTIF）、`ELFLoader`；不直接 fork spike（编码/CSR/MMU 都是 RM 自己的）。

## 路线图

1. trap/异常模型（ecall 目前是停机，`--syscall` 是 Linux 风格原型）；
2. RM 的 MMU/特权级（等标准确定）；
3. ELF 装载（M4 之后有 RM ELF）；
4. 设备模型（UART/定时器/中断控制器）；
5. Linux 用户态（syscall ABI、musl）；
6. 性能：预解码缓存 → 直接线程化 dispatch；必要时再评估 QEMU TCG 后端。

## 测试

`check-v13.mjs` 四步：

1. WSL g++ 编译（`-Wall -Wextra` 无警告）；
2. `--check-encoding` 校验 300 条编码向量；
3. 用 `RM-Tools/utils/isa-v13.cjs` 编码一个 10 次循环程序并执行（退出码 42、r8=55）；
4. 执行自检程序：访存/索引访存/CSEL/AMOV/CAS/FP32/FP64/转换/fclass/移位/位操作/
   分支/跳转/成对访存，逐寄存器核对 35 个期望值。
