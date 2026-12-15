# RM 目标移植到官方 LLVM 23.1.7（补丁与验收）

> 目标：在不修改 `/home/milo/rvv-alt/llvm-project`（打补丁的 RVM16 快照，
> 23.0.0git / rva-e-zc16 分支）的前提下，把 `llvm-target/RM-mc` 的 RM（RISC-V MILO）
> 目标装进**官方 LLVM 23.1.7 release 源码**并完成验收。
>
> RM 源码基线：workspace commit `d82c40e274f117a0a237939bf431a707f36acbef`
> （`llvm-target/RM-mc` 与 HEAD 一致，2026-12-03 23:07）。

## 0. 结论摘要

| 项目 | 结果 |
|---|---|
| 官方版本 | **LLVM 23.1.7**（tag `llvmorg-23.1.7`，commit `6532c21545b74e8dbc62183785d397da73e2442e`，2026-12-01） |
| 官方源码 | `llvm-project-23.1.7.src.tar.xz`，sha256 `dad1251bcc0b96000c6dc68097b571b7de9794cb77c30c0adbd35d297de6923c` |
| 源码树 / 构建树 | `/home/milo/rvv-alt/llvm-official/llvm-project-23.1.7.src` / `/home/milo/rvv-alt/llvm-official/build-official` |
| 构建 | **成功**（X86 + RM，Release，无断言；`llc`/`llvm-mc`/`llvm-readobj`/`llvm-objdump`） |
| MC 编码 | **300/300**（`check-encodings-v13.py`） |
| MC 往返 | **300/300**，助记符精确 300/300（`check-roundtrip-v13.py`） |
| 伪指令/别名 | 31/31（`check-pseudo-v13.py`，附加项） |
| `llc` 生成汇编 | `RM-Compiler/tests/llc-*.ll` **19/19** 成功 |
| llc 端到端 | add/branch/mem/loop/call **5/5 PASS**；FP **11/11 PASS**；fp16 **4/4 PASS** |
| 版本证据 | `llc --version` / `llvm-mc --version` 均为 `LLVM version 23.1.7`（非 23.0.0git） |
| 树内补丁 | 7 个核心文件（见 §3.2）+ 1 个新文件 `ELFRelocs/RM.def`（随目标源码安装） |

## 1. 官方源码获取与校验

GitHub 的 git 协议与 `github.com`/`codeload` 在本环境不通（`api.github.com` 与
`raw.githubusercontent.com` 可达）。官方 release 资产用清华 TUNA 的 GitHub-release
镜像获取（内容为 GitHub release 的同一文件）：

```bash
# 工作目录: /home/milo/rvv-alt/dl
curl -L -o llvm-project-23.1.7.src.tar.xz \
  'https://mirrors.tuna.tsinghua.edu.cn/github-release/llvm/llvm-project/LLVM%2023.1.7/llvm-project-23.1.7.src.tar.xz'
curl -L -o llvm-project-23.1.7.src.tar.xz.sig \
  'https://mirrors.tuna.tsinghua.edu.cn/github-release/llvm/llvm-project/LLVM%2023.1.7/llvm-project-23.1.7.src.tar.xz.sig'
sha256sum llvm-project-23.1.7.src.tar.xz
# dad1251bcc0b96000c6dc68097b571b7de9794cb77c30c0adbd35d297de6923c  (179,158,188 bytes)
xz -t llvm-project-23.1.7.src.tar.xz        # OK
mkdir -p /home/milo/rvv-alt/llvm-official
tar -xf llvm-project-23.1.7.src.tar.xz -C /home/milo/rvv-alt/llvm-official
# => /home/milo/rvv-alt/llvm-official/llvm-project-23.1.7.src
```

校验结果：

* tag 与 commit 由 `GET api.github.com/repos/llvm/llvm-project/releases/latest` 与
  `git/ref/tags/llvmorg-23.1.7` 确认：tag 对象 `93e9f48a...`，指向 commit
  `6532c21545b74e8dbc62183785d397da73e2442e`。
* `cmake/Modules/LLVMVersion.cmake` 为 `23 / 1 / 7`；
* 关键文件与 `raw.githubusercontent.com/llvm/llvm-project/llvmorg-23.1.7/` 逐字节一致
  （已比对 `cmake/Modules/LLVMVersion.cmake`、`llvm/include/llvm/TargetParser/Triple.h`
  的 sha256，`llvm/CMakeLists.txt` 亦 diff 为空）；
* release 资产附带 GPG 签名文件 `llvm-project-23.1.7.src.tar.xz.sig`（119 字节）。

> 未修改既有快照树 `/home/milo/rvv-alt/llvm-project`（23.0.0git, rva-e-zc16），
> 官方树独立于 `/home/milo/rvv-alt/llvm-official`。

## 2. 目录布局

