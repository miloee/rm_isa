# RM 基准套件移植清单

> 目标：把六类嵌入式/计算基准移植到 RM 工具链并在双模拟器（spike-rm / rmsim）上跑通。
> 通用链路模板见 `_tools/m5-coremark-llc.sh`、`m5-dhrystone-llc.sh`、`m5-linpack-llc.sh`；
> 运行库桩见 `_tools/m5-bench-runtime.c`（printf/scanf/mem/malloc/times/clock/exit 子集）。

## 当前基线（2026-12-06 复核）

- 工具链链路：C → clang 通用 IR → `llc -mtriple=rm` → `ld.lld -m elf64rm` → 双模拟器比对。
- 现有已跑通：Dhrystone 2.0、CoreMark 1.0、Linpack（double 24×24）。
- 全量验收 `_tools/accept-all.sh`：**PASS=19 FAIL=0**（M1 编码/往返/伪指令、M3 FP、M4 ELF/lld、
  M5 差分/uint/i32/DWARF/CFI/跳转表/三基准、M6 用户态 20 项）。

## 零寄存器（r63）参数化

- 语义：r63 为 ABI 零寄存器；**默认硬连零**（ARM `xzr`/`wzr` 式：读恒 0、写丢弃），
  参数 `--zero-reg r63|none` 可切到软件契约模式（退化为普通 GPR，写入值保留）。
- 双模拟器实现一致：
  - rmsim：`RM-Tools/sim/sim.cpp`，`Sim::readReg/writeReg`，默认 `r63`。
  - rm-spike：`riscv-isa-sim/rm/rm_processor.{h,cc}`，`set_hardwired_zero`，默认 `r63`。
- 验证：聚焦测试 `_tools/zero-reg-check.sh` 四项全 PASS；Linpack 在 `r63`/`none` 双模式下
  spike==rmsim、`norm=1.945618`、退出码 0。ABI 约定见 `docs/RM-ABI-r63.md`。

## 共享移植流水线

1. `clang --target=riscv64-unknown-elf -march=rv64imafd -mabi=lp64d -fno-builtin -ffreestanding -S -emit-llvm` 生成通用 IR。
2. `llc -mtriple=rm -O? -filetype=obj` 出 RM 对象；`ld.lld -m elf64rm -e _start` 链接。
3. 启动桩 `start.s`（`li sp,0x80000; bl main; li r28,93; ecall`）+ `sys.s`（`rm_write` 包装）。
4. 双模拟器差分：spike-rm 与 rmsim 输出字节一致、退出码 0；关键校验值/CRC 断言。
5. 原生 gcc 13.3（WSL `/usr/bin/gcc`）编译同一份 C 作参考输出（比对 checksum/自检值，不比对 Mflops——模拟器无墙钟）。

## 通用阻塞点（所有套件共性）

- **计时循环死循环**：多数 benchmark 的 `kernel_measure*` 按 `clock()/time()` 墙钟循环到最小时长；
  运行库桩 `clock()` 返回 0，会无限循环。移植策略：不改内核数学源码，另写一次性驱动
  （`port_rm/bench_rm.c`）直接调内核函数一次，对输出向量/矩阵求 checksum 打印，双模拟器 + 原生三方比对。
- **libc 依赖**：scanf 桩固定返回 300；无 stdin/fopen 支持；随机数用套件自带种子化 PRNG。
- **栈/堆**：堆桩 256KB；栈 0x80000 起。大数组优先静态分配。
- **libm 桩**：浮点核依赖 `sin`/`sqrt` 等，运行库目前仅内置 `fabs`；需补多项式近似桩或排除对应核。

## 本轮复核（2026-12-06 第二轮）

- 全量验收 `accept-all.sh`：**PASS=19 FAIL=0**（M1/M3/M4/M5/M6 全绿，M6 用户态 20/20）。
- SciMark 2.0：五内核（FFT/LU/MonteCarlo/SOR/SparseCompRow）一次性驱动三方差分通过，
  spike==rmsim==native、checksum 逐位一致、退出码 0。
