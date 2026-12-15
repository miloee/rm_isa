# RM 系统调用 ABI（用户态，v0）

> **已被 [RM-ABI-v1.md](RM-ABI-v1.md) §4 取代（2026-12-15）**。本文保留作为 M6 时期的历史记录。
> 其中"寄存器破坏"一行描述的是 **libc 包装函数**（CC_RM 调用破坏），**不是内核契约**：
> 内核 syscall 契约是"只改写 r21，其余全部保留"（v1 §4）。

> 状态：M6 第一版（2026-12-04）。当前由 spike-rm / rmsim 的 `--syscall` 模式实现，尚无内核；编号沿用 Linux RISC-V。

## 约定

| 项 | 约定 |
|---|---|
| 指令 | `ecall`（SYS 类 imm18=0） |
| 系统调用号 | **r28** |
| 参数 | r21–r26（第一至第六参数） |
| 返回值 | **r21**（负数 = -errno；成功返回非负结果） |
| 默认行为 | 无 `--syscall` 时：ecall = 停机，退出码 = r21 & 0xff（保持旧测试兼容） |
| 寄存器破坏 | ~~除 r16(ra)/r18(sp) 外全部视为调用破坏~~ → **仅 r21**（v1 §4；本行旧描述指 libc 包装函数） |

## 已实现

| nr | 名称 | 签名 | 说明 |
|---|---|---|---|
| 64 | write | `long write(int fd, const void *buf, long len)` | fd=1 stdout、2 stderr |
| 93 | exit | `void exit(int code)` | 停机，进程退出码 = code & 0xff |
| 214 | brk | `long brk(long addr)` | addr=0 查询当前 brk；否则设置并返回 |
| 63 | read | `long read(int fd, void *buf, long len)` | fd=0 stdin 或 openat 得到的 fd；两模拟器均已实现 |
| 56 | openat | `long openat(int dirfd, const char *path, int flags)` | 宿主文件映射：flags 0=只读、1=写、2=读写；返回 fd≥3 |
| 57 | close | `long close(int fd)` | 关闭 fd |
| 62 | lseek | `long lseek(int fd, long off, int whence)` | 0=SET、1=CUR、2=END，返回新偏移 |

未实现调用返回 `-ENOSYS`（r21 = -38）。

## 进程初始栈（argv/envp）

进程入口 `_start` 时 `sp`(r18) 指向：

```
sp + 0      : argc
sp + 8      : argv[0] -> "prog"
sp + 16     : argv[1]
...
sp + 8*(argc+1) : NULL
sp + 8*(argc+2) : envp NULL
```

- 模拟器（rmsim / spike-rm）用 `--args "a b c"` 提供 argv[1..]，argv[0] 固定 "prog"；
- 栈顶位于内存高地址（rmsim 1MB 内存内、spike-rm 同一 RM 地址空间）；
- crt0 负责把 argc/argv 传给 main，`_start` 不再无条件覆盖 sp（见 `crt0_args.s`）。

## libc-lite（M6 测试用）

- `RM-Compiler/tests/m6/libc.c`：`strlen/memcpy/memset/puts/putchar/print_int/print_hex/print_str/print_uint/malloc(free)`，
  以及 printf 风格变参函数 `rm_printf`（`%d %x %s %c %ld %lx %lu %%`）；
- `RM-Compiler/tests/m6/syscalls2.s`：`rm_write/rm_read/rm_brk/rm_exit` 汇编包装（设置 r28 后 ecall）；
- `RM-Compiler/tests/m6/crt0.s`：`_start` 初始化 sp、调用 main、按 exit 约定停机；
- 平面镜像链接脚本：`_tools/m6/rm-flat.ld`（从地址 0 布局，便于 rmsim/spike-rm 差分）。

## 栈参数与变参 ABI（M6 第四轮）

### 1. 标量参数的完整规则（CC_RM）

