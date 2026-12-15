# RM 模拟器方案（正式基线：Spike 框架）

> 版本：2026-12-03，由 spike-rm 子代理实现并验收。
> 结论：**RM 正式模拟器 = spike-rm**，基于 riscv-isa-sim 的 sim_t/HTIF/内存/设备框架，
> 模块化多文件实现；`RM-Tools/sim/sim.cpp`（rmsim）只保留为快速行为 oracle，
> 用于逐寄存器差分回归，不再作为交付物。

## 1. 集成点决策

| 候选 | 结论 |
|---|---|
| 在 RISC-V 译码器里加自定义扩展 | ✗ 不可行：RM 是完全不同的 32 位编码（bit0=长度、class=bits[3:1]），与 RISC-V 解码路径无交集 |
| 复制一份 sim_t 机器 | ✗ 会失去“复用 Spike 基础设施”的意义 |
| **子类化 sim_t，替换“处理器核心 step”** | ✓ 采用 |

实现方式（`rm/rm_sim.h`）：

- 构造一个标准 `sim_t`：`cfg.isa = "rv32i"`（占位 hart，仅用于初始化 memory/bus/mmu/设备/
  调试模块和 HTIF）、`dtb_enabled = false`、`mems` 由 `mem_cfg_t` 生成；
- `rm::Sim` 是 `sim_t` 的子类，**不执行 RISC-V 核**：
  - 覆写 `idle()`：HTIF 主循环每次 idle 时推进 `rm::Processor`（每批 10000 条指令）；
  - 覆写 `start()`：加载平面镜像 / RM ELF 并复位 RM 核心；
  - 覆写 `read_chunk/write_chunk`：HTIF 的 8 字节 memif 访问走 spike 的 `mmio_load/store`
    （而不是 `debug_mmu`），并加 RM→物理地址平移；
  - `run()` = `htif_t::run()` + 把 RM 停机码映射回进程退出码。

因此 RM 直接复用到了：
`fesvr/htif_t`（ELF 加载、符号表、命令行、tohost/fromhost、退出码约定、`stop()`/signature）、
`riscv/sim_t`（`mem_t` RAM、`bus_t` 设备总线与 MMIO 分发、`debug_module`、CLINT/PLIC 等设备模型、
`abstract_device_t` 设备接口、`cfg_t` 机器配置）、`fesvr/memif_t`/chunked_memif 协议。

### 1.1 地址空间：为什么需要平移

RM 程序（asm.mjs / rmsim / 计划中的 RM 链接脚本）按 **0 基地址**布局（text 0，data 0x10000），
而 Spike 的物理地址 0 被调试模块占用（`DEBUG_START = 0`），bus 会报重叠。所以：

- RM 程序地址空间保持 0 基（PC、寄存器、符号地址与 rmsim **完全一致**，差分测试无需重定位）；
- `rm::Processor` 在访存/取指时统一加 `mem_offset_`；
- 平面镜像与低地址（< `DRAM_BASE`）ELF 的物理落点默认 `0x20000000`（`Sim::kFlatMemBase`，
  可用 `--mem-base` 改）；链接到 `0x80000000` 的 ELF 不平移，直接用 Spike 的 DRAM 段。
- HTIF 的 memif 读写同样平移，因此 ELF 装载、符号表、tohost 轮询都一致。

### 1.2 ELF 加载（EM_RM = 0xCD52）

- ET_EXEC/ET_DYN 走 `htif_t::start()` 的标准 ELF 加载（`fesvr/elfloader.cc`）；
  该文件原本只接受 `EM_RISCV`/`EM_NONE`，构建脚本会**幂等打一个小补丁**：
  额外接受 `e_machine == 0xCD52`（M4 的 lld 产物；原为 0x4D52，第三轮随 EM_RM 改值），然后重建 `libfesvr.a`；
- ET_REL（lld 就绪前的 llvm-mc 单目标文件）由 `rm_sim.cc` 自己装载：只装 `SHF_ALLOC` 段、
  不处理重定位（会打印提示）；入口取 `_start` 符号；
