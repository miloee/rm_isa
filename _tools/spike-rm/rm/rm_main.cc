//===- rm_main.cc - spike-rm 命令行入口 ------------------------------*- C++ -*-===//
//
// spike-rm：RM 指令集 v1.3.1 的正式模拟器（基于 Spike 框架）。
//
// 用法：
//   rm-spike [options] <elf>        # 运行 RM ELF（ET_EXEC/ET_DYN，或过渡期 ET_REL）
//   rm-spike --image prog.bin      # 运行平面镜像（与 rmsim --image 兼容）
//
// 选项：
//   --image FILE        平面镜像（加载到 0，入口默认 0）
//   --entry HEX         覆盖入口 PC
//   --max-steps N       指令条数上限（到达后正常结束，退出码 0）
//   --dump-regs         停机后打印非零寄存器（与 rmsim 同格式）
//   --out-addr HEX      停机后打印该地址的 NUL 结尾字符串
//   --stats             打印步数/耗时/速度
//   --trace             指令级 trace（stderr）；--trace-from N / --trace-to M
//   --syscall           ecall 按 Linux ABI 处理（write/exit/brk）
//   --mem-base HEX      低地址内存段基址（默认 0）
//   --mem-size HEX      低地址内存段大小（默认 0x100000，与 rmsim 一致）
//   --tohost HEX        tohost 地址（ELF 无 tohost 符号时用）
//   --elf-base HEX      ET_REL 单目标文件的装载基址（默认 0）
//   --help / --version
//
// 退出码：RM 程序的 ecall/ebreak/HTIF 退出码；模拟器内部错误为 3（同 rmsim）。
//
//===----------------------------------------------------------------------===//

#include <cinttypes>
#include <cstdio>
#include <cstdlib>
#include <cstring>
#include <chrono>
#include <fstream>
#include <string>
#include <vector>

#include "rm_processor.h"
#include "rm_sim.h"

