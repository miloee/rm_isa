# M7/M8：把 RM 变成可一键编译的 toolchain

> 起点：`clang --target=rm` 报 `unknown target triple 'rm'`，编译流程是三段式
> （clang → .ll → llc → ld.lld），每个新程序都要手工拼 crt0/syscalls/runtime。
> 本轮目标：补齐 driver、binutils、libc、动态链接四块。

## 1. 已完成

### 1.1 clang driver 集成

```
$ clang --target=rm hello.c -o hello        # 一条命令，直出 ET_EXEC
$ clang --target=rm -static-pie hello.c -o hello_pie   # ET_DYN
```

改动点：

| 文件 | 内容 |
|---|---|
| `clang/lib/Basic/Targets/RM.h` / `.cpp` | RMTargetInfo：64 个统一 64 位 GPR、无独立 FP 寄存器文件、`MaxAtomicInlineWidth=64`、`LP64` 类型、`__rm*` 内建宏、ra/sp/c0–c15 别名 |
| `clang/lib/Basic/Targets.cpp` | `Triple::rm` 分发（Linux 用 `LinuxTargetInfo<RMTargetInfo>`） |
| `clang/lib/Driver/Driver.cpp` | RM 走 BareMetal toolchain（直接调 ld.lld，不经 gcc） |
| `clang/lib/Driver/ToolChains/CommonArgs.cpp` | `getLDMOption` 返回 `elf64rm` |

安装脚本：`llvm-target/RM-mc/M7/apply-clang-rm.py`（TargetInfo）与
`apply-clang-rm-driver.py`（driver），都是幂等的。

### 1.2 binutils

`build-rm-lld.sh` 现在同时构建 `llvm-ar` / `llvm-nm` / `llvm-size` /
`llvm-strings`。没有 ar 就做不出 `libc.a`，静态库这条路原本是断的。

### 1.3 musl 静态移植骨架

`llvm-target/RM-mc/M7/musl/arch-rm/` 提供五个架构头：

* `syscall_arch.h` —— RM ABI 是 **系统调用号放 r28、参数 r21–r26、返回值 r21**，
  和 RISC-V 的 a7/a0–a5 不同，必须整套改写。约束写法要用
  `"=r"(x0)` + `"0"(x0)`：匹配约束不能指向 `+r` 操作数。
* `crt_arch.h` —— `_start` 把 sp 当 argc/argv 指针传给 `_start_c`。
* `atomic_arch.h` —— RM 没有 LR/SC 也没有 CAS，单核下用普通 load/store。
* `pthread_arch.h` + `src/thread/rm/tp.c` —— **ABI 没有线程指针寄存器**，
  于是用一个静态 `struct __pthread`，`__get_tp()` 直接返回它的地址；
  `__pthread_self()` 在 `!TLS_ABOVE_TP` 分支下就等于 `__get_tp()`。
  单线程静态可用，不动 ABI，也不需要保留 callee-saved 寄存器。
* `reloc.h` —— `LDSO_ARCH "rm"`。

`install-musl-rm.py` 负责安装并给 configure 加 `rm*) ARCH=rm`。
musl 1.2.5 已验证能 configure 出 `ARCH = rm` 并进入编译阶段。

### 1.4 后端两处 ISel 缺口

* **INLINEASM / INLINEASM_BR**：musl 的 `ecall` 包装全靠内联汇编。框架在
  `SelectionDAGISel::Select_INLINEASM` 里处理，但那是 private 成员，而 RM 的
  `Select` 完整覆盖了框架分发，所以照抄这段逻辑。
* **MDNODE_SDNODE / PREFETCH**：直接标记已选择。

没有这两条，musl 一个文件都编不过。

### 1.5 lld 动态链接重定位（M8 起步）

`RM.def` 增加 `R_RM_RELATIVE(9) / GLOB_DAT(10) / JUMP_SLOT(11) / IRELATIVE(12)`；
lld 的 RM 后端登记 `pltRel/relativeRel/iRelativeRel/symbolicRel`，`relocate()`
按 64 位写，并补了 `getImplicitAddend`。

静态 PIE 已经能跑（ET_DYN + 全 PC-relative codegen）。带数据指针的 PIE
（`int *p = &x;`）现在会得到 lld 的明确诊断，而不是静默错链。

## 2. 尚未完成

**musl 全量编译**卡在一个后端缺口上：

```
RM ISel: cannot select node [fn=submit] i64 = ExternalSymbol''
```

- 复现：`aio.c` 在 -O1/-O2 下，函数 `submit`。
- 已确认节点是 `CALLR` 的被调者（`RMUSE user=CALLR idx=0`），符号名是空串。
- 已排除：不是 libcall 展开（`RM_LIBCALL_PROBE` 在 ExpandLibCall 处没有触发）。
- 下一步：在 `LowerCall` 里查这个 `ISD::ExternalSymbol` 是谁造的——很可能是
  某条 `getExternalSymbol` 传了空名字，或者 RM 的 LowerCall 对某种被调者形态
  没做 `getTargetExternalSymbol` 转换。

**完整动态链接（.so）**还需要：
1. LLVM 后端 PIC codegen 的 GOT 访问（全局变量经 GOT、函数经 PLT）；
2. lld 的 GOT/PLT 槽分配与 `.got`/`.plt` 段布局；
3. musl 的 ldso（`ldso/rm/`）移植。

静态 PIE 已经够用（musl 的默认构建就是 static-pie），所以 `.so` 可以延后。

## 3. 复现

```bash
# 装 clang 的 RM TargetInfo + driver
python3 llvm-target/RM-mc/M7/apply-clang-rm.py <llvm-src>
python3 llvm-target/RM-mc/M7/apply-clang-rm-driver.py <llvm-src>

# 装 musl 的 arch/rm
python3 llvm-target/RM-mc/M7/install-musl-rm.py third_party/musl-1.2.5

# 一键编译
clang --target=rm -O2 -nostdlib -fuse-ld=lld -Wl,-e,_start crt.o rw.o h.o -o h.elf
```
