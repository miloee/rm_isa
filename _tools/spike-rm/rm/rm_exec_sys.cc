//===- rm_exec_sys.cc - RM 系统：CSR / SYS / lu12i / auipc ----------*- C++ -*-===//
//
// class 4：
//   subop 0：csrrw/csrrwi/csrrs/csrrsi/csrrc/csrrci（4096 个 CSR，
//            funct3 编号为寄存器/立即数成对：0/1、2/3、4/5）；
//   subop 1：funct3 = lu12i / auipc / SYS（imm18 = 系统操作号）。
// SYS：ecall/ebreak/wfi/fence/fence.i/pause/rdcycle/rdtime。
//   - 默认 ecall = 停机，退出码 = r21 & 0xff（与 rmsim 一致，也是 HTIF 退出码约定）；
//   - --syscall 时按 Linux ABI 处理 write/exit/brk（r28=号，r21-r23=参数）；
//   - ebreak 有 mtvec 时进入 trap(cause=3)，否则同样停机；
//   - wfi/fence/pause 为 NOP；rdcycle/rdtime 返回已退役步数。
//
//===----------------------------------------------------------------------===//

#include "rm_exec_sys.h"

#include <cstdint>
#include <cstring>
#include <cstdio>
#include <map>
#include <string>
#include <vector>

#include "rm_processor.h"