namespace {

struct Options {
  std::string image;
  std::string elf;
  std::string args;  // --args "a b c"：空格分隔的 argv[1..]
  uint64_t entry = 0;
  bool entry_set = false;
  uint64_t max_steps = 0;
  bool dump_regs = false;
  uint64_t out_addr = 0;
  bool out_addr_set = false;
  bool stats = false;
  bool trace = false;
  uint64_t trace_from = 0;
  uint64_t trace_to = ~0ull;
  bool syscall = false;
  uint64_t mem_base = rm::Sim::kFlatMemBase;
  uint64_t mem_size = 0x1000000;  // 16MB（rmsim 平面镜像只有 1MB，这里给足余量）
  uint64_t tohost = 0;
  bool tohost_set = false;
  uint64_t elf_base = 0;
};

void usage(const char* argv0) {
  std::fprintf(stderr,
               "usage: %s [options] <elf>\n"
               "       %s --image prog.bin [options]\n"
               "options: --image FILE --entry HEX --max-steps N --dump-regs\n"
               "         --out-addr HEX --stats --trace [--trace-from N --trace-to M]\n"
               "         --syscall --mem-base HEX --mem-size HEX --tohost HEX\n"
               "         --elf-base HEX --args \"a b\" --help --version\n",
               argv0, argv0);
}

bool read_file(const std::string& path, std::vector<uint8_t>* out) {
  std::ifstream in(path, std::ios::binary);
  if (!in) return false;
  in.seekg(0, std::ios::end);
  const std::streamoff size = in.tellg();
  if (size < 0) return false;
  in.seekg(0, std::ios::beg);
  out->resize(static_cast<size_t>(size));
  if (size > 0) in.read(reinterpret_cast<char*>(out->data()), size);
  return static_cast<bool>(in) || in.eof();
}

uint64_t parse_hex(const char* s) {
  return std::strtoull(s, nullptr, 0);  // 支持 0x 前缀与十进制
}

bool parse_args(int argc, char** argv, Options* opt) {
  for (int i = 1; i < argc; ++i) {
    const std::string a = argv[i];
    auto need = [&](const char* what) -> bool {
      if (i + 1 >= argc) {
        std::fprintf(stderr, "rm-spike: %s 需要一个参数\n", what);
        return false;
      }
      return true;
    };
    if (a == "--help" || a == "-h") {
      usage(argv[0]);
      std::exit(0);
    } else if (a == "--version") {
      std::printf("spike-rm: RM ISA v1.3.1 on Spike framework (riscv-isa-sim)\n");
      std::exit(0);
    } else if (a == "--image") {
      if (!need("--image")) return false;
      opt->image = argv[++i];
    } else if (a == "--entry") {
      if (!need("--entry")) return false;
      opt->entry = parse_hex(argv[++i]);
      opt->entry_set = true;
    } else if (a == "--max-steps") {
      if (!need("--max-steps")) return false;
      opt->max_steps = std::strtoull(argv[++i], nullptr, 0);
    } else if (a == "--dump-regs") {
      opt->dump_regs = true;
    } else if (a == "--out-addr") {
      if (!need("--out-addr")) return false;
      opt->out_addr = parse_hex(argv[++i]);
      opt->out_addr_set = true;
    } else if (a == "--stats") {
      opt->stats = true;
    } else if (a == "--trace") {
      opt->trace = true;
    } else if (a == "--trace-from") {
      if (!need("--trace-from")) return false;
      opt->trace_from = std::strtoull(argv[++i], nullptr, 0);
    } else if (a == "--trace-to") {
      if (!need("--trace-to")) return false;
      opt->trace_to = std::strtoull(argv[++i], nullptr, 0);
    } else if (a == "--args") {
      if (!need("--args")) return false;
      opt->args = argv[++i];
    } else if (a == "--syscall") {
      opt->syscall = true;
    } else if (a == "--mem-base") {
      if (!need("--mem-base")) return false;
      opt->mem_base = parse_hex(argv[++i]);
    } else if (a == "--mem-size") {
      if (!need("--mem-size")) return false;
      opt->mem_size = parse_hex(argv[++i]);
    } else if (a == "--tohost") {
      if (!need("--tohost")) return false;
      opt->tohost = parse_hex(argv[++i]);
      opt->tohost_set = true;
    } else if (a == "--elf-base") {
      if (!need("--elf-base")) return false;
      opt->elf_base = parse_hex(argv[++i]);
    } else if (!a.empty() && a[0] == '-') {
      std::fprintf(stderr, "rm-spike: 未知选项 %s\n", a.c_str());
      return false;
    } else if (opt->elf.empty()) {
      opt->elf = a;
    } else {
      std::fprintf(stderr, "rm-spike: 多余的参数 %s\n", a.c_str());
      return false;
    }
  }
  if (opt->image.empty() && opt->elf.empty()) {
    std::fprintf(stderr, "rm-spike: 需要 ELF 文件或 --image 平面镜像\n");
    return false;
  }
  if (!opt->image.empty() && !opt->elf.empty()) {
    std::fprintf(stderr, "rm-spike: --image 与 ELF 只能二选一\n");
    return false;
  }
  return true;
}

}  // namespace

