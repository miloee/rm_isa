# RM 模拟器方案（正式基线：Spike 框架）

> 决策（2026-12-03，Lead）：单文件模拟器不作为交付物。RM 正式模拟器必须基于 Spike 框架（riscv-isa-sim）、模块化多文件实现；
> RM-Tools/sim/sim.cpp（rmsim）仅保留为**快速行为参考/oracle**，用于回归对比与日常快速验证。

## 1. 为什么用 Spike 框架

- Spike 是 RISC-V 官方参考模拟器，具备成熟的 ELF 加载、内存/MMIO、HTIF 主机接口、设备模型、调试与命令行设施；
- 正式工具链需要“标准模拟器”作为验收基线，而不是自研单文件；
- 复用其基础设施后，RM 只需实现取指/译码/执行核心（约 300 条指令），维护面可控。

## 2. 模块划分（要求）

| 模块 | 职责 |
|---|---|
| rm/rm_processor.{h,cc} | 处理器状态机：取指（bit0 判长度）、PC、寄存器（r0–r63 / fN 别名）、step() |
| rm/rm_decode.{h,cc} | class=bits[3:1] + subop/funct 的表驱动译码，输出结构化指令 |
| rm/rm_pseudo.h | 伪指令/别名规则（bgt 交换、j/call/jr/ret、fld/fmv 别名、rd=0 不链接） |
| rm/rm_exec_int.{h,cc} | 整数 ALU/位操作/一元/移位/比较/csel/cmov |
| rm/rm_exec_mem.{h,cc} | load/store（imm12 按访问大小缩放）、ldp/stp、CSR/SYS |
| rm/rm_exec_atomic.{h,cc} | AMO/CAS（含 aq/rl 语义按 ISA 定义） |
| rm/rm_exec_fp.{h,cc} | FP 算术/FMA/比较/转换/fclass（h/bf/s/d + fp8 转换） |
| rm/rm_main.cc | 入口：复用 Spike sim_t/mmio/ELF/HTIF，替换处理器核心 |

## 3. ELF 与运行

- 直接加载 RM ELF（e_machine=EM_RM=0x4D52，小端 ELF32/64），与 M4 的 lld 产物对接；平面镜像模式保留用于快速测试。
- 退出约定：ecall（SYS 类 imm18=0）按 HTIF/退出码约定返回；仿真器输出寄存器/trace 供差分测试。

## 4. 验收

1. spike-rm 构建成功（WSL，多文件模块化）；
2. 同一镜像在 spike-rm 与 rmsim 上寄存器/退出码一致（整数、访存、分支、调用、FP h/bf/s/d、原子）；
3. 跑通 M4 链路：llc -filetype=obj → ld.lld → spike-rm 执行；
4. 差分测试脚本（同一 ELF 在 rmsim/spike-rm 上对比）纳入回归。

## 5. 现状

- rmsim：已迁移 v1.3，`--check-encoding` 300/300、执行自检 35/35，作为 oracle 继续可用；
- spike-rm：子代理进行中（目标即本文件要求）。