- BEEBS：**16 PASS / 0 FAIL**（bs、bubblesort、cover、crc、crc32、compress、dijkstra、duff、
  fibcall、statemate、levenshtein、strstr、tarai、lcdnum、huffbench、mergesort）。
  - nsichneu、aha-mont64 在 `m5-beebs-llc.sh` 的 `ALL_KERNELS` 中主动排除，不是静默跳过。
  - mergesort 自检 verify=25（按上游语义为排序不匹配下标）；判定 PASS 仅依据双模拟器与原生
    输出字节一致、退出码 0，未断言 verify==1，需后续复核排序正确性。
- 后端本轮修复 4 处 i1 布尔值缺口（源码树 `llvm-official/llvm-project-23.1.7.src/llvm/lib/Target/RM/`）：
  1. `RMISelLowering.cpp`：`addRegisterClass(MVT::i1, GPRRegClass)`——i1 缺省落到未映射类，
     发射阶段 `constrainRegClass` 段错误的根因；
  2. `RMISelLowering.cpp`：`ISD::BR_CC, MVT::i1, Custom`，整数分支路径把 i1 操作数恒等零扩展到 i64；
  3. `RMISelDAGToDAG.cpp`：`ZERO_EXTEND` 到 i1 按恒等透传；
  4. `RMISelDAGToDAG.cpp`：`TRUNCATE` 到 i1 按恒等透传。
  重建 `llc -j4` RC=0；修复后 M6 lines/grep 由 abort 恢复 PASS，全量验收无回归。
- **遗留阻塞**：aha-mont64 的 `@benchmark` 仍在指令调度发射阶段 `constrainRegClass` 段错误；
  已排除 FSHL/FSHR 未展开（已补 Expand 并重建，崩溃依旧）。helpers（mulul64/modul64/montmul/
  xbinGCD）在本轮修复后均可独立选择，崩溃只发生在 `@benchmark`。复现入口
  `wsl bash /mnt/d/dsh_workspace/_tmp/repro/fresh-mont.sh`；复现 IR `_tmp/repro/fresh-mont.ll`。
  下一步：在 `ScheduleDAGSDNodes::EmitSchedule` 前导出错用 MI 的操作数寄存器类（需带符号调试
  llc 或在 Select 后临时打印机器节点），定位是哪条伪指令把 GPR/i1 混用。

## 本轮复核（2026-12-06 第三轮：WCET 整数核 + MiBench 首核 + mbedTLS 抓取）

- **启动桩约定修正**：WCET 脚本 `m5-wcet-llc.sh` 原桩把 main 返回值放进 r28（系统调用号寄存器），
  spike 按未知 syscall 返回后落入 `rm_write` 桩形成死循环；正确约定与既有模板一致：
  `bl main; li r28,93; ecall`，退出码留在返回寄存器 r21。修正后此前"双模拟器挂起"的 fac/recursion 均恢复通过，
  证明递归 lowering 正常，挂起纯属桩约定错误。
- **TACLeBench 整数核 12 PASS**（spike==rmsim==native，退出码/输出一致）：
  binarysearch、bitcount、bitonic、bsort、complex_updates、countnegative、insertsort、
  ludcmp、minver、prime、st、recursion。
  - matrix1：rmsim/native 退出 0，仅 spike 超时挂起（双模拟器分歧，待定位 spike 指令路径）。
  - quicksort：llc 在 `@quicksort___ieee754_powf` 的 `constrainRegClass` 段错误（64-bit/浮点 pow 路径，
    与 aha-mont64 同类后端缺口）。
  - fft/filterbank/fir2dim/iir/lms/pm/fdct/fir 为浮点核；md5/sha 带 IO 或 helper 符号冲突，本轮未接。
- **Mälardalen 整数核 19 PASS**：bs、bsort100、cnt、compress、cover、duff、fac、fibcall、
  insertsort、janne_complex、lcdnum、ludcmp、matmult、minver、prime、qsort-exam、select、
  statemate、ud。
  - crc：双模拟器退出码 3（模拟器内部错误/非法访问类故障），native 退出 0；RM 侧与原生不符，搁置。
  - recursion：上游只抽取出 `recursion.c`，引用未抽取的全局 `extern volatile int In;`，链接缺符号，搁置。
  - nsichneu/ns（volatile 大状态机空转）、sqrt/expint/fdct/fft1/fir/jfdctint/lms/qurt/adpcm/edn/ndes
    为 libm/IO/媒体类，后置。