```
/home/milo/rvv-alt/
├── llvm-official/
│   ├── llvm-project-23.1.7.src/        # 官方 23.1.7 源码（打补丁后）
│   │   └── llvm/lib/Target/RM/         # 从 llvm-target/RM-mc 安装
│   └── build-official/                 # 构建目录
│       ├── bin/{llc,llvm-mc,llvm-readobj,llvm-objdump}
│       ├── include/llvm/Config/AsmPrinters.def   # 含 LLVM_ASM_PRINTER(RM)
│       └── rebuild-script.log
└── dl/llvm-project-23.1.7.src.tar.xz{,.sig}
```

## 3. 移植内容

### 3.1 目标源码安装（RM-mc → `llvm/lib/Target/RM`）

由 `llvm-target/RM-mc/build-official-23.1.7.sh` 自动完成：

1. 复制 `llvm-target/RM-mc/`，剔除开发用文件（`M4/`、`patches/`、`utils/`、
   `README.md`、`build-*.sh`）；
2. **AsmPrinter 必须位于 target 根目录**：LLVM 的 CMake 用
   `file(GLOB "<target dir>/*AsmPrinter.cpp")` 生成 `llvm/Config/AsmPrinters.def`；
   RM 源码把实现放在 `CodeGen/`，并由 `CodeGen/CMakeLists.txt` 以
   `../RMAsmPrinter.cpp` 编译。安装时把 `CodeGen/RMAsmPrinter.{cpp,h}` 移到 target 根目录。
   （缺少此步时 `llc` 会报 `target does not support generation of this file type`。）
3. `M4/ELFRelocs/RM.def` → `llvm/include/llvm/BinaryFormat/ELFRelocs/RM.def`
   （`R_RM_*` 等重定位编号，当前 10 种）。

### 3.2 核心树补丁 `llvm-target/RM-mc/patches/llvm-official-23.1.7.patch`

统一 diff（`patch -p1` 可用），共 7 个文件：

| 文件 | 改动 | 原因 |
|---|---|---|
| `llvm/CMakeLists.txt` | `LLVM_ALL_EXPERIMENTAL_TARGETS` 增加 `RM` | 允许 `-DLLVM_EXPERIMENTAL_TARGETS_TO_BUILD=RM` |
| `llvm/include/llvm/TargetParser/Triple.h` | `ArchType` 增加 `rm`（`LastArchType = rm`） | `-triple=rm` / `-mtriple=rm` 解析 |
| `llvm/lib/TargetParser/Triple.cpp` | `rm` 的 arch 名、prefix、LLVM name、parseArch、默认 ELF 格式、指针位宽、32/64 位变体、默认异常处理 | 同上 |
| `llvm/lib/TargetParser/TargetDataLayout.cpp` | `case Triple::rm` → `e-m:e-p:64:64-i64:64-i128:128-n32:64-S128` | RM 数据布局 |
| `llvm/include/llvm/BinaryFormat/ELF.h` | `EM_RM = 0xCD52`（0x8000+ 处理器特定区 + 'RM'）；在 Xtensa 之前加 `#include "ELFRelocs/RM.def"` 的枚举 | RM 目标文件 e_machine + 重定位枚举 |
| `llvm/lib/Object/ELF.cpp` | 重定位名 `case ELF::EM_RM` | `llvm-readobj -r` 显示 `R_RM_*` 名称 |
| `llvm/include/llvm/Object/ELFObjectFile.h` | `getArch()` → `Triple::rm`；`getFileFormatName()` → `"elf64-rm"` | `llvm-objdump` 识别 RM 目标文件（否则 `unknown--`） |

### 3.3 23.0.0git → 23.1.7 的 API/构建差异（共 2 处代码级 + 1 处构建布局）

1. **`Twine` 头文件依赖**（MC API 差异）：23.1.7 的 `MCObjectWriter.h` 只前向声明
   `Twine`，`MCObjectTargetWriter::reportError(SMLoc, const Twine &)` 的调用点需要完整类型。
   `RMELFObjectWriter.cpp` 增加 `#include "llvm/ADT/Twine.h"`（工作区源码已含）。
2. **TableGen calling-convention 宏**（TableGen 差异）：23.1.7 的
   `-gen-callingconv` 生成内容由 `GET_CALLING_CONV_IMPL` 门控
   （23.0.0git 只按 `GET_CC_REGISTER_LISTS` 反向门控、实际上无条件生成）。
   `RMISelLowering.cpp` 同时定义 `GET_CALLING_CONV` 与 `GET_CALLING_CONV_IMPL`，
   两个版本都能编译（脚本自动补齐）。
3. **`AsmPrinters.def` 的 target 根目录 glob**：见 §3.1 第 2 条（安装布局问题，非 API）。