| 规则 | 约定 |
|---|---|
| 前 8 个标量参数 | 依次放入 **r21、r22、…、r28**（整数、指针、全部标量浮点共用同一组寄存器） |
| 第 9 个及以后的参数 | 放在调用者的栈上：**调用者 sp+0、sp+8、sp+16、…**，每槽 8 字节 |
| 对齐 | 每个参数槽 8 字节对齐（`CCAssignToStack<8, 8>`） |
| 返回值 | **r21**（FP 返回值同样在 r21；统一寄存器文件） |

调用点的出栈参数区由**调用者栈帧**一次性预留：每个函数序言把整个帧（局部变量 +
本函数所有调用点中最大的出栈参数区 `MaxCallFrameSize`）一次性从 sp 减去，帧底
（sp+0 起）就是出栈参数区。LLVM 后端仍然生成 `ADJCALLSTACKDOWN/UP` 伪指令，但它们
只用于 PEI 记账（`CALLSEQ_START/END`），随后由
`RMFrameLowering::eliminateCallFramePseudoInstr` 删除，**调用点不再动态调整 sp**。

被调用者侧的栈参数（第 k 个参数，k ≥ 8）位于 "进入函数时的 sp + 8*(k-8)"；后端用
固定栈对象表示，`RMRegisterInfo::eliminateFrameIndex` 加上最终 StackSize 得到相对
当前 sp 的偏移。

调用序列示例（`sum11(a..k)`，11 个 long 参数，前 8 个进寄存器、后 3 个进栈）：

```
        # 调用点：main 的序言已把整帧下移，sp+0 起就是出栈参数区
        li   r21, 1            # a
        li   r22, 2            # b
        ...
        li   r28, 8            # h
        li   r1, 9
        sd   r1, 0(r18)        # i  -> 栈参数 0 (sp+0)
        li   r1, 10
        sd   r1, 8(r18)        # j  -> 栈参数 1 (sp+8)
        li   r1, 11
        sd   r1, 16(r18)       # k  -> 栈参数 2 (sp+16)
        jal  r16, sum11
```

（`li` 是汇编伪指令，展开为 `lu12i` + `addi`。）

### 2. 变参函数（printf 风格）

clang 给本目标产出的 IR 中 `__builtin_va_list` 是 **`void *`**（裸指针游标），
每个可变参数占一个 8 字节槽，`va_arg` 由前端展开成：

```c
p     = *ap;        /* 当前槽地址 */
*ap   = p + 8;      /* 游标前进一个槽 */
value = *(T *)p;    /* i64/f64 读 8 字节，i32/f32 读低 4 字节 */
```

因此后端只需实现 `va_start`：把游标初始化到 **第一个可变参数槽**。为了让游标从
"寄存器参数"无缝走进"栈参数"，变参函数在序言里把命名参数没有用掉的参数寄存器
`r<k> .. r28`（k = 命名参数占用的参数寄存器个数）保存到一块**紧贴进入时 sp 下方**的
隐藏保存区（固定栈对象，SPOffset = -SaveSize .. 0）：

```
   进入时 sp -+-- 高地址
             |  调用者的第 1 个栈参数   (= 进入时 sp + 0)
   进入时 sp -+  <- 最后一个寄存器槽 +8 正好落在这里
             |  r28   (仅当命名参数没用它)   [进入时 sp - 8]
             |  r27                          [进入时 sp - 16]
             |  ...
             |  r<k>                         [进入时 sp - SaveSize]
   保存区基址 -+-- 低地址            <- va_start 的游标初值
```

`SaveSize = 8 * (8 - k)`；当 k = 8（8 个参数寄存器全部被命名参数占用）时保存区为空，
游标直接指向 "进入时 sp + 命名参数占用的栈字节数"，即第一个栈上变参。

va_list 布局（实现定义，clang 侧只要求它是可 +8 前进的指针）：

| 项 | 约定 |
|---|---|
| va_list 表示 | `void *`（clang `__builtin_va_list`） |
| 槽大小 / 对齐 | 8 字节 / 8 |
| `va_start(ap, last)` | `*ap = 保存区基址`（= 第一个可变参数槽） |
| `va_arg` 推进 | +8 |
| `va_end` | 无操作（LLVM 里 VAEND 被展开成 chain 直通） |
| 支持的参数类型 | i64 / 指针 / f64（整槽 8 字节）；i32 / f32（读槽的低 4 字节，i32 的符号扩展由 IR 的 `sext` 决定，后端对 `SEXTLOAD i32` 选 `lw`、否则 `lwu`） |