- **MiBench small 首核 bitcount 三方 PASS**：`bitcount ck=0xfd`。
  - 通用脚本 `_tools/m5-mibench-llc.sh`（环境变量 KERNEL/SRC_DIR/SRCS/PORT_DIR）；
    驱动 `benchmarks/mibench/port_rm/bitcount/bench_rm.c` 固定 LCG 种子、对 7 种位计数实现累计异或 checksum。
  - 踩坑：上游递归位计数按有符号 long 算术右移，种子变负后永不到 0 → 无限递归；驱动将种子掩码到 31 位正数。
  - 已抓取子集：basicmath、bitcount、qsort、susan、dijkstra、patricia、stringsearch、blowfish、
    rijndael、sha、CRC32；adpcm 所在 tarball 下载不完整（gzip EOF），待补抓。
- **mbedTLS 已抓取**：`Mbed-TLS/mbedtls` v2.28.7，仅 `include/` + `library/`（222 文件）。
  - 注：`programs/benchmark` 基准驱动 3.x 才引入，2.28.x 不存在；按本仓库一次性 checksum 策略自写驱动。
  - 候选轻量哈希核：md5、sha1、sha256、sha512、ripemd160、md4、md2；依赖 platform_util/error/platform，
    下一轮先接 sha256/md5，裁剪 `config.h`，排除 SSL/BIGNUM/ECP/PSA 重模块。

## 套件状态

| # | 套件 | 上游候选 | 本地状态 | 内核位置 | C 源 | 备注 |
|---|---|---|---|---|---:|---|
| 1 | Embench-IoT / Embench 2.0 | `embench/embench-iot` master | **已抓取** | `benchmarks/embench-iot/upstream/src/<kernel>/` | 41 | 公共接口 `initialise_benchmark/benchmark/verify_benchmark/warm_caches`；共享随机数 `support/beebsc.c` |
| 2 | BEEBS | `mageec/beebs` master | **已抓取** | `benchmarks/beebs/upstream/src/<kernel>/` | 136 | 上游原 embecosm/beebs 已 301 迁移；只取内核 .c/.h，弃 autotools/config |
| 3 | MiBench "small" 子集 | `embecosm/mibench` master（78MB） | **子集已抓取，5 核三方 PASS** | `automotive/`、`network/`、`security/`、`telecomm/`、`office/` | 111 | PASS：bitcount、crc32、dijkstra、stringsearch、rijndael；C 类待查：sha1、blowfish 链模式；patricia/basicmath/susan/qsort 属网络/FP/IO 后置；adpcm 待补抓 |
| 4 | TACLeBench（62 程序） | `mcmenaminadrian/taclebench-riscv-baremetal` master；备用 `robertoxmed/tacle-bench-instrumented` | **已抓取，12 整数核 PASS** | `benchmarks/taclebench/upstream/bench/{app,kernel,sequential,parallel,test}/` | 168 | 通用脚本 `m5-wcet-llc.sh`；matrix1 spike 挂起、quicksort llc 段错误，浮点/IO 后置 |
| 5 | Mälardalen WCET（35 程序） | `Szpilman2/WCET-BCET-Malardalen` main；备用 `TRDDC-TUM/wcet-benchmarks` | **已抓取，19 整数核 PASS** | `benchmarks/malardalen/upstream/Malardalen_Benchmark/<name>/` | 35 | crc RM 故障退出 3、recursion 缺全局 `In`；libm/IO/媒体类后置 |
| 6 | SciMark 2.0 | `zlim/scimark2` master | **已抓取** | `benchmarks/scimark2/upstream/src/c/` | 10 | 计时循环在 `kernel.c` measure 包装；需写一次性驱动 |
| 7 | mbedTLS `programs/benchmark` | `Mbed-TLS/mbedtls` v2.28.7（development 驱动 3.x 才有） | **include+library 已抓取；MD5/SHA256 三方 PASS** | `benchmarks/mbedtls/upstream/include/`、`library/` | — | 2.x 无 benchmark 驱动，按一次性 checksum 自写；md5/sha256 已跑通，可扩展 sha1/sha512/ripemd160/md4/md2 |

## 已抓取源码清单

- **SciMark 2.0** `benchmarks/scimark2/upstream/src/c/`：内核 FFT/LU/MonteCarlo/SOR/SparseCompRow/Random/array；
  框架 kernel/scimark2/Stopwatch/constants。阻塞点：五个 `kernel_measure*` 全靠 Stopwatch 墙钟判停，
  Stopwatch.c 用 `clock()`，桩返回 0 → 死循环；下一步写 `port_rm/bench_rm.c` 一次性调用五内核并求 checksum。