其余（SelectionDAG/TargetLowering 签名、`AsmPrinter` 构造函数、MC 层 API）在 23.1.7 上
**无需改动**；RM 目标源码按 23.0.0git 原样编译通过。

构建系统注意：本机 WSL 未安装 ninja，使用 `Unix Makefiles` + `make -j16`
（CMake 3.28.3，GCC 13.3.0，`-std=c++17`）。

## 4. 构建

一键脚本：`bash llvm-target/RM-mc/build-official-23.1.7.sh`
（已在本机端到端跑通，日志：`/home/milo/rvv-alt/llvm-official/rebuild-script.log`）。
核心命令：

```bash
LLVM_SRC=/home/milo/rvv-alt/llvm-official/llvm-project-23.1.7.src
BUILD=/home/milo/rvv-alt/llvm-official/build-official
cmake -S "$LLVM_SRC/llvm" -B "$BUILD" -G "Unix Makefiles" \
  -DCMAKE_BUILD_TYPE=Release \
  -DLLVM_TARGETS_TO_BUILD='X86;RM' \
  -DLLVM_EXPERIMENTAL_TARGETS_TO_BUILD=RM \
  -DLLVM_ENABLE_PROJECTS='' \
  -DLLVM_ENABLE_ASSERTIONS=OFF \
  -DLLVM_INCLUDE_TESTS=OFF -DLLVM_INCLUDE_EXAMPLES=OFF \
  -DLLVM_INCLUDE_BENCHMARKS=OFF -DLLVM_INCLUDE_DOCS=OFF \
  -DLLVM_ENABLE_LIBXML2=OFF -DLLVM_ENABLE_ZLIB=OFF -DLLVM_ENABLE_ZSTD=OFF \
  -DLLVM_BUILD_UTILS=OFF -DLLVM_BUILD_TOOLS=ON
make -C "$BUILD" -j16 llvm-mc llc llvm-readobj llvm-objdump
```

（`LLVM_TARGETS_TO_BUILD` 里同时含 `RM` 与 `LLVM_EXPERIMENTAL_TARGETS_TO_BUILD=RM`
是安全的：LLVM 的 CMake 会对合并后的列表 `list(REMOVE_DUPLICATES)`。）

构建产物（2026-12-03 23:16）：

```
75824640  bin/llc
 8360688  bin/llvm-mc
14579720  bin/llvm-objdump
10396352  bin/llvm-readobj
```

## 5. 验收结果

### 5.1 版本（官方 release，非 patched snapshot）

```console
$ /home/milo/rvv-alt/llvm-official/build-official/bin/llc --version
LLVM (http://llvm.org/):
  LLVM version 23.1.7
  Optimized build.
  Default target: x86_64-unknown-linux-gnu
  Host CPU: raptorlake

  Registered Targets:
    rm     - RM (RISC-V MILO)
    x86    - 32-bit X86: Pentium-Pro and above
    x86-64 - 64-bit X86: EM64T and AMD64

$ .../bin/llvm-mc --version
LLVM (http://llvm.org/):
  LLVM version 23.1.7
  Optimized build.
  Registered Targets:
    rm     - RM (RISC-V MILO)
    ...
```

对比：快照树 `build-rm/bin/llc --version` 为 `LLVM version 23.0.0git`。

### 5.2 MC 层：300/300 编码 + 300/300 往返（+31/31 伪指令）

```console
$ python3 /mnt/d/dsh_workspace/_tools/check-encodings-v13.py \
    /mnt/d/dsh_workspace/RM-Test-Vectors-v13.csv \
    /home/milo/rvv-alt/llvm-official/build-official/bin/llvm-mc
total: 300 pass: 300 mismatch: 0 unsupported/error: 0
ALL 300/300 VECTORS PASS

$ python3 /mnt/d/dsh_workspace/_tools/check-roundtrip-v13.py \
    /mnt/d/dsh_workspace/RM-Test-Vectors-v13.csv \
    /home/milo/rvv-alt/llvm-official/build-official/bin/llvm-mc
total: 300 pass: 300 mnemonic-exact: 300 mismatch/error: 0
ALL 300/300 ROUNDTRIP PASS

$ python3 /mnt/d/dsh_workspace/_tools/check-pseudo-v13.py \
    /home/milo/rvv-alt/llvm-official/build-official/bin/llvm-mc
pseudo/alias: 31/31 pass
```

（两个验收脚本均接受可选的 `llvm-mc` 路径参数，无需改动脚本；默认仍指向快照构建，
不影响既有快照验收。）

### 5.3 llc 生成汇编

```console
$ .../bin/llc -mtriple=rm -O0 /mnt/d/dsh_workspace/RM-Compiler/tests/llc-add.ll -o -
	.file	"llc-add.ll"
	.text
	.globl	f                               # -- Begin function f
	.type	f,@function
f:                                      # @f
# %bb.0:
	add r21, r21, r22
	jalr r0, r16, 0
.Lfunc_end0:
	.size	f, .Lfunc_end0-f
                                        # -- End function
	.section	".note.GNU-stack","",@progbits
```