- 链接到低地址（< `DRAM_BASE`）的 ELF 自动平移到 `kFlatMemBase`。

## 2. 目录与模块（`riscv-isa-sim/rm/`，只新增文件，不改 RISC-V 译码路径）

| 文件 | 职责 |
|---|---|
| `rm_insn.h` | 编码类/FP 格式/执行组枚举、`Insn`/`Operand`（译码结果） |
| `rm_decode.{h,cc}` | 表驱动译码：class=bits[3:1]，每类一个 decoder + 操作名表；立即数按访问宽度/指令单位缩放；反汇编格式 |
| `rm_processor.{h,cc}` | 处理器状态机：取指（bit0=1 → 预留，非法指令陷阱）、PC、统一 64 位寄存器堆 r0–r63、步数、trap 约定、访存（走 spike MMIO 总线）、按 ExecGroup 分派到 exec 模块 |
| `rm_exec_int.{h,cc}` | R3 整数 ALU（含 W 扩展、mulh 家族）、位操作（含 B 扩展子集）、一元/伪、I-ALU、csel/cmov/cseli |
| `rm_exec_mem.{h,cc}` | 索引访存 lbx..sdx、LOAD/STORE 类（imm12 缩放）、ldp/stp |
| `rm_exec_atomic.{h,cc}` | AMO（9 种 × w/d）与 CAS（cas.w/cas.d） |
| `rm_exec_fp.{h,cc}` | s/d/h/bf 算术、FMA（两地址累加）、比较、FP↔FP 转换（含 fp8 量化）、fclass、int↔FP |
| `rm_exec_ctrl.{h,cc}` | BRANCH（条件/零比较/位测试）、JAL/JALR（rd=0 不链接） |
| `rm_exec_sys.{h,cc}` | CSR（6 条，4096 个）、lu12i/auipc、SYS（ecall/ebreak/wfi/fence/pause/rdcycle/rdtime）、`--syscall` ABI |
| `rm_float.{h,cc}` | f16/bf16/fp8 位型 ↔ double 的精确展开/软件舍入、fclass 位掩码（与 oracle 逐位一致） |
| `rm_sim.{h,cc}` | `rm::Sim : public sim_t`：机器/ELF/HTIF/退出、地址平移、tohost 捕获、运行循环 |
| `rm_main.cc` | `rm-spike` 命令行入口 |

工作区侧（提交在 `D:/dsh_workspace`，源码真源在 `_tools/spike-rm/rm/`，构建脚本同步进 spike 树）：