int main(int argc, char** argv) {
  Options opt;
  if (!parse_args(argc, argv, &opt)) {
    usage(argv[0]);
    return 1;
  }

  // ---- Spike 机器配置：复用 sim_t 的 memory/bus/设备/HTIF ------------------
  cfg_t cfg;
  cfg.isa = "rv32i";           // 占位 hart 的 ISA（RM 核心不使用 RISC-V 译码）
  cfg.priv = "MSU";
  cfg.endianness = endianness_little;
  cfg.explicit_hartids = true;
  cfg.hartids = std::vector<size_t>({0});
  cfg.start_pc.set_global(opt.entry);
  cfg.mem_layout.clear();
  const reg_t kDramBase = 0x80000000ull;
  const uint64_t dram_size = 0x1000000;  // 16MB：ELF 链接到 0x80000000 时使用
  if (opt.mem_size != 0) cfg.mem_layout.push_back(mem_cfg_t(opt.mem_base, opt.mem_size));
  cfg.mem_layout.push_back(mem_cfg_t(kDramBase, dram_size));

  std::vector<std::pair<reg_t, abstract_mem_t*>> mems;
  for (const auto& m : cfg.mem_layout) mems.emplace_back(m.get_base(), new mem_t(m.get_size()));

  // HTIF 参数：ELF 路径交给 htif_t::start() 做标准 ELF 加载/符号解析。
  // 平面镜像模式传 "none"（htif_t 不接受空目标参数，且 "none" 表示不加载程序）。
  std::vector<std::string> htif_args;
  if (!opt.elf.empty()) htif_args.push_back(opt.elf);
  else htif_args.push_back("none");

  debug_module_config_t dm_config;
  rm::Sim sim(&cfg, mems, htif_args, dm_config);
  rm::Processor proc(&sim);
  proc.set_max_steps(opt.max_steps);
  proc.set_syscall_mode(opt.syscall);
  if (opt.trace) proc.set_trace(true, opt.trace_from, opt.trace_to);
  sim.set_processor(&proc);
  {
    std::vector<std::string> av;
    std::string cur;
    for (const char *q = opt.args.c_str();; q++) {
      if (*q == ' ' || *q == '\0') {
        if (!cur.empty()) av.push_back(cur);
        cur.clear();
        if (*q == '\0') break;
      } else {
        cur.push_back(*q);
      }
    }
    sim.set_args(std::move(av));
  }

  if (!opt.image.empty()) {
    std::vector<uint8_t> image;
    if (!read_file(opt.image, &image)) {
      std::fprintf(stderr, "rm-spike: 无法读取镜像 %s\n", opt.image.c_str());
      return 1;
    }
    if (image.size() > opt.mem_size) {
      std::fprintf(stderr, "rm-spike: 镜像 %zu 字节超过内存段 %llu 字节\n", image.size(),
                   static_cast<unsigned long long>(opt.mem_size));
      return 1;
    }
    // 平面镜像的程序地址空间固定为 0 基（与 rmsim/asm.mjs 一致）；物理落点由
    // --mem-base 决定，rm_sim 内部做平移。
    sim.load_flat_image(std::move(image), /*load_addr=*/0, opt.entry_set ? opt.entry : 0);
  } else {
    sim.set_elf_path(opt.elf, opt.elf_base);
    if (opt.entry_set) sim.set_entry_override(opt.entry);
  }
  if (opt.tohost_set) sim.set_tohost_override(opt.tohost);
  sim.set_flat_mem_base(opt.mem_base);

  // ---- 运行 --------------------------------------------------------------
  const auto t0 = std::chrono::steady_clock::now();
  const int rc = sim.run();
  const auto t1 = std::chrono::steady_clock::now();
  const double ms = std::chrono::duration<double, std::milli>(t1 - t0).count();

  if (opt.out_addr_set) {
    std::string out;
    for (uint64_t i = 0;; ++i) {
      const uint8_t c = proc.load_u8(opt.out_addr + i);
      if (!c) break;
      out.push_back(static_cast<char>(c));
    }
    std::fputs(out.c_str(), stdout);
    if (!out.empty() && out.back() != '\n') std::fputc('\n', stdout);
  }

  // 与 rmsim 一致：致命错误（非法编码/越界访存）在 execute 里直接退出，不打印寄存器。
  if (opt.dump_regs && !proc.error()) {
    for (int i = 0; i < 64; ++i)
      if (proc.reg(i))
        std::fprintf(stderr, "r%d=0x%llx ", i, static_cast<unsigned long long>(proc.reg(i)));
    std::fprintf(stderr, "pc=0x%llx\n", static_cast<unsigned long long>(proc.pc()));
  }

  if (opt.stats) {
    std::fprintf(stderr,
                 "steps=%llu  branches=%llu  condbr=%llu  taken=%llu  jumps=%llu  time=%.1fms  speed=%.1f Msteps/s  exit=%d  traps=%llu\n",
                 static_cast<unsigned long long>(proc.steps()),
                 static_cast<unsigned long long>(proc.dyn_branches()),
                 static_cast<unsigned long long>(proc.dyn_cond()),
                 static_cast<unsigned long long>(proc.dyn_taken()),
                 static_cast<unsigned long long>(proc.dyn_jumps()), ms,
                 (ms > 0) ? ((static_cast<double>(proc.steps()) / 1e6) / (ms / 1000.0)) : 0.0,
                 proc.exit_code(), static_cast<unsigned long long>(proc.trap_count()));
  }

  return rc;
}