`RM-Compiler/tests/llc-*.ll` 共 19 个（add/branch/mem/FP/f16/bf16/global 等）全部
成功生成非空汇编：**19/19 pass, 0 fail**。

### 5.4 llc 端到端（rmsim 模拟器验证返回值）

以 `RM_LLC=/home/milo/rvv-alt/llvm-official/build-official/bin/llc` 运行
`RM-Compiler/tools/run-llc-*.mjs`（runner 已支持 `RM_LLC` 环境变量）：

```
run-llc-add.mjs     RESULT: PASS (r21 = 7)
run-llc-branch.mjs  g(-5) -> -1, g(5) -> 1, RESULT: PASS
run-llc-mem.mjs     RESULT: PASS (load/store 往返 = 42)
run-llc-loop.mjs    RESULT: PASS (sum(5) = 15)
run-llc-call.mjs    RESULT: PASS (caller(21) = 43)
run-llc-fp.mjs      RESULT: 11/11 PASS   (fpmix/fpcmp/fpcvt/fpsqrt/fpmin/fpabs/f32add/f32mul/fpmem/fpcall/fmuladd)
run-llc-fp16.mjs    RESULT: 4/4 PASS     (f16add/bf16add/f16ext/f16round)
```

### 5.5 ELF 目标文件（附加验证）

```console
$ .../bin/llvm-mc -triple=rm -filetype=obj one.s -o one.o
$ .../bin/llvm-readobj --file-headers one.o
Format: elf64-rm
Arch: rm
Machine: 0x4D52            # EM_RM
$ .../bin/llvm-objdump -d one.o
/tmp/one.o:	file format elf64-rm
0000000000000000 <.text>:
       0: 54 00 00 20  	addi r8, r0, 5
```

## 6. 重建步骤（官方 23.1.7）

```bash
# 1) 取得官方源码（见 §1），解压到 /home/milo/rvv-alt/llvm-official/llvm-project-23.1.7.src
# 2) 安装 RM target + 打核心补丁 + 配置 + 构建（一条命令）
cd /mnt/d/dsh_workspace/llvm-target/RM-mc
bash build-official-23.1.7.sh
# 3) 验收
MC=/home/milo/rvv-alt/llvm-official/build-official/bin/llvm-mc
python3 /mnt/d/dsh_workspace/_tools/check-encodings-v13.py  /mnt/d/dsh_workspace/RM-Test-Vectors-v13.csv "$MC"
python3 /mnt/d/dsh_workspace/_tools/check-roundtrip-v13.py  /mnt/d/dsh_workspace/RM-Test-Vectors-v13.csv "$MC"
python3 /mnt/d/dsh_workspace/_tools/check-pseudo-v13.py "$MC"
# llc 端到端（Windows 侧 node）
cd /mnt/d/dsh_workspace/RM-Compiler
RM_LLC=/home/milo/rvv-alt/llvm-official/build-official/bin/llc node tools/run-llc-fp.mjs
```

脚本对重复执行是幂等的：核心补丁以 `Triple.h` 中的 `RM (RISC-V MILO)` 标记判断，
两处 release 适配用 `grep` 守卫，target 目录每次重新安装。

## 7. 已知差距 / 后续

1. **lld 未构建**：本次 `LLVM_ENABLE_PROJECTS=''`，只构建 llvm-mc/llc/readobj/objdump；
   M4 的 `ld.lld` RM 支持（`M4/lld/ELF/Arch/RM.cpp` + `M4/apply-llvm-m4.py` 的
   lld 部分）由并行任务负责，未在本树启用。llvm-mc/llc 的 ELF 目标文件与 RELA
   重定位定义已包含在本构建中。
2. **RM 源码基线**是 `llvm-target/RM-mc` 的 commit `d82c40e`（M4 工作已提交）。
   若后续 RM-mc 继续演进，重新执行 §6 脚本即可同步；核心补丁一般无需变化
   （除非新增核心头依赖）。
3. `llvm-readobj` 对 RM 已显示 `Format: elf64-rm, Arch: rm, Machine: 0x4D52`；
   `llvm-objdump` 可反汇编 RM 目标文件。
4. `llc` 运行时会向 stderr 打印 `DBG_FL prologue/epilogue` 调试行（来自
   `RMFrameLowering`，快照构建同样存在），不影响输出与验收；后续应移除。
5. 未运行 LLVM 官方 lit 测试套件（本次未构建 `check-llvm`）；验收以项目脚本为准。
6. 构建使用 `make` 而非 ninja（WSL 未安装 ninja）；如安装 ninja 可把
   `-G "Unix Makefiles"` 换成 `-G Ninja`。