namespace rm {
namespace {
// 用户态 fd 表（openat 打开宿主文件后，read/write/lseek/close 通过它转发）
std::map<int, std::FILE *> g_fdtab;
int g_next_fd = 3;
uint64_t g_mmap_top = 0x400000;  // 简易 mmap 分配区（4MB 起）
constexpr uint64_t kCsrMtvec = 0x305;
}  // namespace

bool exec_sys(Processor& proc, const Insn& d) {
  if (d.group == ExecGroup::Csr) {
    const uint32_t csrno = static_cast<uint32_t>(d.imm) & 0xfff;
    const uint64_t src =
        (d.op & 1) ? static_cast<uint64_t>(d.rs1 & 0x1f) : proc.reg(d.rs1);
    const uint64_t old = proc.csr(csrno);
    uint64_t nv = old;
    switch (d.op >> 1) {
      case 0: nv = src; break;               // csrrw(i)
      case 1: nv = old | src; break;         // csrrs(i)
      default: nv = old & ~src; break;       // csrrc(i)
    }
    proc.set_csr(csrno, nv);
    proc.set_reg(d.rd, old);
    return true;
  }

  // class 4 subop 1（lu12i / auipc / SYS）
  if (d.op == 0) {  // lu12i：rd = sext(imm18) << 12
    proc.set_reg(d.rd, static_cast<uint64_t>(d.imm) << 12);
    return true;
  }
  if (d.op == 1) {  // auipc：rd = pc + sext(imm18) << 11（与 11 位 addi 配对，地址只需两条）
    proc.set_reg(d.rd, d.pc + (static_cast<uint64_t>(d.imm) << 11));
    return true;
  }
  if (d.op != 2) return false;

  switch (static_cast<uint32_t>(d.imm)) {  // SYS（imm18 = 系统操作号）
    case 0:  // ecall
      if (proc.syscall_mode()) {
        const uint64_t nr = proc.reg(28);
        if (nr == 64) {  // write(fd, buf, len)
          const uint64_t fd = proc.reg(21), buf = proc.reg(22), len = proc.reg(23);
          uint8_t chunk[256];
          uint64_t done = 0;
          while (done < len) {
            const unsigned n =
                static_cast<unsigned>((len - done > sizeof(chunk)) ? sizeof(chunk)
                                                                  : (len - done));
            if (!proc.load_mem(buf + done, n, chunk)) {
              proc.set_reg(21, static_cast<uint64_t>(-14));
              return true;
            }
            if (fd == 1) std::fwrite(chunk, 1, n, stdout);
            else if (fd == 2) std::fwrite(chunk, 1, n, stderr);
            else {
              auto it = g_fdtab.find(static_cast<int>(fd));
              if (it == g_fdtab.end()) {
                proc.set_reg(21, static_cast<uint64_t>(-9));  // -EBADF
                return true;
              }
              std::fwrite(chunk, 1, n, it->second);
            }
            done += n;
          }
          proc.set_reg(21, len);
        } else if (nr == 63) {  // read(fd, buf, len)
          const uint64_t fd = proc.reg(21), buf = proc.reg(22), len = proc.reg(23);
          auto it = fd == 0 ? g_fdtab.end() : g_fdtab.find(static_cast<int>(fd));
          if (fd != 0 && it == g_fdtab.end()) {
            proc.set_reg(21, static_cast<uint64_t>(-9));  // -EBADF
          } else if (len > (1u << 20)) {
            proc.set_reg(21, static_cast<uint64_t>(-14));  // -EFAULT
          } else {
            std::vector<uint8_t> tmp(static_cast<size_t>(len));
            std::FILE *fp = fd == 0 ? stdin : it->second;
            const size_t got = std::fread(tmp.data(), 1, tmp.size(), fp);
            if (got && !proc.store_mem(buf, static_cast<unsigned>(got), tmp.data()))
              proc.set_reg(21, static_cast<uint64_t>(-14));
            else
              proc.set_reg(21, got);
          }
        } else if (nr == 93) {  // exit(code)
          proc.halt(static_cast<int>(proc.reg(21) & 0xff));
        } else if (nr == 56) {  // openat(dirfd, path, flags, mode)
          const uint64_t path = proc.reg(22), flags = proc.reg(23);
          std::string p;
          for (int i = 0; i < 4096; i++) {
            uint8_t c = 0;
            if (!proc.load_mem(path + i, 1, &c)) break;
            if (c == 0) break;
            p.push_back(static_cast<char>(c));
          }
          // 与 rmsim 一致：按 access/creat/trunc 位决定模式。
          const int fl = static_cast<int>(flags);
          const bool write = (fl & 3) != 0;
          const bool create = (fl & 0x40) != 0;
          const bool trunc = (fl & 0x200) != 0;
          const char *mode = write ? ((create || trunc) ? "wb" : "r+b") : "rb";
          std::FILE *fp = p.empty() ? nullptr : std::fopen(p.c_str(), mode);
          if (!fp) {
            proc.set_reg(21, static_cast<uint64_t>(-2));  // -ENOENT
          } else {
            const int fd = g_next_fd++;
            g_fdtab[fd] = fp;
            proc.set_reg(21, static_cast<uint64_t>(fd));
          }
        } else if (nr == 57) {  // close(fd)
          const int fd = static_cast<int>(proc.reg(21));
          if (fd >= 0 && fd <= 2) {  // 标准流：允许关闭
            proc.set_reg(21, 0);
            break;
          }
          auto it = g_fdtab.find(fd);
          if (it == g_fdtab.end()) {
            proc.set_reg(21, static_cast<uint64_t>(-9));
          } else {
            std::fclose(it->second);
            g_fdtab.erase(it);
            proc.set_reg(21, 0);
          }
        } else if (nr == 62) {  // lseek(fd, off, whence)
          const int fd = static_cast<int>(proc.reg(21));
          const long off = static_cast<long>(proc.reg(22));
          const int whence = static_cast<int>(proc.reg(23));
          const int w = whence == 0 ? SEEK_SET : (whence == 1 ? SEEK_CUR : SEEK_END);
          auto it = g_fdtab.find(fd);
          if (it == g_fdtab.end()) {
            proc.set_reg(21, static_cast<uint64_t>(-9));
          } else {
            std::fseek(it->second, off, w);
            proc.set_reg(21, static_cast<uint64_t>(std::ftell(it->second)));
          }
        } else if (nr == 214) {  // brk(addr)
          // 与 rmsim 一致：不得越过 mmap 区起点。
          if (proc.reg(21) != 0 && proc.reg(21) < g_mmap_top)
            proc.set_brk(proc.reg(21));
          proc.set_reg(21, proc.brk());
        } else if (nr == 94) {  // exit_group(code)
          proc.halt(static_cast<int>(proc.reg(21) & 0xff));
        } else if (nr == 222) {  // mmap(addr,len,prot,flags,fd,off)
          const uint64_t len = proc.reg(22);
          if (len == 0) {
            proc.set_reg(21, static_cast<uint64_t>(-22));
          } else {
            const uint64_t a = (g_mmap_top + 0xfff) & ~static_cast<uint64_t>(0xfff);
            uint8_t zeros[256] = {};
            // 与 rmsim 同策略：实际可写内存范围由 store_mem 判定，不再额外
            // 限制 1MB（两模拟器对同一程序必须给出相同结果）。
            bool ok = true;
            for (uint64_t off = 0; ok && off < len; off += sizeof(zeros)) {
              const unsigned n = static_cast<unsigned>(
                  (len - off > sizeof(zeros)) ? sizeof(zeros) : (len - off));
              ok = proc.store_mem(a + off, n, zeros);
            }
            if (!ok) {
              proc.set_reg(21, static_cast<uint64_t>(-12));
            } else {
              g_mmap_top = a + len;
              proc.set_reg(21, a);
            }
          }
        } else if (nr == 215) {  // munmap
          proc.set_reg(21, 0);
        } else if (nr == 226) {  // mprotect
          proc.set_reg(21, 0);
        } else if (nr == 172) {  // getpid
          proc.set_reg(21, 1);
        } else if (nr == 96) {  // set_tid_address(ptr) -> tid
          proc.set_reg(21, 1);
        } else if (nr == 98) {  // futex
          // 单线程立即返回 0 = 虚假唤醒；futex 语义允许，musl 会重查条件。
          proc.set_reg(21, 0);
        } else if (nr == 134) {  // rt_sigaction
          proc.set_reg(21, 0);
        } else if (nr == 135) {  // rt_sigprocmask
          proc.set_reg(21, 0);
        } else if (nr == 139) {  // rt_sigreturn
          proc.set_reg(21, 0);
        } else if (nr == 80) {  // fstat：写零
          uint8_t z[128] = {};
          proc.set_reg(21, proc.store_mem(proc.reg(22), sizeof(z), z)
                               ? 0
                               : static_cast<uint64_t>(-14));
        } else if (nr == 291) {  // statx：写零
          uint8_t z[256] = {};
          proc.set_reg(21, proc.store_mem(proc.reg(24), sizeof(z), z)
                               ? 0
                               : static_cast<uint64_t>(-14));
        } else if (nr == 174 || nr == 175 || nr == 176 || nr == 177) {
          proc.set_reg(21, 0);
        } else if (nr == 124) {  // sched_yield
          proc.set_reg(21, 0);
        } else if (nr == 115) {  // clock_nanosleep
          proc.set_reg(21, 0);
        } else if (nr == 216) {  // mremap：-ENOSYS 让 musl 回退
          proc.set_reg(21, static_cast<uint64_t>(-38));
        } else if (nr == 113) {  // clock_gettime(clk, ts)
          const uint64_t ts = proc.reg(22);
          uint8_t z[16] = {};
          proc.set_reg(21, proc.store_mem(ts, sizeof(z), z)
                               ? 0
                               : static_cast<uint64_t>(-14));
        } else if (nr == 169) {  // gettimeofday(tv, tz)
          const uint64_t tv = proc.reg(21);
          uint8_t z[16] = {};
          proc.set_reg(21, proc.store_mem(tv, sizeof(z), z)
                               ? 0
                               : static_cast<uint64_t>(-14));
        } else if (nr == 278) {  // getrandom(buf,len,flags)：a0=buf, a1=len, a2=flags
          const uint64_t buf = proc.reg(21), len = proc.reg(22);
          uint8_t chunk[256];
          bool ok = true;
          for (uint64_t off = 0; ok && off < len; off += sizeof(chunk)) {
            const unsigned n = static_cast<unsigned>(
                (len - off > sizeof(chunk)) ? sizeof(chunk) : (len - off));
            for (unsigned i = 0; i < n; i++)
              chunk[i] = static_cast<uint8_t>((off + i) * 37 + 11);
            ok = proc.store_mem(buf + off, n, chunk);
          }
          proc.set_reg(21, ok ? len : static_cast<uint64_t>(-14));
        } else if (nr == 66) {  // writev(fd, iov, cnt)
          const uint64_t fd = proc.reg(21), iov = proc.reg(22), cnt = proc.reg(23);
          uint64_t total = 0;
          bool bad = false;
          for (uint64_t i = 0; i < cnt && !bad; i++) {
            uint8_t ent[16];
            if (!proc.load_mem(iov + i * 16, sizeof(ent), ent)) { bad = true; break; }
            uint64_t base = 0, len = 0;
            std::memcpy(&base, ent, 8);
            std::memcpy(&len, ent + 8, 8);
            if (len > (1u << 20)) { bad = true; break; }
            std::vector<uint8_t> tmp(static_cast<size_t>(len));
            if (len && !proc.load_mem(base, static_cast<unsigned>(len), tmp.data())) {
              bad = true;
              break;
            }
            if (fd == 1) std::fwrite(tmp.data(), 1, len, stdout);
            else if (fd == 2) std::fwrite(tmp.data(), 1, len, stderr);
            else {
              auto it = g_fdtab.find(static_cast<int>(fd));
              if (it != g_fdtab.end()) std::fwrite(tmp.data(), 1, len, it->second);
            }
            total += len;
          }
          proc.set_reg(21, bad ? static_cast<uint64_t>(-14) : total);
        } else {
          proc.set_reg(21, static_cast<uint64_t>(-38));  // -ENOSYS
        }
      } else {
        proc.halt(static_cast<int>(proc.reg(21) & 0xff));
      }
      return true;

    case 1:  // ebreak
      if (proc.csr(kCsrMtvec) != 0) {
        proc.trap(3);
      } else {
        proc.halt(static_cast<int>(proc.reg(21) & 0xff));
      }
      return true;

    case 2:  // wfi（功能模拟：NOP）
    case 3:  // fence
    case 4:  // fence.i
    case 5:  // pause
      return true;

    case 6:  // rdcycle
    case 7:  // rdtime
      proc.set_reg(d.rd, proc.steps());
      return true;

    default:
      return false;
  }
}

}  // namespace rm
