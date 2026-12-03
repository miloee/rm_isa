# spike-rm — RM ISA v1.3.1 的 Spike 框架模拟器

正式模拟器实现（模块化多文件），基于 riscv-isa-sim：复用其 sim_t 的 memory/bus/MMIO/设备/
ELF 加载/HTIF 退出；RM 只实现取指+译码+执行核心。`RM-Tools/sim/sim.cpp`(rmsim) 仅作行为 oracle。

设计文档：`docs/RM-Spike方案.md`

## 快速开始

```bash
# 1) 构建（WSL；spike 树需已 configure+make）
wsl -e bash -lc 'cd /mnt/d/dsh_workspace && bash _tools/spike-rm/build-rm-spike.sh'
SPIKE=/home/milo/rvv-alt/riscv-isa-sim/riscv-isa-sim/build/rm-spike

# 2) 汇编一个测试程序成平面镜像（Windows 侧 node）
node _tools/spike-rm/mkimg.mjs _tools/spike-rm/tests/t_int.s /tmp/t_int.img

# 3) 运行（与 rmsim --image 同语义）
$SPIKE --image /tmp/t_int.img --dump-regs --stats
$SPIKE prog.elf --dump-regs            # RM ELF (EM_RM=0x4D52, ET_EXEC)

# 4) 与 rmsim 差分
wsl -e bash -lc 'cd /mnt/d/dsh_workspace && bash _tools/spike-rm/diff-test.sh /tmp/t_int.img'
```

## 回归

```bash
node _tools/spike-rm/gen-insn-tests.mjs     # CSV -> 284 个逐指令差分镜像
node _tools/spike-rm/gen-llc-tests.mjs      # llc -> 16 个端到端差分镜像
wsl -e bash -lc 'cd /mnt/d/dsh_workspace && bash _tools/spike-rm/run-diff-all.sh'
wsl -e bash -lc 'cd /mnt/d/dsh_workspace && bash _tools/spike-rm/check-elf-link.sh'
```
