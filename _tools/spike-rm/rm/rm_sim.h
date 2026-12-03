//===- rm_sim.h - 复用 Spike sim_t 的 RM 机器 -------------------------*- C++ -*-===//
//
// RM 机器：构造一个 sim_t（用占位 RISC-V 核初始化 memory/bus/mmu/设备/HTIF），
// 但执行阶段完全由 rm::Processor 接管 —— 覆写 idle() 让 HTIF 主循环驱动 RM 核心，
// 覆写 start() 让它加载平面镜像 / RM ELF（含 ET_REL 单目标文件，作为 lld 就绪前
// 的过渡）并设置入口 PC。
//
// 复用到的 Spike 基础设施：
//   - fesvr/htif_t：ELF 加载、符号表（tohost/fromhost）、命令行、退出码约定；
//   - riscv/sim_t：mem_t/bus_t 内存与设备 MMIO、debug_mmu、CLINT/PLIC 等；
//   - riscv/processor_t：仅作为 sim_t 构造所需的占位 hart（不执行）。
//
//===----------------------------------------------------------------------===//
#ifndef RM_RM_SIM_H
#define RM_RM_SIM_H

#include <cstdint>
#include <optional>
#include <string>
#include <vector>

#include "sim.h"  // spike 的 sim_t（含 htif_t / processor_t / memory 设施）

#include "rm_processor.h"

namespace rm {

class Sim : public sim_t {
 public:
  // RM 程序地址 0 在 Spike 物理地址空间里的落点。Spike 的 0 地址被调试模块
  // 占用（DEBUG_START=0），所以低地址 RM 镜像放到这个高物理地址段。
  static constexpr reg_t kFlatMemBase = 0x20000000ull;

  Sim(const cfg_t* cfg, const std::vector<std::pair<reg_t, abstract_mem_t*>>& mems,
      const std::vector<std::string>& htif_args,
      const debug_module_config_t& dm_config);

  // 平面镜像模式（rmsim --image 兼容）：镜像加载到 load_addr，入口 entry。
  void load_flat_image(std::vector<uint8_t> image, reg_t load_addr, uint64_t entry);

  // ELF 模式：路径用于 ET_REL 检测；ET_EXEC/ET_DYN 走 htif_t::start()。
  void set_elf_path(std::string path, reg_t elf_base = 0);

  void set_processor(Processor* proc) { proc_ = proc; }
  // 进程参数（argv[1..]；argv[0] 固定 "prog"）
  void set_args(std::vector<std::string> a) { args_ = std::move(a); }
  void set_entry_override(uint64_t entry) { entry_override_ = entry; }
  // RM 低地址镜像的物理落点（默认 kFlatMemBase；仅供 --mem-base 调优）。
  void set_flat_mem_base(reg_t base) { flat_mem_base_ = base; }
  // ELF 没带 tohost 符号时，用 --tohost 显式指定（HTIF 协议地址）。
  void set_tohost_override(uint64_t addr) { tohost_override_ = addr; }

  // HTIF 主循环 + RM 核心执行；返回进程退出码。
  int run();

  uint64_t entry() const { return entry_; }

 protected:
  void start() override;   // 加载镜像/ELF + 复位核心
  void idle() override;    // HTIF 的 idle 回调：推进 RM 核心
  // HTIF 的 chunked memif：把 RM 程序地址平移成 Spike 物理地址。
  void read_chunk(addr_t taddr, size_t len, void* dst) override;
  void write_chunk(addr_t taddr, size_t len, const void* src) override;

 private:
  void write_target(const uint8_t* data, size_t len, reg_t addr);
  void setup_initial_stack();
  bool maybe_load_relocatable_elf();
  // 读 ELF 的最小 PT_LOAD 物理地址，决定是否需要低地址平移。
  uint64_t elf_lowest_load_addr(const std::string& path) const;

  Processor* proc_ = nullptr;
  std::vector<std::string> args_;
  std::vector<uint8_t> flat_image_;
  bool has_flat_image_ = false;
  reg_t flat_load_addr_ = 0;
  std::string elf_path_;
  reg_t elf_base_ = 0;
  reg_t mem_offset_ = 0;      // RM 程序地址 -> Spike 物理地址的平移
  reg_t flat_mem_base_ = kFlatMemBase;
  uint64_t entry_ = 0;
  std::optional<uint64_t> entry_override_;
  std::optional<uint64_t> tohost_override_;
};

}  // namespace rm

#endif  // RM_RM_SIM_H