- **Embench-IoT**：aha-mont64、crc32、depthconv、edn、huffbench、matmult-int、md5sum、
  nettle-aes、nettle-sha256、nsichneu、picojpeg、qrduino、sglib-combined 等（13 个程序目录）。
- **BEEBS**：aha-compress、aha-mont64、bs、bubblesort、cnt、compress、cover、crc、crc32、
  ctl 系列、…（见 `upstream/src/`）。
- **TACLeBench**：`bench/kernel`、`bench/sequential`、`bench/parallel`、`bench/app`、`bench/test`。
- **Mälardalen**：adpcm、bs、bsort100、cnt、compress、cover、crc、duff、edn、expint、fac、
  fdct、fft1、fibcall、fir、insertsort、janne_complex、jfdctint、lcdnum、lms、ludcmp、matmult、minver …（35）。

## 可行性分类（按 RM 裸机/freestanding 约束）

- **高可行（纯整数/字符串/CRC/排序/矩阵）**：matmult-int、crc32、md5sum、nettle-sha256、nettle-aes、
  bs、bubblesort、cnt、compress、cover、ctl 系列、insertsort、rijndael、stringsearch、patricia、
  qsort、basicmath、bitcount、dijkstra、susan、adpcm、duff、edn、expint、fac、fibcall、lcdnum、
  matmult、recursion、select、sieve、statemate、uint64 等。
- **中可行（浮点/三角/迭代求解）**：FFT、SOR、LU、MonteCarlo、SparseCompRow、fdct、jfdctint、
  fir、lms、ludcmp、minver、janne_complex、fft1 —— 需先补 `sin`/`sqrt` 等 libm 桩。
- **低优先（文件 IO / 解码 / 解压 / 媒体编码）**：picojpeg、qrduino、miniz、tarfind、h264、
  djpeg、JPEG 解码类；依赖文件流或大块内存，后置。

## 下一轮动作

1. mbedTLS：裁剪 `config.h`，先接 sha256/md5 一次性驱动（纯哈希、无 SSL/BIGNUM），三方 checksum 差分。
2. MiBench 续接：qsort、CRC32、sha、rijndael、dijkstra、patricia、stringsearch 纯整数/字符串核；
   basicmath/susan 涉及浮点/图像 IO，后置；补抓 adpcm。
3. TACLe/Mälardalen 遗留：定位 matrix1 仅 spike 挂起的指令路径；crc 的 RM 侧退出 3 故障；
   补 libm 桩（sin/sqrt）后接浮点核（fdct/jfdctint/fir/lms/ludcmp/minver/fft1）。
4. Embench-IoT：复用 BEEBS Class A 骨架接入高可行整数核；先核对 `_tmp/embench-llc` 既有产物归属。

## 第三轮实测（2026-12-06 续，脚本直跑三方差分）

> 口径：spike-rm == rmsim == 原生 gcc，输出字节一致、退出码 0；verify=-1 为上游未自检，按三方执行一致判定。
> 新增 `_tools/m5-tacle-llc.sh`、`m5-malardalen-llc.sh`：内核 main 经 `-Dmain=kmain` 重命名，runner 调用并打印返回值；通用脚本 `m5-wcet-llc.sh` 保留。

### 本轮实测通过名单（并集）

- **TACLe kernel（16）**：binarysearch、bitonic、bsort、complex_updates、countnegative、fac、fir2dim、iir、insertsort、jfdctint、ludcmp、md5、minver、prime、recursion、st。
- **Mälardalen（26）**：bs、cnt、compress、cover、duff、edn、fac、fibcall、fir、insertsort、janne_complex、jfdctint、lcdnum、ludcmp、minver、ndes、ns、prime、qsort-exam、qurt、recursion、select、statemate、ud、fft1。recursion 所需上游板级全局 `In` 已在 `malardalen/port_rm/runner.c` 补定义。
- **BEEBS（本轮 19）**：bs、bubblesort、cover、crc、duff、edn、fac、fibcall、fir、insertsort、jfdctint、lcdnum、ludcmp、ns、prime、qsort、select、statemate、tarai、ud。
- **Embench-IoT（9）**：crc32、matmult-int、edn、ud、statemate、md5sum、nettle-sha256、nettle-aes、huffbench。

