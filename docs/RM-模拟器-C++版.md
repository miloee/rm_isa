# RM 功能模拟器：从 JS 迁移到 C++

> 日期：2026-12-03　触发：用户要求「功能模拟器别用 JavaScript，需要完整写个大的，运行速度有要求，后面要跑 linux」

## 一、结论

- 新的 C++ 模拟器：`RM-Tools/sim/rmsim`（单文件 `sim.cpp`，`make` 构建，g++ -O2）。
- 已跑通 dhrystone / CoreMark / Linpack，步数与 JS 版完全一致，校验值全对。
- 速度约 **500–560 Msteps/s**；对比 JS 版（约 0.5 Msteps/s）快约 1000 倍：
  - dhrystone：JS 约 70–90ms → C++ 0.9ms
  - CoreMark：JS 约 120ms → C++ 1.2ms
- JS 版 `RM-Tools/iss.cjs` 保留为交叉验证 oracle，不再作为主模拟器。

## 二、为什么不是直接 fork spike

用户问过「基于 spike 这种同类架构不合适吗」。回答：

- **架构合适，代码不合适**：spike 的分层（sim/processor/state/mmu/trap/devices + 指令分发）是正确模板，C++ 模拟器就是按这个思路写的；
- spike 的代码和 RISC-V 绑得太深：编码表、CSR 集合、Sv39/Sv48 页表、CLINT/PLIC、FDT 都是 RISC-V 专用，RM 的 ISA 和 MMU 标准都是自定义的；
- spike 本身是单步解释器，速度一般；要满足「速度有要求」，我们自己写解码/执行循环更可控（后续加预解码缓存、直接线程化）；
- 所以：**借架构，不借代码**。

## 三、当前实现

- `RM-Tools/sim/sim.cpp`：内存 1MB 扁平面、r0–r63、f0–f63、pc；`execute()` 一个大 switch；
- 已覆盖：整数 ALU（含 32 位子字操作）、位操作/单目扩展、csel/cmov/cseli、I-ALU、load/store 各宽度、B1/B2/J/BT 分支、U、MZ、ldp/stp；
- FP：f32/f64 算术（含 min/max/sgnj/sqrt）、比较、fcvt、fmv；AMO 9 种 + CAS；CSR 读写；ecall 停机/mret/exit；
- 工具：`RM-Tools/tools/asm-to-image.mjs`（汇编 → 扁平面镜像 + 符号表）、`RM-Compiler/tools/run-dhrystone-sim.mjs`、`run-coremark-sim.mjs`；
- 交叉验证：`RM-Tools/sim/compare.cjs` 逐步对比 C++ 与 JS 的寄存器状态（本次借它定位到 jr 的 rs 字段取错，修掉后步数完全一致）。

## 四、trap / syscall 脚手架（2026-12-03 晚）

- `--syscall` 模式：ecall 按 Linux 风格 syscall 处理（a7=r28 为号）：64=write、93=exit、214=brk；write 直接写宿主 stdout/stderr。
- CSR trap 模型：`mepc(0x341)/mcause(0x342)/mtvec(0x305)`，越界访存与非法指令走 trap（未设 mtvec 时报错退出）。
- 小测试：手写汇编用 write 输出 "hello" 再 exit(0)，已在 `rmsim --syscall` 下验证。
- 下一步：ecall 与 trap 在非 syscall 模式下走异常/系统调用分发；ELF 装载；设备模型。

## 五、验证记录


| 基准 | 步数 | 结果 |
|---|---|---|
| dhrystone 2.0 | 528,296 | 全部校验值正确 |
| CoreMark 1.0 profile | 594,986 | seedcrc=0x4eaf，crclist=0x6a79，crcmatrix=0x5608，crcstate=0xe5a4，validated |
| Linpack (double 24x24) | 220,267 | info=0、norm=1.945618、b=1.0（与 JS/原生 gcc 一致） |

## 六、后续（Linux 相关）

1. 补 FP / AMO / CSR；
2. trap/异常（ecall 从「停机」升级成 syscall）；
3. RM 的 MMU/特权级（等标准）；
4. ELF 装载 + 设备模型（UART/定时器/中断）；
5. Linux 用户态（syscall ABI、musl、busybox）；
6. 性能：预解码缓存/直接线程化；如果还不够再评估 QEMU TCG 后端。

## 七、记录

- 代码：`RM-Tools/sim/`（sim.cpp、Makefile、README、对比/跟踪脚本）
- 工具：`RM-Tools/tools/asm-to-image.mjs`
- 跑分脚本：`RM-Compiler/tools/run-dhrystone-sim.mjs`、`run-coremark-sim.mjs`
- 原 JS 版：`RM-Tools/iss.cjs`（oracle）

