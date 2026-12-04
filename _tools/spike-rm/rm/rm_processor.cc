//===- rm_processor.cc - RM 取指 / 译码分发 / 陷阱 -----------------*- C++ -*-===//
#include "rm_processor.h"

#include <cinttypes>
#include <cstring>

#include "rm_decode.h"
#include "rm_exec_atomic.h"
#include "rm_exec_ctrl.h"
#include "rm_exec_fp.h"
#include "rm_exec_int.h"
#include "rm_exec_mem.h"
#include "rm_exec_sys.h"
#include "simif.h"

namespace rm {
namespace {
constexpr uint64_t kCsrMtvec = 0x305;
constexpr uint64_t kCsrMepc = 0x341;
constexpr uint64_t kCsrMcause = 0x342;
}  // namespace

Processor::Processor(simif_t* sim) : sim_(sim) { reset(0); }

void Processor::reset(uint64_t entry) {
  std::memset(r_, 0, sizeof(r_));
  std::memset(csr_, 0, sizeof(csr_));
  pc_ = entry;
  steps_ = 0;
  trap_count_ = 0;
  limited_ = false;
  state_ = State::Running;
  error_ = false;
  exit_code_ = 0;
  // 动态控制流计数器也必须清零，否则重复 reset+run 会累加统计。
  dyn_branches_ = 0;
  dyn_cond_ = 0;
  dyn_taken_ = 0;
  dyn_jumps_ = 0;
}

bool Processor::load_mem(uint64_t addr, unsigned len, uint8_t* dst) {
  if (!sim_) return false;
  return sim_->mmio_load(addr + mem_offset_, len, dst);
}

bool Processor::store_mem(uint64_t addr, unsigned len, const uint8_t* src) {
  if (!sim_) return false;
  if (!sim_->mmio_store(addr + mem_offset_, len, src)) return false;
  if (store_observer_) {
    uint64_t value = 0;
    const unsigned n = (len > 8) ? 8 : len;
    for (unsigned i = 0; i < n; ++i) value |= static_cast<uint64_t>(src[i]) << (8 * i);
    store_observer_(addr, value, len);
  }
  return true;
}

uint8_t Processor::load_u8(uint64_t addr) {
  uint8_t v = 0;
  if (!load_mem(addr, 1, &v)) fatal("bad memory load (1 byte)");
  return v;
}

uint16_t Processor::load_u16(uint64_t addr) {
  uint8_t b[2] = {0, 0};
  if (!load_mem(addr, 2, b)) {
    fatal("bad memory load (2 bytes)");
    return 0;
  }
  return static_cast<uint16_t>(b[0] | (b[1] << 8));
}

uint32_t Processor::load_u32(uint64_t addr) {
  uint8_t b[4] = {0, 0, 0, 0};
  if (!load_mem(addr, 4, b)) {
    fatal("bad memory load (4 bytes)");
    return 0;
  }
  return static_cast<uint32_t>(b[0] | (b[1] << 8) | (b[2] << 16) | (b[3] << 24));
}

uint64_t Processor::load_u64(uint64_t addr) {
  uint8_t b[8] = {0, 0, 0, 0, 0, 0, 0, 0};
  if (!load_mem(addr, 8, b)) {
    fatal("bad memory load (8 bytes)");
    return 0;
  }
  uint64_t v = 0;
  for (int i = 0; i < 8; ++i) v |= static_cast<uint64_t>(b[i]) << (8 * i);
  return v;
}

void Processor::store_u8(uint64_t addr, uint8_t value) {
  if (!store_mem(addr, 1, &value)) fatal("bad memory store (1 byte)");
}

void Processor::store_u16(uint64_t addr, uint16_t value) {
  uint8_t b[2] = {static_cast<uint8_t>(value), static_cast<uint8_t>(value >> 8)};
  if (!store_mem(addr, 2, b)) fatal("bad memory store (2 bytes)");
}

void Processor::store_u32(uint64_t addr, uint32_t value) {
  uint8_t b[4] = {static_cast<uint8_t>(value), static_cast<uint8_t>(value >> 8),
                  static_cast<uint8_t>(value >> 16), static_cast<uint8_t>(value >> 24)};
  if (!store_mem(addr, 4, b)) fatal("bad memory store (4 bytes)");
}

void Processor::store_u64(uint64_t addr, uint64_t value) {
  uint8_t b[8];
  for (int i = 0; i < 8; ++i) b[i] = static_cast<uint8_t>(value >> (8 * i));
  if (!store_mem(addr, 8, b)) fatal("bad memory store (8 bytes)");
}

void Processor::fatal(const char* what) {
  if (error_) return;  // 避免同一指令内连锁报错
  std::fprintf(stderr, "rm-spike: %s (pc=0x%" PRIx64 ")\n", what, pc_ - 4);
  error_ = true;
  state_ = State::Halted;
  exit_code_ = 3;
}

void Processor::illegal(const Insn& insn) {
  std::fprintf(stderr,
               "rm-spike: unimplemented/invalid instruction 0x%08x (%s) at pc=0x%" PRIx64
               " cls=%u group=%u op=0x%x\n",
               insn.word, insn.mn, insn.pc, static_cast<unsigned>(insn.cls),
               static_cast<unsigned>(insn.group), insn.op);
  error_ = true;
  state_ = State::Halted;
  exit_code_ = 3;
}

void Processor::trap(uint64_t cause) {
  const uint64_t insn_pc = pc_ - 4;
  set_csr(kCsrMepc, insn_pc);
  set_csr(kCsrMcause, cause);
  const uint64_t mtvec = csr(kCsrMtvec);
  if (mtvec != 0) {
    pc_ = mtvec;
    ++trap_count_;
    return;
  }
  std::fprintf(stderr, "rm-spike: trap cause=%" PRIu64 " at pc=0x%" PRIx64 " (no mtvec)\n",
               cause, insn_pc);
  error_ = true;
  state_ = State::Halted;
  exit_code_ = 3;
}

uint32_t Processor::fetch32(uint64_t addr, bool* ok) {
  uint8_t b[4] = {0, 0, 0, 0};
  if (!load_mem(addr, 4, b)) {
    *ok = false;
    fatal("bad instruction fetch");
    return 0;
  }
  *ok = true;
  return static_cast<uint32_t>(b[0] | (b[1] << 8) | (b[2] << 16) | (b[3] << 24));
}

void Processor::trace_insn(const Insn& insn, const char* asm_text) {
  std::fprintf(stderr,
               "step %" PRIu64 " pc=0x%" PRIx64 " w=0x%08x %-32s r16=0x%" PRIx64
               " r18=0x%" PRIx64 " r21=0x%" PRIx64 " r29=0x%" PRIx64 " r30=0x%" PRIx64 "\n",
               steps_, insn.pc, insn.word, asm_text, reg(16), reg(18), reg(21), reg(29),
               reg(30));
}

void Processor::set_trace(bool on, uint64_t from, uint64_t to) {
  trace_ = on;
  trace_from_ = from;
  trace_to_ = to;
}

void Processor::step_one() {
  const uint64_t cur_pc = pc_;
  bool ok = false;
  const uint32_t word = fetch32(cur_pc, &ok);
  if (!ok) return;

  Insn insn;
  if (!decode(word, insn)) {
    std::fprintf(stderr, "rm-spike: unknown encoding 0x%08x at pc=0x%" PRIx64 "\n", word,
                 cur_pc);
    error_ = true;
    state_ = State::Halted;
    exit_code_ = 3;
    return;
  }
  insn.pc = cur_pc;
  pc_ = cur_pc + 4;
  ++steps_;

  if (trace_ && steps_ >= trace_from_ && steps_ <= trace_to_)
    trace_insn(insn, format_insn(insn).c_str());

  switch (insn.group) {
    case ExecGroup::IntAlu:
    case ExecGroup::IntBit:
    case ExecGroup::IntUnary:
    case ExecGroup::IAlu:
    case ExecGroup::Csel:
      ok = exec_int(*this, insn);
      break;
    case ExecGroup::IntIndexMem:
    case ExecGroup::LoadStore:
      ok = exec_mem(*this, insn);
      break;
    case ExecGroup::Atomic:
      ok = exec_atomic(*this, insn);
      break;
    case ExecGroup::FpArith:
    case ExecGroup::FpFma:
    case ExecGroup::FpCmp:
    case ExecGroup::FpCvt:
      ok = exec_fp(*this, insn);
      break;
    case ExecGroup::Branch:
    case ExecGroup::Jal:
    case ExecGroup::Jalr:
      ok = exec_ctrl(*this, insn);
      break;
    case ExecGroup::Csr:
    case ExecGroup::SysTUpper:
      ok = exec_sys(*this, insn);
      break;
    default:
      ok = false;
      break;
  }
  if (!ok) illegal(insn);
}

size_t Processor::step(size_t n) {
  size_t executed = 0;
  while (executed < n) {
    if (state_ == State::Halted) break;
    if (max_steps_ != 0 && steps_ >= max_steps_) {
      limited_ = true;
      state_ = State::Halted;
      exit_code_ = 0;
      break;
    }
    step_one();
    ++executed;
  }
  return executed;
}

}  // namespace rm