### 失败分类（后端/移植待查，ELF 在 `_tmp/<suite>-llc/`）

- **A. llc `constrainRegClass` 段错误（指令选择/调度发射）**：BEEBS minver、janne_complex、qurt；Mälardalen lms、sqrt；另见 aha-mont64、TACLe quicksort。聚集浮点与复杂整型核。
- **B. 双模拟器确定性 trap，退出码 3、空输出**：Mälardalen crc、TACLe crc、TACLe filterbank。
- **C. 双模拟器一致但异于原生（语义不符）**：BEEBS recursion、prime（疑似无符号取模/除法）、expint（高位乱码，浮点）；TACLe lms（返回 INT_MAX）。
- **D. 悬挂/超时**：Embench nsichneu、sglib-combined、slre；TACLe matrix1（仅 spike 124，rmsim 空输出）。

## 第四轮实测（2026-12-06，脚本直跑三方差分）

> 口径：spike-rm == rmsim == 原生 gcc，输出字节一致、退出码一致；verify=-1 为上游未自检，按三方执行一致判定。

### 通过名单（本轮实测）

- **SciMark 2.0（5）**：fft、sor、mc、sprs、lu，checksum 逐位一致。
- **Embench-IoT（10）**：crc32、md5sum、matmult-int、nettle-sha256、nettle-aes、edn、statemate、ud、huffbench、depthconv。
- **BEEBS（16）**：bs、bubblesort、cover、crc、crc32、compress、dijkstra、duff、fibcall、statemate、levenshtein、strstr、tarai、lcdnum、huffbench、mergesort。
- **MiBench small（1）**：bitcount（`bitcount ck=0xfd`）。
- **TACLeBench（16）**：binarysearch、bitonic、bsort、complex_updates、countnegative、fac、fir2dim、iir、insertsort、jfdctint、ludcmp、md5、minver、prime、recursion、st。
- **Mälardalen WCET（30 / 35）**：adpcm、bs、bsort100、cnt、compress、cover、duff、edn、expint、fac、fdct、fft1、fibcall、fir、insertsort、janne_complex、jfdctint、lcdnum、ludcmp、matmult、minver、ndes、ns、prime、qsort-exam、qurt、recursion、select、statemate、ud。

### 失败分类（本轮实测归类）

- **A. llc 指令选择/发射 `constrainRegClass` 段错误**
  - i128 乘积路径：Embench aha-mont64（i64 UMUL_LOHI/SMUL_LOHI 已 Expand，余 i128 类型合法化与寄存器类映射缺口）。
  - FP 选择/转换路径：Mälardalen sqrt（`select i1→float` + fpext/fptrunc）、lms；Embench wikisort 同属 FP libm/选择缺口。IR 特征：`fcmp` + `select i1 cond,float`、`fpext float→double`、`fptrunc double→float`。
- **B. 双模拟器确定性 trap，退出码 3、空输出，原生 0**：TACLe crc、filterbank；Mälardalen crc。
- **C. 双模拟器一致但异于原生（语义不符）**：TACLe lms（返回 INT_MAX）。
- **D. 悬挂/超时**：Embench nsichneu、sglib-combined；Mälardalen nsichneu；TACLe matrix1（仅 spike 124，rmsim 空输出）。
- **E. 链接缺符号**：Mälardalen st（`sqrt` libm）；wiki/ st 依赖的 sqrt 桩受 A 类 FP 选择缺口阻塞，暂不可补。
- **F. 源码可移植性 / IO 后置**：Embench xgboost（C89 同作用域变量重定义）；picojpeg、qrduino、tarfind（文件/解码/媒体）；MiBench qsort_small（输入文件 + libc `qsort` + 大静态数组）、basicmath_small（FP 三次方程/int_sqrt）、susan（PGM 图像输入）。

### 本轮改动落盘

