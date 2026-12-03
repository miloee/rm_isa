# M6：musl/libc 移植可行性评估

> 结论先行：**静态单线程 musl 可移植，但需要先补三块基础设施**（内核 syscall 层、atomics lowering、TLS/线程指针 ABI）。
> 其中 **atomics lowering** 与 **tp 寄存器 ABI 决策** 是必须先解决的前置条件；动态链接/PIE 属于第二阶段。

## 1. 现状盘点（RM 工具链已有能力）

| 层 | 现状 |
|---|---|
| LLVM 后端 | 官方 LLVM 23.1.7 + RM target（MC/CodeGen/ELF/DWARF/lld），300 条指令 416/416，C 差分 17/17 × 5 优化级别，真实基准（CoreMark/LINPACK/Dhrystone）通过 |
| ABI | 64 个统一 64 位 GPR（r0 非零）；参数 r21–r28 后走栈；返回 r21（多值 r21,r22,…）；ra=r16、sp=r18；varargs 8 字节槽；结构体按值/返回支持 |
| 模拟器 syscall | rmsim / spike-rm 均实现 Linux 风格：write(64)、exit(93)、read(63)、openat(56)、close(57)、lseek(62)、brk(214) |
| libc-lite | strlen/memcpy/memset/strcmp/strcpy/strstr/strtol/qsort/malloc/free/printf 子集/snprintf/vsnprintf（M6 15 个差分测试） |
| 运行形态 | 静态平面镜像 + 静态 ELF（`ld.lld -m elf64rm`，无动态链接器） |

## 2. musl 依赖差距矩阵

| musl 需求 | RM 现状 | 结论 / 需要做的事 |
|---|---|---|
| syscall 层（mmap/mprotect/munmap、futex、rt_sigaction、sigprocmask、set_tid_address、clock_gettime、gettimeofday、getrandom、readv/writev、statx/fstat、exit_group、getpid/uid…） | **已扩展**：write/read/openat/close/lseek/brk + mmap/munmap/mprotect/exit_group/clock_gettime/gettimeofday/getrandom/writev/getpid（rmsim 与 spike-rm 同步） | 仍缺 futex/信号/线程相关/statx；单线程静态可先 stub |
| TLS / 线程指针 | ABI 无 tp 寄存器、无 TLS 段 | **需 ISA/ABI 决策**：保留一个 callee-saved 寄存器作 tp（如 r17），或采用固定地址（无线程的简化） |
| C11 atomics / `__atomic_*` | ISA 有 AMO 与 fence；**无 LR/SC、无 CAS**。**已部分修复**：接入 AtomicExpand pass；i64 的 add/and/or/xor/min/max/umin/umax/swap 已直接 lowering 到 `amo*.d`；`__atomic_thread_fence` 已 lower 到 `fence`；i32 与其余操作仍是 NotAtomic 展开（单核正确）；cmpxchg 无 CAS 指令，仍为 NotAtomic | **多核需**补 i32 的 `amo*.w`、fence 语义与 CAS（LR/SC 或 helper） |
| 动态链接 / PIE | 静态直连；有 PC-relative `auipc+addi` 地址物化 | 第二阶段：GOT/PLT 重定位（R_RM_GOT/PLT）、lld 动态段、PIC codegen |
| 信号/setjmp/longjmp | 无 | 单线程静态可先不支持（musl 编译选项裁剪） |
| 线程（pthread） | 无原子/无 TLS | 远期 |

## 3. 实测阻塞点（本轮验证）

```c
long add1(long v) { return __atomic_fetch_add(&counter, v, __ATOMIC_SEQ_CST); }
int cas0(int *p, int o, int n) { return __atomic_compare_exchange_n(p, &o, n, 0, ...); }
```

```
RM ISel: cannot select node: i64,ch = AtomicLoadAdd<(load store seq_cst (s32) on @counter)> ...
LLVM ERROR: RM ISel: cannot select node
```

即：**任何 C11 atomic 代码当前都无法编译**。

> **更新（同轮已修复）**：在 RMTargetMachine 的 IR pass 管线接入 `createAtomicExpandLegacyPass`，并在 RMTargetLowering 中把四类 atomic 展开策略设为 `NotAtomic`、声明最大原子宽度 64 位。单核模拟器下这条路径语义正确；实测 `atomicrmw add`/`cmpxchg`/`atomic load/store` 程序在双模拟器上结果一致（M6 第十七项测试）。多核场景仍建议后续改为 AMO+fence 或 libatomic 调用。

## 4. 建议路径与工作量估计

### 阶段 A（前置，1–2 周）—— 进展：atomics lowering 与基础 syscall 扩展已完成
1. **LLVM atomics lowering**：
   - `atomic_load/store`（seq_cst）→ `fence` + 普通 load/store（或 `amo*`）；
   - `AtomicLoadAdd/Sub/And/Or/Xor/Min/Max` → 对应 `amo*` 指令 + fence；
   - `AtomicCmpXchg` → 运行时 helper `__rm_atomic_cas(ptr, expected, desired, size)`（单线程实现用 load/cmp/store；多线程需 LR/SC 或锁）；
   - 用随机差分 + 现有 C 测试验证。
2. **扩展模拟器 syscall 层**：mmap/munmap/mprotect、statx、readv/writev、clock_gettime、getrandom、futex（stub）、exit_group。

### 阶段 B（静态 musl hello，2–4 周）
3. 裁剪配置：`--disable-shared --disable-threads`（musl 支持 `-D__PIC__=0` 静态构建），fs 层用 openat/read/write 子集；
4. syscall 汇编 shim（RM `ecall` 约定，参考现有 `syscalls*.s`）；
5. crt/init/TLS：单线程可先用固定 tp 地址（`tp` 存一段静态 TLS 区基址），避免 callee-saved 决策；
6. 打通 `musl/libc.a` + hello world/printf/qsort，并用双模拟器差分。

### 阶段 C（动态链接/PIE，3–6 周）
7. GOT/PLT 重定位、`R_RM_GLOB_DAT/JUMP_SLOT/RELATIVE`，lld 动态链接支持；
8. PIC codegen 验证（全局变量经 GOT、函数指针经 PLT）；
9. 动态 loader（musl 自带 ldso）验证。

## 5. 需要决策的 ISA/ABI 事项（建议向用户确认）

1. **线程指针 tp**：是否保留 r17 作为 callee-saved tp（影响整个 ABI/工具链/现有测试）？
2. **CAS 语义**：加 LR/SC 指令（更标准、多线程友好），还是用运行时 helper（不改 ISA，但多线程需锁）？
3. **syscall 号约定**：沿用当前 Linux RISC-V 编号（已用于 7 个系统调用），继续扩展即可。

## 6. 结论

RM 工具链的**编译器/链接器/ABI 基础已经足够**支撑静态 musl 移植；真正的前置工作是 atomics lowering 与若干 syscall、以及 tp/TLS 的 ABI 决策。
建议 M6 下一步先做 **阶段 A**（atomics lowering + syscall 扩展），再启动 musl 静态构建。

