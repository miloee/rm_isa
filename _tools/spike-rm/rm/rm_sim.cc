//===- rm_sim.cc - 复用 Spike sim_t 的 RM 机器 ------------------------*- C++ -*-===//
#include "rm_sim.h"

#include <elf.h>
#include <sys/stat.h>

#include <cstring>
#include <fstream>
#include <string>
#include <vector>

#include "simif.h"

namespace rm {
namespace {

constexpr uint64_t kAddrMask48 = 0x0000ffffffffffffull;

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

// 从 ELF 符号表里找 _start（ET_REL 的入口）；找不到返回 0。
uint64_t find_start_symbol(const std::vector<uint8_t>& buf, bool is64, uint64_t* first_func) {
  uint64_t start = 0;
  if (is64) {
    const Elf64_Ehdr* eh = reinterpret_cast<const Elf64_Ehdr*>(buf.data());
    const Elf64_Shdr* sh = reinterpret_cast<const Elf64_Shdr*>(buf.data() + eh->e_shoff);
    for (unsigned i = 0; i < eh->e_shnum; ++i) {
      if (sh[i].sh_type != SHT_SYMTAB) continue;
      const Elf64_Shdr& strsh = sh[sh[i].sh_link];
      const char* strtab = reinterpret_cast<const char*>(buf.data() + strsh.sh_offset);
      const Elf64_Sym* sym = reinterpret_cast<const Elf64_Sym*>(buf.data() + sh[i].sh_offset);
      const size_t n = sh[i].sh_size / sizeof(Elf64_Sym);
      for (size_t k = 0; k < n; ++k) {
        const char* name = strtab + sym[k].st_name;
        if (sym[k].st_shndx != SHN_UNDEF && std::strcmp(name, "_start") == 0)
          start = sym[k].st_value;
        if (first_func && *first_func == 0 && ELF64_ST_TYPE(sym[k].st_info) == STT_FUNC &&
            sym[k].st_shndx != SHN_UNDEF)
          *first_func = sym[k].st_value;
      }
    }
  } else {
    const Elf32_Ehdr* eh = reinterpret_cast<const Elf32_Ehdr*>(buf.data());
    const Elf32_Shdr* sh = reinterpret_cast<const Elf32_Shdr*>(buf.data() + eh->e_shoff);
    for (unsigned i = 0; i < eh->e_shnum; ++i) {
      if (sh[i].sh_type != SHT_SYMTAB) continue;
      const Elf32_Shdr& strsh = sh[sh[i].sh_link];
      const char* strtab = reinterpret_cast<const char*>(buf.data() + strsh.sh_offset);
      const Elf32_Sym* sym = reinterpret_cast<const Elf32_Sym*>(buf.data() + sh[i].sh_offset);
      const size_t n = sh[i].sh_size / sizeof(Elf32_Sym);
      for (size_t k = 0; k < n; ++k) {
        const char* name = strtab + sym[k].st_name;
        if (sym[k].st_shndx != SHN_UNDEF && std::strcmp(name, "_start") == 0)
          start = sym[k].st_value;
        if (first_func && *first_func == 0 && ELF32_ST_TYPE(sym[k].st_info) == STT_FUNC &&
            sym[k].st_shndx != SHN_UNDEF)
          *first_func = sym[k].st_value;
      }
    }
  }
  return start;
}

}  // namespace

Sim::Sim(const cfg_t* cfg, const std::vector<std::pair<reg_t, abstract_mem_t*>>& mems,
         const std::vector<std::string>& htif_args, const debug_module_config_t& dm_config)
    : sim_t(cfg, /*halted=*/true, mems, /*plugin_device_factories=*/{},
            /*dtb_discovery=*/false, htif_args, dm_config, /*log_path=*/nullptr,
            /*dtb_enabled=*/false, /*dtb_file=*/nullptr, /*socket_enabled=*/false,
            /*cmd_file=*/nullptr, /*instruction_limit=*/std::nullopt) {}

void Sim::load_flat_image(std::vector<uint8_t> image, reg_t load_addr, uint64_t entry) {
  flat_image_ = std::move(image);
  has_flat_image_ = true;
  flat_load_addr_ = load_addr;
  entry_ = entry;
}

void Sim::set_elf_path(std::string path, reg_t elf_base) {
  elf_path_ = std::move(path);
  elf_base_ = elf_base;
}

void Sim::write_target(const uint8_t* data, size_t len, reg_t addr) {
  // 逐 8 字节（sim_t 的 chunk 粒度）写入目标内存/总线。
  simif_t* iface = static_cast<simif_t*>(this);
  size_t pos = 0;
  while (pos < len) {
    uint8_t chunk[8] = {0, 0, 0, 0, 0, 0, 0, 0};
    const size_t n = (len - pos < sizeof(chunk)) ? (len - pos) : sizeof(chunk);
    std::memcpy(chunk, data + pos, n);
    if (!iface->mmio_store(addr + pos, 8, chunk)) {
      std::fprintf(stderr, "rm-spike: 写镜像失败 addr=0x%llx\n",
                   static_cast<unsigned long long>(addr + pos));
      break;
    }
    pos += n;
  }
}

void Sim::start() {
  if (has_flat_image_) {
    // 平面镜像：与 rmsim --image 完全一致（加载到 0，入口默认 0）。
    write_target(flat_image_.data(), flat_image_.size(), flat_load_addr_);
    entry_ = entry_override_.value_or(entry_);
    proc_->reset(entry_);
    return;
  }

  // ET_REL 单目标文件：lld 就绪前的过渡路径（不做重定位，仅装载 SHF_ALLOC 段）。
  if (maybe_load_relocatable_elf()) {
    entry_ = entry_override_.value_or(entry_);
    proc_->reset(entry_);
    return;
  }

  // ET_EXEC/ET_DYN：走 Spike 的 HTIF/ELF 装载（含符号表 -> tohost/fromhost）。
  htif_t::start();
  entry_ = entry_override_.value_or(get_entry_point());
  proc_->reset(entry_);
}

bool Sim::maybe_load_relocatable_elf() {
  if (elf_path_.empty()) return false;
  std::vector<uint8_t> buf;
  if (!read_file(elf_path_, &buf) || buf.size() < sizeof(Elf32_Ehdr)) return false;
  const bool is64 = buf[EI_CLASS] == ELFCLASS64;
  Elf64_Ehdr eh64;
  std::memcpy(&eh64, buf.data(), sizeof(eh64));
  if (eh64.e_type != ET_REL) return false;

  uint64_t first_func = 0;
  uint64_t start = find_start_symbol(buf, is64, &first_func);

  std::fprintf(stderr,
               "rm-spike: %s 是 ET_REL 目标文件，按单目标文件直接装载（无重定位）；"
               "建议使用 ld.lld 链接后执行 ET_EXEC\n",
               elf_path_.c_str());

  uint64_t cursor = elf_base_;
  uint64_t first_exec = 0;
  auto align8 = [](uint64_t v) { return (v + 7) & ~7ull; };

  if (is64) {
    const Elf64_Ehdr* eh = reinterpret_cast<const Elf64_Ehdr*>(buf.data());
    const Elf64_Shdr* sh = reinterpret_cast<const Elf64_Shdr*>(buf.data() + eh->e_shoff);
    for (unsigned i = 0; i < eh->e_shnum; ++i) {
      if (!(sh[i].sh_flags & SHF_ALLOC) || sh[i].sh_size == 0) continue;
      uint64_t addr = sh[i].sh_addr ? sh[i].sh_addr : align8(cursor);
      if (sh[i].sh_addr == 0) cursor = align8(addr + sh[i].sh_size);
      if (first_exec == 0 && (sh[i].sh_flags & SHF_EXECINSTR)) first_exec = addr;
      if (sh[i].sh_type == SHT_NOBITS) {
        std::vector<uint8_t> zeros(sh[i].sh_size, 0);
        write_target(zeros.data(), zeros.size(), addr);
      } else {
        write_target(buf.data() + sh[i].sh_offset, sh[i].sh_size, addr);
      }
    }
  } else {
    const Elf32_Ehdr* eh = reinterpret_cast<const Elf32_Ehdr*>(buf.data());
    const Elf32_Shdr* sh = reinterpret_cast<const Elf32_Shdr*>(buf.data() + eh->e_shoff);
    for (unsigned i = 0; i < eh->e_shnum; ++i) {
      if (!(sh[i].sh_flags & SHF_ALLOC) || sh[i].sh_size == 0) continue;
      uint64_t addr = sh[i].sh_addr ? sh[i].sh_addr : align8(cursor);
      if (sh[i].sh_addr == 0) cursor = align8(addr + sh[i].sh_size);
      if (first_exec == 0 && (sh[i].sh_flags & SHF_EXECINSTR)) first_exec = addr;
      if (sh[i].sh_type == SHT_NOBITS) {
        std::vector<uint8_t> zeros(sh[i].sh_size, 0);
        write_target(zeros.data(), zeros.size(), addr);
      } else {
        write_target(buf.data() + sh[i].sh_offset, sh[i].sh_size, addr);
      }
    }
  }

  entry_ = start ? start : (first_func ? first_func : first_exec);
  return true;
}

void Sim::idle() {
  if (!proc_) return;
  if (proc_->halted()) {
    // HTIF 退出码约定：exit_code() = exitcode >> 1，所以把退出码左移一位传入。
    htif_exit(proc_->exit_code() << 1);
    return;
  }
  proc_->step(/*n=*/10000);
  if (proc_->halted()) htif_exit(proc_->exit_code() << 1);
}

int Sim::run() {
  if (!proc_) {
    std::fprintf(stderr, "rm-spike: 内部错误：未绑定 RM 处理器\n");
    return 1;
  }

  // 捕获对 tohost 的写：HTIF 设备 0/命令 0 = exit，payload>>1 即退出码
  // （tohost=1 表示 exit(0)，与 spike/riscv-tests 约定一致）。
  const uint64_t tohost = tohost_override_.value_or(get_tohost_addr());
  proc_->set_store_observer([this, tohost](uint64_t addr, uint64_t value, unsigned len) {
    if (tohost == 0 || addr != (tohost & ~7ull) || len != 8 || value == 0) return;
    const uint32_t device = static_cast<uint32_t>(value >> 56);
    const uint32_t cmd = static_cast<uint32_t>((value >> 48) & 0xff);
    if (device != 0 || cmd != 0) {
      std::fprintf(stderr,
                   "rm-spike: 暂不支持的 HTIF 命令 device=%u cmd=%u (tohost=0x%llx)\n",
                   device, cmd, static_cast<unsigned long long>(value));
      htif_exit(1 << 1);
      return;
    }
    htif_exit(static_cast<int>(static_cast<uint32_t>(value & kAddrMask48)));
  });

  const int htif_rc = htif_t::run();
  if (proc_->halted() || proc_->error()) return proc_->exit_code();
  return htif_rc;
}

}  // namespace rm