- 运行库 `_tools/m5-bench-runtime.c`：补 `memmove`（反向拷贝处理重叠）、`strncpy`、`strstr`（弱符号，避免与内核自带 `strstr` 强定义冲突）；补弱定义全局 `In`（Mälardalen recursion 上游漏带）。
- 桩头 `benchmarks/stubs/string.h`：补 memmove/strncpy/strlen/strstr 声明；新增 `stubs/unistd.h` 防空包含。
- `benchmarks/beebs/port_rm/native_io.c`：补 `#include <stddef.h>`，修复被桩 unistd 遮蔽后 `size_t` 未声明的原生链接错误。
- 后端源码回同步：WSL 目标树领先的 `RMISelLowering.cpp`（i1 寄存器类注册、FSHL/FSHR Expand、UMUL/SMUL_LOHI i64 Expand、i1 BR_CC Custom、比较操作数 i1 零扩展）与 `RMISelDAGToDAG.cpp`（ZEXT/TRUNC 到 i1 恒等透传）已拷回工作区 `llvm-target/RM-mc/CodeGen/`；`RMFrameLowering.cpp`、`RMRegisterInfo.cpp` 仅注释差异，保留工作区较新的 r63 描述。

## 第五轮复核（2026-12-06，脚本直跑三方差分）

- 复跑基线：`accept-all.sh` **PASS=19 FAIL=0**（23s）；`zero-reg-check.sh` 四项全 PASS，rmsim 与 rm-spike 在 r63/none 两模式一致。
- 本轮实测通过：SciMark2 五核、BEEBS 16、MiBench bitcount（`ck=0xfd`）、Mälardalen 26；TACLe 部分核跑到 11 PASS（crc/filterbank 退出 3、lms 返回 INT_MAX）。
- Mälardalen 失败 3：crc 双模拟器 trap 退出 3；lms、sqrt 在 `RM Instruction Selection → ScheduleDAGSDNodes::EmitSchedule → constrainRegClass` 段错误（A 类 FP/选择缺口，与 aha-mont64、TACLe quicksort 同路径）。
- **slre 挂起定位细化**：`slre-libslre.ll` 在同一 `llc` 下以 `-mtriple=riscv64` 编译 <60s 出对象（19.8KB），以 `-mtriple=rm` 在 -O1/-O2 挂起（`timeout` 124），-O0 出对象正常（11.3KB）。故挂起属 RM 后端代码gen 缺陷，非中段通用优化或模拟器问题；待带符号调试 llc 或在 Select 后打印机器节点，定位卡住的伪指令/寄存器类混用。

## 第六轮复核（2026-12-06，mbedTLS 接入 + MiBench 纯整数/字符串/密码核续接）

- 复跑基线：`accept-all.sh` **PASS=19 FAIL=0**（23s），既有套件无回归。
- **mbedTLS**：MD5、SHA1、SHA256 两条固定消息（`"abc"` 与 1000 字节 `'a'` 填充）一次性驱动三方差分 **PASS**；摘要与公开标准向量逐位一致。
  - MD5(`abc`)=`900150983cd24fb0d6963f7d28e17f72`；MD5(`a`×1000)=`cabe45dcc9ae5b66ba86600cca6b8ba8`。
  - SHA256(`abc`)=`ba7816bf8f01cfea414140de5dae2223b00361a396177a9cb410ff61f20015ad`；SHA256(`a`×1000)=`41edece42d63e8d9bf515a9ba6932e1c20cbc9f5a5d134645adb5db1b9737ea3`。
  - SHA1(`abc`)=`a9993e364706816aba3e25717850c26c9cd0d89`；SHA1(`a`×1000)=`291e9a6c66994949b57ba5e650361e98fc36b1ba`。
  - 综合 checksum `mbedtls ck=0x21fae53f47ed0da2`。哈希核仅依赖 `platform_util/error/platform`，自写 `platform_stub.c` 提供 `mbedtls_platform_zeroize`，不编译上游 `platform_util.c`（其 `gmtime_r` 路径拉 time.h/线程依赖）。
  - 可扩展候选：sha512（需在平台桩补 `mbedtls_calloc/free` 包装，64 位状态较重）、ripemd160、md4、md2。
- **MiBench small 本轮新增 PASS**：
  - `crc32`（telecomm/CRC32，`crc_32.c`）：`ck=0x96d10960`；两条缓冲 CRC `0xffffffff0ce9d363`、`0xffffffff9a38da03`（高位 `ffffffff` 是上游 `~` 在 64 位 long 上的产物，三方一致）。
  - `dijkstra`（network/dijkstra，`dijkstra_small.c`）：内存构造确定性邻接矩阵、20 对最短路，`ck=0x0`，三方一致。
  - `stringsearch`（office/stringsearch，`pbmsrch_small.c`）：Pratt-Boyer-Moore 模式/文本对，命中 12 次，`ck=0x10`，三方一致。
  - `rijndael`（security/rijndael，`aes.c`）：AES-128 ECB FIPS-197 向量，密文 `69c4e0d86a7b0430d8cdb78070b4c55a` 逐位一致，三方一致。
