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
#include <cstdio>
#include <vector>

#include "rm_processor.h"

namespace rm {
namespace {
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
  if (d.op == 1) {  // auipc：rd = pc + sext(imm18) << 12
    proc.set_reg(d.rd, d.pc + (static_cast<uint64_t>(d.imm) << 12));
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
            done += n;
          }
          proc.set_reg(21, len);
        } else if (nr == 63) {  // read(fd, buf, len)
          const uint64_t fd = proc.reg(21), buf = proc.reg(22), len = proc.reg(23);
          if (fd != 0) {
            proc.set_reg(21, static_cast<uint64_t>(-9));  // -EBADF
          } else if (len > (1u << 20)) {
            proc.set_reg(21, static_cast<uint64_t>(-14));  // -EFAULT
          } else {
            std::vector<uint8_t> tmp(static_cast<size_t>(len));
            const size_t got = std::fread(tmp.data(), 1, tmp.size(), stdin);
            if (got && !proc.store_mem(buf, static_cast<unsigned>(got), tmp.data()))
              proc.set_reg(21, static_cast<uint64_t>(-14));
            else
              proc.set_reg(21, got);
          }
        } else if (nr == 93) {  // exit(code)
          proc.halt(static_cast<int>(proc.reg(21) & 0xff));
        } else if (nr == 214) {  // brk(addr)
          if (proc.reg(21) != 0) proc.set_brk(proc.reg(21));
          proc.set_reg(21, proc.brk());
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
