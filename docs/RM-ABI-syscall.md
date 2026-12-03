# RM 系统调用 ABI（用户态，v0）

> 状态：M6 第一版（2026-12-04）。当前由 spike-rm / rmsim 的 `--syscall` 模式实现，尚无内核；编号沿用 Linux RISC-V。

## 约定

| 项 | 约定 |
|---|---|
| 指令 | `ecall`（SYS 类 imm18=0） |
| 系统调用号 | **r28** |
| 参数 | r21–r26（第一至第六参数） |
| 返回值 | **r21**（负数 = -errno；成功返回非负结果） |
| 默认行为 | 无 `--syscall` 时：ecall = 停机，退出码 = r21 & 0xff（保持旧测试兼容） |
| 寄存器破坏 | 除 r16(ra)/r18(sp) 外全部视为调用破坏（与 BL 的 Defs 列表一致） |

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

- `RM-Compiler/tests/m6/libc.c`：`strlen/memcpy/memset/puts/putchar/print_int/print_hex/malloc(free)`；
- `RM-Compiler/tests/m6/syscalls2.s`：`rm_write/rm_read/rm_brk/rm_exit` 汇编包装（设置 r28 后 ecall）；
- `RM-Compiler/tests/m6/crt0.s`：`_start` 初始化 sp、调用 main、按 exit 约定停机；
- 平面镜像链接脚本：`_tools/m6/rm-flat.ld`（从地址 0 布局，便于 rmsim/spike-rm 差分）。

## 验收

```bash
bash _tools/m6-hello.sh        # hello world（write 系统调用）
bash _tools/m6-hello-diff.sh   # rmsim vs spike-rm 差分（平面镜像）
bash _tools/m6-libc.sh         # libc-lite：puts/print_int/print_hex/malloc+brk，两个模拟器输出逐字节一致
```

## 后续（M6 路线）

1. read/open/close/fstat/lseek 等基本文件系统调用与 argv/envp 传递；
2. ELF 加载（当前 spike-rm 已可加载 RM ELF；rmsim 平面镜像路径）；
3. musl/newlib 级 libc 端口、动态加载（远期）；
4. 内核（RM Linux 端口）与用户态/内核态切换、异常/中断模型。