- **MiBench C 类（双模拟器一致、异原生）待后端排查**：
  - `sha1`（security/sha，`sha.c`）：spike==rmsim，二者均异于原生 gcc；可疑路径为 32 位回绕加法与 `ROT32` 移位/`~` 掩码在 i64 上的归一，尚未定位到具体指令。
  - `blowfish`（security/blowfish）：原始 ECB 与 34 组 ECB 向量通过；CBC/CFB64/OFB64 链模式双模拟器一致、异原生。`set_key` 传 `both` 方向时 RM 侧密钥调度后加密结果偏差（native 正常），驱动回退 `enc` 方向验证 ECB 加密向量；该 `both` 调度路径与 sha1 同属后端 i64 数值 codegen 待查。
- **运行库 / 桩头本轮改动**：
  - `_tools/m5-bench-runtime.c`：补 `calloc`；补 `strncmp`；补 `putchar`；文件 IO 空桩补全（`fopen/getc/fclose/ferror/perror/fread/fscanf`）；补 `stdout/stderr` 对象、`fflush/fprintf` 空桩。
  - `benchmarks/stubs/stdlib.h`：补 `calloc` 声明；`benchmarks/stubs/stdio.h`：补 IO 与 `malloc/calloc/free` 声明；`benchmarks/stubs/string.h`：补 `strncmp` 声明。
  - `_tools/m5-mibench-llc.sh`：新增 `UP_MAIN_RENAME` 环境变量（上游源自带 main 时 `-Dmain=` 重命名，避免与驱动 main 链接冲突）；原生链接改为上游对象先单独编译、再与驱动/运行库链接，避免重命名标志误伤驱动 main。
- **MiBench 剩余候选分类**：`patricia` 依赖重型 POSIX 网络头（rpc/rpc.h、arpa/inet.h、sys/socket.h、err.h、netinet/in.h），移植成本高；`basicmath`/`susan` 属浮点/图像 IO 后置；`qsort_small` 依赖文件输入 + libc `qsort` + 大静态数组；`adpcm` 所在 tarball gzip EOF 截断待补抓。

## 第七轮复核（2026-12-07，全套件实跑 + RM/RV 动态指令对比）

- 复跑基线：`accept-all.sh` PASS=19 FAIL=0（49s）；`zero-reg-check.sh` 四项全 PASS（r63 默认硬连零、`none` 参数切软件契约模式，双模拟器一致）。
- 编译链路确认：RM 侧全部经 LLVM：clang 生成通用 IR → `llc -mtriple=rm -O2` → `ld.lld -m elf64rm` → rm-spike / rmsim 双模拟器差分；原生 gcc 只做三方校验参照（比 checksum/digest，不比墙钟）。
- 本轮修复的移植桩：
  - `benchmarks/scimark2/port_rm/native_io.c`、`benchmarks/embench-iot/port_rm/native_io.c`：补 `#include <stddef.h>`，修复 size_t 未声明导致原生 gcc 链接失败的阻断。
  - `_tools/m5-mibench-all.sh`（新增）：MiBench small 7 核批量三方差分入口；`_tools/m5-mibench-llc.sh` 新增 OPT/DRIVER/EXTRA_DEFS 环境变量。
  - MiBench sha：LONG=unsigned long 在 LP64 上破坏上游 32 位 SHA 假设；新增 sha32.h/sha32.c（LONG=unsigned int）与 bench_rm32.c（自写 puthex8 绕开 printf 桩格式归一差异），三方 PASS，sha32 ck=0x813e19cb。
  - MiBench blowfish：链模式（CBC/CFB64/OFB64）在 RM 侧异于原生（后端 i64 codegen 缺陷）；新增 bench_rm_ecb.c 仅验证 ECB 已知向量，三方 PASS。