| 文件 | 职责 |
|---|---|
| `_tools/spike-rm/build-rm-spike.sh` | 可复现构建：同步源码 → 幂等补丁 elfloader.cc → 重建 libfesvr.a → 用 spike 相同选项编译 rm/*.cc → 链接 build/lib*.a → `build/rm-spike` |
| `_tools/spike-rm/mkimg.mjs` | asm.mjs → 1MB 平面镜像（rmsim 兼容） |
| `_tools/spike-rm/gen-insn-tests.mjs` | 从 `RM-Test-Vectors-v13.csv` 自动生成 284 个逐指令差分镜像 |
| `_tools/spike-rm/gen-llc-tests.mjs` | llc → 平面镜像（显式初始化 sp 的 driver）→ 端到端差分镜像 |
| `_tools/spike-rm/diff-test.sh` / `diff-insn-all.sh` / `run-diff-all.sh` | rmsim vs spike-rm 逐寄存器 + 退出码差分 |
| `_tools/spike-rm/check-elf-link.sh` | llvm-mc/llc → ld.lld(EM_RM) → spike-rm 执行 + 与 rmsim 差分 |
| `_tools/spike-rm/tests/t_{int,fp,ctrl,sys,bench}.s` | 手写功能/性能测试程序 |

## 3. 构建与运行

```bash
# 构建（WSL；依赖已 configure+make 过的 spike 树，会重建 build/libfesvr.a）
wsl -e bash -lc 'cd /mnt/d/dsh_workspace && bash _tools/spike-rm/build-rm-spike.sh'
# 产物：/home/milo/rvv-alt/riscv-isa-sim/riscv-isa-sim/build/rm-spike

# 运行平面镜像（与 rmsim --image 完全同语义，可用 --dump-regs 对比）
build/rm-spike --image prog.img --dump-regs --stats
build/rm-spike --image prog.img --entry 0x40 --out-addr 0x10000

# 运行 RM ELF（EM_RM=0xCD52；ET_EXEC/ET_DYN；过渡期也支持 llvm-mc 的 ET_REL）
build/rm-spike prog.elf --dump-regs --out-addr 0x121c4

# 差分回归（先跑 node 生成镜像，再在 WSL 里跑 bash）
node _tools/spike-rm/gen-insn-tests.mjs
node _tools/spike-rm/gen-llc-tests.mjs
wsl -e bash -lc 'cd /mnt/d/dsh_workspace && bash _tools/spike-rm/run-diff-all.sh'
wsl -e bash -lc 'cd /mnt/d/dsh_workspace && bash _tools/spike-rm/check-elf-link.sh'
```

退出码约定：RM `ecall` 停机，退出码 = `r21 & 0xff`（与 rmsim 一致）；`--syscall` 时按 Linux ABI
（write/exit/brk）；程序写 `tohost` 时按 HTIF 约定退出（tohost=1 → exit 0，payload>>1 为退出码）。
非法编码/越界访存：打印 `rm-spike: unknown encoding ... / bad memory ...` 后退出码 3（与 rmsim 一致）。

## 4. 指令覆盖

8 个 class 全部实现（300 条助记符/编码，与 `RM-Test-Vectors-v13.csv` 一致）：

- class 0 R3 整数：整数 ALU 0x00–0x1E（含 RV64-W 扩展、mulh/mulhsu/mulhu、minu/maxu）、位操作 0x00–0x18
  （含 B 扩展 pack/bclr/binv/bset/bext）、一元/伪 + divu/remu、索引访存 11 条、AMO 9×2 + cas.w/d；
- class 1 R3 FP：s/d/h/bf 算术（add/sub/mul/div/min/max/sgnj/sgnjn/sgnjx/sqrt）、FMA 4 种
  （两地址累加：rd=rd±rs1*rs2，fnma/fnms 取负）、比较 3 种、fp↔fp 全部有意义的格式对（含 e4m3/e5m2/ue5m3
  量化/反量化）、fclass h/bf/s/d、int→FP（w/wu/l/lu × s/d/h/bf）、FP→int（同上）；
- class 2 ALU/CSEL：I-ALU 10 条 + csel/cmov/cseli（条件 = cN 位，即 rN 的 bit0）；
- class 3 LOAD/STORE：lb/lbu/lh/lhu/lw/lwu/ld/ldp + sb/sh/sw/sd/stp（imm12 按宽度缩放）；
- class 4 SYSTEM：csrrw(i)/csrrs(i)/csrrc(i)（4096 CSR）、lu12i、auipc、SYS 8 条；
- class 5 BRANCH：beq/bne/blt/bge/bltu/bgeu + beqz/bnez/bltz/bgez/blez/bgtz + tbz/tbnz；
- class 6 JAL/JALR：off21×4 / rs1+imm15，rd=0 不链接（r0 保持原值）；
- class 7 与 bit0=1（64 位扩展）：一律非法指令陷阱（干净报错，退出码 3）。

**显式未实现/限制**：

1. 64 位扩展编码（bit0=1）——规范预留，trap；
2. class 7 预留编码——trap；
3. 规范附录 B.3：int↔fp8 转换本来就不存在（fp8 只做 fp↔fp 量化）；
4. `fp` 窄格式运算语义按 oracle 的“double 展开 + 软件舍入”，不做 RISC-V fflags/舍入模式；
5. AMO/CAS 无内存序（RM 无 aq/rl 位；顺序执行天然一致）；
6. ET_DYN/PIE、动态链接、`__libc` 级 syscall 托管（HTIF syscall proxy 仅 exit 路径打通）；
7. HTIF 除 device 0/cmd 0（exit）外的命令（如 syscall write/read）暂未接入，会打印提示并按 exit 处理。

## 5. 验收结果（2026-12-03）

| 项 | 结果 |
|---|---|
| 构建 | ✓ `build/rm-spike`（多文件模块化，链接 spike 的 libriscv/libfesvr/libsoftfloat/libfdt/libdisasm） |
| 手写整数/访存/调用 t_int | ✓ 与 rmsim 完全一致：exit=55，11 个寄存器一致 |
| 手写 FP t_fp | ✓ exit=6，21 个寄存器（含 f16/bf16 位型、d 访存、fclass、FMA）一致 |
| 手写控制流 t_ctrl | ✓ exit=103，12 个寄存器一致（全部条件分支/零比较/位测试/JAL/JALR/rd=0） |
| 手写原子/CSR/成对/CSEL t_sys | ✓ exit=218，23 个寄存器一致 |
| 逐指令差分（CSV 300 条中 284 条非控制流） | ✓ **284/284 PASS**（每寄存器一致 + 退出码一致） |
| llc 端到端（llc → 平面镜像，含 sp 初始化 driver） | ✓ **16/16 PASS** |
| RM-Compiler 既有 llc 镜像（21 个可运行） | ✓ 21/21 PASS；fpcall/fpmem 两个旧镜像的 driver 未初始化 sp，rmsim 因地址回绕越界写（UB）而“通过”，spike-rm 正确报非法访存 —— 属上游 driver 缺陷，用正确 driver 重生成后 16/16 PASS |
| ELF/lld 链路 A：llvm-mc 目标文件 → ld.lld -m elf64rm → ET_EXEC(EM_RM) → spike-rm | ✓ 输出 "KO"，退出码 0，与 rmsim 扁平镜像运行寄存器完全一致 |
| ELF/lld 链路 B：llc -filetype=obj(llc-add.ll) → ld.lld → spike-rm | ✓ 执行 f(3,4)，退出码 7 |
| 全量差分回归 | ✓ **305/305 PASS**（5 个手写镜像 + 284 个逐指令镜像 + 16 个 llc 端到端镜像；逐寄存器 + 退出码一致） |
| 预留编码陷阱 | ✓ 与 rmsim 同文本/同退出码 3 |
| 性能（3000 万步循环） | 22.8 Msteps/s（rmsim 55.3 Msteps/s；每步经 spike 总线取指+译码分发） |

## 6. 已知问题 / 下一步

1. **性能**：当前每步一次 `mmio_load` 取指（bus 查找 + 虚调用），可加“取指页缓存 + 直接内存指针”
   提到 ~100 Msteps/s；也可把译码缓存成每字一次（spike 的 insn cache 思路）。
2. **llc -filetype=obj 的 CodeGen 物化**：`llc -filetype=obj` 对“全局地址 + 常量”函数（如
   `helper.ll`）目前生成的机器码寄存器/顺序错误（结果写到 r0），属 M2/M4 上游问题；
   ELF 链路已用 `llvm-mc` 目标文件 + `llc-add` 目标文件验证通过，等 CodeGen 修好后本模拟器无需改动。
3. **tohost 完整协议**：只实现 exit；后续接 HTIF syscall device（write/read）以跑 musl 用户态。
4. **trap/异常模型**：目前 mepc/mcause/mtvec 最小实现；等 RM 特权级/中断规范确定后扩展。
5. **RISC-V 占位 hart 开销**：构造 sim_t 时仍会建一个 rv32i `processor_t`（用于 mmu/调试模块初始化）；
   可加一个“无核 sim_t”构造参数去掉它，进一步减少启动开销和内存。
6. **lld 链接脚本**：建议统一 RM 链接地址（0 或 0x80000000 均可运行；本模拟器两种情况都支持）。
