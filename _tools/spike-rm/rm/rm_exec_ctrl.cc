//===- rm_exec_ctrl.cc - RM 控制流：BRANCH / JAL / JALR -------------*- C++ -*-===//
//
// class 5：条件分支（funct 0-5 双寄存器比较，6-11 与零比较，12-13 位测试）。
//          编码里 bits[31:26] 是第一操作数、bits[25:20] 是第二寄存器/位号。
// class 6：JAL（off21×4）/ JALR（rs1+imm15）；rd=0 表示不链接（既不写链
//          接寄存器，r0 也不是硬连零，见规范 3.7）。
// 偏移均相对本指令地址（insn.pc）。
//
//===----------------------------------------------------------------------===//

#include "rm_exec_ctrl.h"

#include <cstdint>

#include "rm_processor.h"

namespace rm {

bool exec_ctrl(Processor& proc, const Insn& d) {
  switch (d.group) {
    case ExecGroup::Branch: {
      const uint64_t a = proc.reg(d.rd);   // bits[31:26]
      const uint64_t b = proc.reg(d.rs2);  // bits[25:20]
      bool take = false;
      switch (d.op) {
        case 0: take = (a == b); break;
        case 1: take = (a != b); break;
        case 2: take = (static_cast<int64_t>(a) < static_cast<int64_t>(b)); break;
        case 3: take = (static_cast<int64_t>(a) >= static_cast<int64_t>(b)); break;
        case 4: take = (a < b); break;
        case 5: take = (a >= b); break;
        case 6: take = (a == 0); break;
        case 7: take = (a != 0); break;
        case 8: take = (static_cast<int64_t>(a) < 0); break;
        case 9: take = (static_cast<int64_t>(a) >= 0); break;
        case 10: take = (static_cast<int64_t>(a) <= 0); break;
        case 11: take = (static_cast<int64_t>(a) > 0); break;
        case 12: take = (((a >> (d.rs2 & 63)) & 1) == 0); break;  // tbz
        case 13: take = (((a >> (d.rs2 & 63)) & 1) != 0); break;  // tbnz
        default: return false;
      }
      proc.count_branch(true, take);
      if (take) proc.set_pc(d.pc + static_cast<uint64_t>(d.imm));
      return true;
    }

    case ExecGroup::Jal: {
      proc.count_branch(false, true);
      const uint64_t target = d.pc + static_cast<uint64_t>(d.imm);
      if (d.rd != 0) proc.set_reg(d.rd, d.pc + 4);
      proc.set_pc(target);
      return true;
    }

    case ExecGroup::Jalr: {
      proc.count_branch(false, true);
      const uint64_t target = proc.reg(d.rs1) + static_cast<uint64_t>(d.imm);
      if (d.rd != 0) proc.set_reg(d.rd, d.pc + 4);
      proc.set_pc(target);
      return true;
    }

    default:
      return false;
  }
}

}  // namespace rm