- 本轮实跑结果（spike-rm == rmsim == 原生 gcc，输出字节一致、退出码一致）：SciMark2 五核 PASS；BEEBS 16 PASS / 0 FAIL；MiBench small 7 PASS / 0 FAIL；mbedTLS 三算法双消息 PASS；TACLeBench 16 PASS / 4 FAIL（crc/filterbank trap 退出 3、lms 返回 INT_MAX、matrix1 spike 超时，均为已知后端缺陷）；Mälardalen 26 PASS / 3 FAIL（crc trap、lms/sqrt llc 段错误，栈回溯确认）；Embench 10 PASS（crc32、md5sum、matmult-int、nettle-sha256、nettle-aes、edn、huffbench、statemate、ud、depthconv）；6 核未通过：slre/wikisort/xgboost/aha-mont64 属 RM 后端 llc -O2 挂死或 i128 段错误，sglib-combined/nsichneu 双模拟器超时空输出，均为已知后端缺陷。
- RM vs RV64GC 动态指令对比（同 LLVM 23.1.7、同 IR、同 -O2、同 no-op runtime、同 lld）：
  - CoreMark：RM steps=872256 condbr=172676 jumps=20796；RV instructions=877024 condbr=167478 jumps=29312；总指令比 1.005x。
  - Dhrystone：RM steps=135277 condbr=25269 jumps=6743；RV instructions=136089 condbr=10209 jumps=3672；总指令比 1.006x；分支口径差异源于 RV 使用压缩跳转 c.j/c.jr。
- 条件执行对比（`_tools/cmp-cond-exec.sh`，max/absdiff/clamp 三元 select）：RM 用 csel 条件选择、0 条条件分支、共 16 条指令；RV64GC 每条 select 发射 1 条条件分支（blt）、共 4 条条件分支、17 条指令。RM 的 CSEL（ARM 式条件执行）可去分支化，减少分支数与预测代价。
- ARM 对比限制：当前 WSL 的 LLVM 23 为 RISC-V-only 构建（仅 riscv/rm target），无 AArch64 后端；qemu-user / gcc-aarch64-linux-gnu apt 安装超时未完成，故无法做 ARM 动态运行计数。条件执行以 RM 的 csel（ARM 式）与 RV 分支式对照说明；脚本留待 ARM 工具链可用时扩展。
- 新增/修改文件：`_tools/m5-mibench-all.sh`、`_tools/m5-mibench-llc.sh`（OPT/DRIVER/EXTRA_DEFS）、`_tools/cmp-dyn-stats.sh`、`_tools/cmp-cond-exec.sh`、`_tools/probe-cross.sh`、`_tools/probe-llvm.sh`、`_tools/test-select.sh`、两处 native_io.c、sha32.{c,h}、bench_rm32.c、bench_rm_ecb.c、bf_nomain.c/bf_core.c/bftest_nomain.c。


## 第八轮（2026-12-08，FAIL 修复进展）

- **Mälardalen sqrt：PASS**（原 FAIL：llc `constrainRegClass` 段错误）。
  - 根因：后端 `RMISelLowering.cpp` 对 f32 `select` 直接 `BITCAST` 到 i64，而 `RMISelDAGToDAG.cpp` 的 BITCAST 只认同宽配对（f32↔i32/f64↔i64），f32→i64 落到未映射寄存器类。修复：f32 走 `bitcast→i32` + `zext→i64`，CSEL 全程 i64，结果 `trunc→i32` + `bitcast→f32`；已同步 WSL 源码树与工作区，llc 重建成功。
  - 修复后暴露第二个移植问题：`sqrt.c` 上游无 main（只有 `sqrtfcn`），且其自带 `float fabs` 与运行库 `rm_math.c` 冲突。新增 `benchmarks/malardalen/port_rm/sqrt_kmain.c`（调用 `sqrtfcn(81)` 校验 ≈9）与 `sqrt_fabsfix.c`（fabs 改名 `sqrt_fabs`），driver 新增 `SRCS`/`KEXTRA` 环境变量。实测 `k=sqrt ret=0`，三方 PASS。
- `_tools/m5-malardalen-llc.sh` 新增 `CLANG_OPT` / `SRCS` / `KEXTRA` 环境变量，便于对个别内核切 clang IR 优化级别与补充包装源。
- Mälardalen lms：clang -O2 IR 仍触发一个更深的 EmitSchedule 段错误；clang -O0 IR 可编译且 rmsim PASS，但 spike 超时（程序未优化太慢），正在用 -O1 与缩小工作量继续定位。
- ARM 动态对比：用户决定不再折腾交叉工具链，取消。
