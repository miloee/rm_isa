//===- rm_processor.h - RM 处理器核心（取指/译码分发/状态）---*- C++ -*-===//
//
// RM 处理器：32 位定长指令（bit0=1 表示 64 位扩展/预留 -> 非法指令陷阱），
// 统一 64 位寄存器堆 r0..r63（ADR-001：fN 是 rN 的别名；r0 不是硬连零；
// r0-r15 的 bit0 是条件寄存器 c0-c15）。
//
// 复用 Spike 基础设施：内存/MMIO 访问经 simif_t（sim_t::mmio_load/mmio_store
// -> bus_t -> mem_t/设备）；本类只负责取指、译码分发、执行与陷阱。
//
//===----------------------------------------------------------------------===//
#ifndef RM_RM_PROCESSOR_H
#define RM_RM_PROCESSOR_H

#include <cstdint>
#include <cstdio>
#include <functional>

#include "rm_insn.h"

class simif_t;

namespace rm {

class Processor {
 public:
  explicit Processor(simif_t* sim);

  // 复位：清空寄存器/CSR/步数，设置入口 PC。（与 RISC-V reset 一样不清内存）
  void reset(uint64_t entry);

  // 连续执行最多 n 条指令，返回实际执行的条数；停机/出错/达步数上限时提前返回。
  size_t step(size_t n);

  // ---- 架构状态（执行模块使用）------------------------------------------
  uint64_t reg(unsigned idx) const { return r_[idx & 63]; }
  void set_reg(unsigned idx, uint64_t value) { r_[idx & 63] = value; }
  uint64_t pc() const { return pc_; }
  void set_pc(uint64_t value) { pc_ = value; }
  uint64_t steps() const { return steps_; }
  // 动态控制流统计：条件分支 + jal/jalr；taken 仅统计条件分支。
  void count_branch(bool is_cond, bool taken) {
    ++dyn_branches_;
    if (is_cond) {
      ++dyn_cond_;
      if (taken) ++dyn_taken_;
    } else {
      ++dyn_jumps_;
    }
  }
  uint64_t dyn_branches() const { return dyn_branches_; }
  uint64_t dyn_cond() const { return dyn_cond_; }
  uint64_t dyn_taken() const { return dyn_taken_; }
  uint64_t dyn_jumps() const { return dyn_jumps_; }
  uint64_t csr(unsigned idx) const { return csr_[idx & 0xfff]; }
  void set_csr(unsigned idx, uint64_t value) { csr_[idx & 0xfff] = value; }
  uint64_t trap_count() const { return trap_count_; }

  bool halted() const { return state_ == State::Halted; }
  bool error() const { return error_; }
  int exit_code() const { return exit_code_; }
  bool limited() const { return limited_; }
  void halt(int code) {
    state_ = State::Halted;
    exit_code_ = code;
  }

  // ---- 访存（经 spike 内存/MMIO 总线；无对齐限制，与 oracle 的 memcpy 语义一致）
  // RM 程序地址空间 -> Spike 物理地址空间的平移量。RM 程序按 0 基地址链接
  // （与 rmsim/asm.mjs 一致），而 Spike 的 0 地址被调试模块占用，因此低地址
  // 镜像放在高物理地址段，访问时统一加 mem_offset_。
  void set_mem_offset(uint64_t offset) { mem_offset_ = offset; }
  uint64_t mem_offset() const { return mem_offset_; }
  bool load_mem(uint64_t addr, unsigned len, uint8_t* dst);
  bool store_mem(uint64_t addr, unsigned len, const uint8_t* src);
  uint8_t load_u8(uint64_t addr);
  uint16_t load_u16(uint64_t addr);
  uint32_t load_u32(uint64_t addr);
  uint64_t load_u64(uint64_t addr);
  void store_u8(uint64_t addr, uint8_t value);
  void store_u16(uint64_t addr, uint16_t value);
  void store_u32(uint64_t addr, uint32_t value);
  void store_u64(uint64_t addr, uint64_t value);

  // 存储观察者：rm_sim 用它捕获对 tohost 的写（HTIF 退出/命令约定）。
  using StoreObserver =
      std::function<void(uint64_t addr, uint64_t value, unsigned len)>;
  void set_store_observer(StoreObserver obs) { store_observer_ = std::move(obs); }

  // ---- 陷阱/错误 --------------------------------------------------------
  // 进入 trap：写 mepc(0x341)/mcause(0x342)；mtvec(0x305) 非零则跳转，
  // 否则按 rmsim 语义报错停机（退出码 3）。
  void trap(uint64_t cause);
  // 非法指令/未实现编码：报错停机（退出码 3，与 rmsim 一致）。
  void illegal(const Insn& insn);
  void fatal(const char* what);

  // ---- 配置 -------------------------------------------------------------
  void set_max_steps(uint64_t n) { max_steps_ = n; }
  void set_trace(bool on, uint64_t from = 0, uint64_t to = ~0ull);
  bool syscall_mode() const { return syscall_mode_; }
  void set_syscall_mode(bool on) { syscall_mode_ = on; }
  uint64_t brk() const { return brk_; }
  void set_brk(uint64_t value) { brk_ = value; }

 private:
  enum class State { Running, Halted };

  void step_one();
  uint32_t fetch32(uint64_t addr, bool* ok);
  void trace_insn(const Insn& insn, const char* asm_text);

  simif_t* sim_ = nullptr;

  uint64_t r_[64] = {};       // 统一寄存器堆（标量与 FP 共用）
  uint64_t csr_[4096] = {};   // 0x300 mstatus / 0x305 mtvec / 0x341 mepc / 0x342 mcause
  uint64_t pc_ = 0;
  uint64_t steps_ = 0;
  uint64_t dyn_branches_ = 0;
  uint64_t dyn_cond_ = 0;
  uint64_t dyn_taken_ = 0;
  uint64_t dyn_jumps_ = 0;
  uint64_t trap_count_ = 0;
  uint64_t max_steps_ = 0;    // 0 = 无限制
  bool limited_ = false;
  State state_ = State::Running;
  bool error_ = false;
  int exit_code_ = 0;
  bool syscall_mode_ = false;
  uint64_t brk_ = 0x80000;    // --syscall 模式的 brk 指针
  bool trace_ = false;
  uint64_t trace_from_ = 0;
  uint64_t trace_to_ = ~0ull;
  uint64_t mem_offset_ = 0;
  StoreObserver store_observer_;
};

}  // namespace rm

#endif  // RM_RM_PROCESSOR_H
