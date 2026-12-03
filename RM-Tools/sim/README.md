# rmsim —— RM 功能模拟器（C++）

> 用户要求：功能模拟器不要用 JavaScript，要有速度，后面要能跑 Linux。
> 这是新的 C++ 版；JS 的 `RM-Tools/iss.cjs` 只保留为交叉验证 oracle。

## 现状

| 项目 | 结果 |
|---|---|
| 语言/构建 | C++17，`make`（g++ -O2），单文件 `sim.cpp` |
| dhrystone | 528,296 步，全部校验值正确（与 JS ISS 步数一致） |
| CoreMark | 594,986 步，CRC 0x6a79/0x5608/0xe5a4，"Correct operation validated" |
| Linpack | 220,267 步，info=0、norm=1.945618、b=1.0（与 JS/原生一致） |
| 速度 | 约 **500–560 Msteps/s**（JS 版约 0.5 Msteps/s，快 ~1000 倍） |
| 覆盖 | 整数 ALU/位操作/单目/csel/I-ALU/load/store/分支(B1/B2/J/BT)/U/MZ/ldp/stp、FP（f32/f64 算术/比较/fcvt/fmv）、AMO/CAS、CSR、ecall |

## 用法

```bash
make                                  # 生成 ./rmsim
node ../tools/asm-to-image.mjs a.s a.bin a.json   # 汇编 -> 扁平面镜像
./rmsim --image a.bin --out-addr 22e00 --stats    # 运行
```

- `--out-addr HEX`：停机后把该地址的 NUL 结尾字符串打印到 stdout（RM 程序的 `_out` 缓冲区）。
- `--entry HEX`：入口 pc（默认 0）。
- `--max-steps N`：步数上限。
- `--trace --trace-from N --trace-to M`：指令级跟踪。
- `--dump-regs`：停机时打印非零寄存器。

## 架构（参考 spike 的分层思想）

- `Sim` = 架构状态（r[64]、f[64]、mem[1MB]、pc、steps）；
- `execute()` = 取指/译码/执行（当前是 switch 分发，后续加预解码缓存）；
- 后续拆分：`Processor`（hart）、`MMU`（页表/TLB）、`Trap`（异常/中断）、`Device`（UART/CLINT/PLIC/HTIF）、`ELFLoader`；
- 不直接 fork spike：spike 的编码、CSR、Sv39、CLINT/PLIC 都是 RISC-V 绑定，RM 要按自己的 ISA/MMU 标准实现。

## 路线图

1. 补 FP8/fp16/bf16 格式（f32/f64 已完成）与半精度 fmv；
2. trap/异常模型（ecall 目前是停机，后续做成 syscall）；
3. RM 的 MMU/特权级（等标准确定）；
4. ELF 装载（M4 之后有 RM ELF）；
5. 设备模型（UART/定时器/中断控制器）；
6. Linux 用户态（syscall ABI、musl）；
7. 性能：预解码缓存 → 直接线程化 dispatch；必要时再评估 QEMU TCG 后端。

## 交叉验证

`compare.cjs` 可以把 C++ 模拟器和 JS ISS 在任意步数的寄存器状态逐项对比；debug 时用 `iss-trace.cjs`（JS ISS 的拷贝）配合 `trace-js.cjs`。