`rm_printf`（`RM-Compiler/tests/m6/libc.c`）支持 `%d %x %s %c %ld %lx %lu %%`；
`_tools/m6-varargs.sh` 覆盖 8 寄存器 + 3 栈参数调用、k=3/k=8/k=8+命名栈参三种游标
起点、10+ 个可变参数（寄存器→栈边界）、double 变参。

### 3. 后端实现位置

| 功能 | 位置 |
|---|---|
| 调用者：出栈参数 store + `CALLSEQ_START/END` + 参数寄存器隐式使用 | `RMISelLowering.cpp` `LowerCall` |
| 被调用者：栈参数固定栈对象、变参保存区 | `RMISelLowering.cpp` `LowerFormalArguments` |
| `va_start` / `va_arg` 下降、`va_end` 展开 | `RMISelLowering.cpp` `LowerVASTART/LowerVAARG` |
| 调用帧伪指令删除（保留栈帧模型） | `RMFrameLowering.cpp` `eliminateCallFramePseudoInstr` |
| 变参保存区记录 | `RMMachineFunctionInfo` |
| 访存地址折叠（FrameIndex + 常量偏移不能丢偏移，-O2 va_arg 需要） | `RMISelDAGToDAG.cpp` `MaterializeMemOperands` |

> 顺带修复的两个旧后端缺陷（M6 变参测试暴露）：
> 1. **参数寄存器 COPY 被删**：调用指令把 r21–r28 列在 `Defs`（调用破坏）里却从未声明
>    为使用，-O0 的 FastRA 会把"写参数寄存器"的 COPY 当成死定义删掉——当一个值同时
>    喂两个参数寄存器时（如 `rm_write(1, "\n", 1)` 的 fd 与 len 都是常数 1）参数丢失。
>    修复：调用指令把实际使用的参数寄存器作为**隐式使用**（与 AVR 后端同一模式）。
> 2. **i8/i16 截断存储无法选择**：`char` 变量的 `store i8` 在合法化后是截断存储，旧
>    选择器直接放弃该节点导致 store 被静默丢弃；修复：`sb/sh` 天然只写低 8/16 位，
>    直接支持全部窄类型存储。

## 验收

```bash
bash _tools/m6-hello.sh        # hello world（write 系统调用）
bash _tools/m6-hello-diff.sh   # rmsim vs spike-rm 差分（平面镜像）
bash _tools/m6-libc.sh         # libc-lite：puts/print_int/print_hex/malloc+brk，两个模拟器输出逐字节一致
bash _tools/m6-varargs.sh      # 栈参数（11 参数）+ 变参 printf：rmsim == spike-rm == 期望文本，exit 0
bash _tools/m6-varargs-opt.sh  # 同上，clang -O2 + llc -O2（验证 -O2 的 va_list 地址折叠）
```

## 后续（M6 路线）

1. ~~read/open/close/fstat/lseek~~（已完成）、~~argv/envp~~（已完成）、~~栈参数/变参~~（已完成）；
2. musl/newlib 级 libc 端口（需要 `va_copy`、struct 按值传参、long double 等更完整的 ABI）、动态加载（远期）；
3. 内核（RM Linux 端口）与用户态/内核态切换、异常/中断模型。

## 变参 ABI 未覆盖的部分（已知缺口）

- `va_copy`：LLVM 的 `ISD::VACOPY` 目前是 Expand（会报 unsupported），M6 测试未使用；
- struct/union 按值作为可变参数（前端会走 `llvm.va_arg` + 间接传递路径，未实现）；
- `long double` / f128、`%f` 浮点打印（va_list 游标本身支持 f64，只是 libc 未提供格式化）；
- 命名参数超过 8 个时与调用者约定一致（`vsum9` 覆盖 9 个命名参数），但更多命名参数
  + 大量可变参数的组合未专门测试。