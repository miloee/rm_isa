//===- sim.cpp - RM 指令集 v1.3.1 功能模拟器 -----------------*- C++ -*-===//
//
// 编码规范：docs/RM-编码规范-v1.md（v1.3.1）
//   bit0 = 长度：0 = 32 位标量，1 = 64 位扩展（预留）
//   class = bits[3:1]（8 类），payload = bits[31:4]
//   寄存器 6 位：统一寄存器文件 r0..r63（ADR-001，FP 与标量共用；
//   r0-r15 是条件寄存器 c0-c15，r0 不是硬连零）
//
// 用法：
//   rmsim --image prog.bin [--out-addr HEX] [--max-steps N] [--entry HEX]
//         [--trace [--trace-from N --trace-to M]] [--stats] [--dump-regs]
//         [--syscall]
//   rmsim --check-encoding RM-Test-Vectors-v13.csv
//
// 约定：
//   - 内存 1MB 扁平面（0x0 起），image 文件加载到 0；
//   - ecall 停机，退出码 = r21（& 0xff）；--syscall 时按 Linux ABI 处理；
//   - --out-addr 指向的程序输出缓冲区在停机后打印到 stdout（NUL 结尾）。
//
//===----------------------------------------------------------------------===//

#include <cctype>
#include <cmath>
#include <cstdint>
#include <sys/stat.h>
#include <cstdio>
#include <map>
#include <cstdlib>
#include <cstring>
#include <chrono>
#include <string>
#include <vector>

namespace {

constexpr size_t kMemSize = 0x1000000;  // 16MB（与 spike-rm 对齐；给 mmap 区留空间）

// 信号帧常量（与 musl arch/rm/bits/signal.h 的 ucontext_t / mcontext_t 对齐）：
//   ucontext_t: uc_flags@0, uc_link@8, uc_stack@16(24B), uc_sigmask@40(128B),
//               uc_mcontext@168 (gregs[64] 512B, pc@+512)  => 688 字节
//   siginfo_t @688（128 字节）；整帧 816 字节（16 字节对齐）。
constexpr size_t kUcSize = 688;
constexpr size_t kSiSize = 128;
constexpr size_t kSigFrameSize = kUcSize + kSiSize;  // 816
constexpr size_t kUcSigMaskOff = 40;
constexpr size_t kUcMcontextOff = 168;
// rmsim 的 restorer trampoline（模拟内核给 handler 的返回地址 __restore_rt）：
//   lu12i r28, 0 ; addi r28, r28, 139 ; ecall
constexpr uint64_t kSigRestorer = 0xFFF000;

// 硬件异常（访存越界 / 非法指令）：--syscall 模式下转成 SIGSEGV / SIGILL
// 投递给用户 handler；没有 handler 时按旧行为打印诊断并退出。
struct SimFault {
  int sig;          // 11 = SIGSEGV，4 = SIGILL，5 = SIGTRAP
  uint64_t addr;    // 越界地址，或非法指令字
  unsigned size;    // 访存宽度（SIGSEGV）
  const char *msg;  // 诊断文本
};
constexpr int kMaxStepsDefault = 2000000000;

//===----------------------------------------------------------------------===//
// 浮点格式（规范 11.1 / 附录 A.3 格式编号）
//   0 s, 1 d, 2 h, 3 bf, 4 e4m3, 5 e5m2, 6 ue5m3
// 统一寄存器文件里 FP 值就是 r[] 的低位位型（f64 用满 64 位，f32 低 32 位，
// f16/bf16 低 16 位，fp8 低 8 位），写回时高位清零。
//===----------------------------------------------------------------------===//

enum FpFmt : int { FMT_S = 0, FMT_D = 1, FMT_H = 2, FMT_BF = 3, FMT_E4M3 = 4, FMT_E5M2 = 5, FMT_UE5M3 = 6 };

struct FpLayout {
  int ebits;
  int mbits;
  bool hasSign;
  bool hasInf;  // false = e4m3（无 Inf，指数全 1 且尾数全 1 表示 NaN）
  bool e4m3;
};

static const char *fpName(int fmt) {
  static const char *const kNames[] = {"s", "d", "h", "bf", "e4m3", "e5m2", "ue5m3"};
  return (fmt >= 0 && fmt < 7) ? kNames[fmt] : "?";
}

static int fpBits(int fmt) {
  switch (fmt) {
  case FMT_S: return 32;
  case FMT_D: return 64;
  case FMT_H: return 16;
  case FMT_BF: return 16;
  default: return 8;  // e4m3 / e5m2 / ue5m3
  }
}

static uint64_t fpMask(int fmt) {
  const int n = fpBits(fmt);
  return (n >= 64) ? ~0ull : ((1ull << n) - 1);
}

static FpLayout fpLayout(int fmt) {
  switch (fmt) {
  case FMT_S: return {8, 23, true, true, false};
  case FMT_D: return {11, 52, true, true, false};
  case FMT_H: return {5, 10, true, true, false};
  case FMT_BF: return {8, 7, true, true, false};
  case FMT_E4M3: return {4, 3, true, false, true};
  case FMT_E5M2: return {5, 2, true, true, false};
  default: return {5, 3, false, true, false};  // ue5m3：无符号
  }
}

// 窄格式位型 -> double（s/d 走硬件转换，保证位精确）。
static double decodeFpBits(uint64_t bits, int fmt) {
  if (fmt == FMT_S) {
    uint32_t b = static_cast<uint32_t>(bits);
    float f;
    std::memcpy(&f, &b, 4);
    return static_cast<double>(f);
  }
  if (fmt == FMT_D) {
    double v;
    std::memcpy(&v, &bits, 8);
    return v;
  }
  const FpLayout L = fpLayout(fmt);
  const int total = (L.hasSign ? 1 : 0) + L.ebits + L.mbits;
  bits &= ((1ull << total) - 1);
  const bool sign = L.hasSign && (((bits >> (L.ebits + L.mbits)) & 1) != 0);
  const uint64_t mfield = bits & ((1ull << L.mbits) - 1);
  const unsigned efield = static_cast<unsigned>((bits >> L.mbits) & ((1u << L.ebits) - 1));
  const int bias = (1 << (L.ebits - 1)) - 1;
  const int allOnes = (1 << L.ebits) - 1;
  if (efield == static_cast<unsigned>(allOnes)) {
    if (L.hasInf) {
      if (mfield == 0) return sign ? -INFINITY : INFINITY;
      return NAN;
    }
    if (mfield == ((1ull << L.mbits) - 1)) return NAN;  // e4m3 NaN
  }
  double val;
  if (efield == 0)
    val = std::ldexp(static_cast<double>(mfield), 1 - bias - L.mbits);
  else
    val = std::ldexp(static_cast<double>((1ull << L.mbits) + mfield),
                     static_cast<int>(efield) - bias - L.mbits);
  return sign ? -val : val;
}

// double -> 窄格式位型（就近到偶数舍入；e4m3 无 Inf，饱和到最大有限值；
// ue5m3 无符号，负值饱和到最小正值 0）。
static uint64_t encodeFpBits(double v, int fmt) {
  if (fmt == FMT_S) {
    float f = static_cast<float>(v);
    uint32_t b;
    std::memcpy(&b, &f, 4);
    return b;
  }
  if (fmt == FMT_D) {
    uint64_t b;
    std::memcpy(&b, &v, 8);
    return b;
  }
  const FpLayout L = fpLayout(fmt);
  const int signpos = L.ebits + L.mbits;
  const uint64_t sign = (L.hasSign && std::signbit(v)) ? 1ull : 0ull;
  double av = std::fabs(v);
  if (!L.hasSign && v < 0.0) av = 0.0;  // ue5m3：负值饱和到最小正值
  const int bias = (1 << (L.ebits - 1)) - 1;
  const int allOnes = (1 << L.ebits) - 1;
  const int maxNormalField = L.hasInf ? (allOnes - 1) : allOnes;
  const int maxNormalExp = maxNormalField - bias;
  const int minNormalExp = 1 - bias;
  const uint64_t maxMant = (1ull << L.mbits) - 1;
  auto pack = [&](uint64_t s, int ef, uint64_t mf) -> uint64_t {
    return (s << signpos) | (static_cast<uint64_t>(ef) << L.mbits) | mf;
  };
  if (std::isnan(v)) {
    if (!L.hasInf) return pack(sign, allOnes, maxMant);       // e4m3 NaN
    return pack(sign, allOnes, 1ull << (L.mbits - 1));        // quiet NaN
  }
  if (std::isinf(av)) {
    if (L.hasInf) return pack(sign, allOnes, 0);
    return pack(sign, maxNormalField, maxMant - 1);           // e4m3 饱和
  }
  if (av == 0.0) return pack(sign, 0, 0);
  int e = 0;
  std::frexp(av, &e);
  const int exp = e - 1;  // av = 1.xxx * 2^exp
  if (exp < minNormalExp) {  // 次正规 / 舍入到最小正规
    const double scaled = std::ldexp(av, L.mbits - minNormalExp);
    const double rr = std::nearbyint(scaled);
    const uint64_t mant = static_cast<uint64_t>(rr);
    if (mant >= (1ull << L.mbits)) return pack(sign, 1, 0);
    return pack(sign, 0, mant);
  }
  if (exp > maxNormalExp) {
    if (L.hasInf) return pack(sign, allOnes, 0);
    return pack(sign, maxNormalField, maxMant - 1);
  }
  const double scaled = std::ldexp(av, L.mbits - exp);
  const double rr = std::nearbyint(scaled);
  uint64_t mant = static_cast<uint64_t>(rr);
  int ef = exp + bias;
  if (mant == (1ull << (L.mbits + 1))) {
    mant >>= 1;
    ++ef;
  }
  if (ef > maxNormalField) {
    if (L.hasInf) return pack(sign, allOnes, 0);
    return pack(sign, maxNormalField, maxMant - 1);
  }
  uint64_t mf = mant - (1ull << L.mbits);
  if (!L.hasInf && ef == allOnes && mf == maxMant) mf = maxMant - 1;  // 避开 NaN 位型
  return pack(sign, ef, mf);
}

static uint64_t getFpRaw(const uint64_t *r, int idx, int fmt) { return r[idx] & fpMask(fmt); }
static double getFp(const uint64_t *r, int idx, int fmt) { return decodeFpBits(getFpRaw(r, idx, fmt), fmt); }
static void setFp(uint64_t *r, int idx, int fmt, double v) { r[idx] = encodeFpBits(v, fmt) & fpMask(fmt); }

// fclass 10 位掩码（RISC-V fclass 语义）。
static uint64_t fpClassify(uint64_t raw, int fmt) {
  const FpLayout L = fpLayout(fmt);
  const int total = (L.hasSign ? 1 : 0) + L.ebits + L.mbits;
  raw &= ((1ull << total) - 1);
  const bool sign = L.hasSign && (((raw >> (L.ebits + L.mbits)) & 1) != 0);
  const uint64_t mf = raw & ((1ull << L.mbits) - 1);
  const unsigned ef = static_cast<unsigned>((raw >> L.mbits) & ((1u << L.ebits) - 1));
  const int allOnes = (1 << L.ebits) - 1;
  if (L.hasInf && ef == static_cast<unsigned>(allOnes)) {
    if (mf == 0) return sign ? (1ull << 0) : (1ull << 7);
    const bool quiet = ((mf >> (L.mbits - 1)) & 1) != 0;
    return quiet ? (1ull << 9) : (1ull << 8);
  }
  if (!L.hasInf && ef == static_cast<unsigned>(allOnes) && mf == ((1ull << L.mbits) - 1))
    return 1ull << 9;  // e4m3 NaN
  if (ef == 0 && mf == 0) return sign ? (1ull << 3) : (1ull << 4);
  if (ef == 0) return sign ? (1ull << 2) : (1ull << 5);
  return sign ? (1ull << 1) : (1ull << 6);
}

//===----------------------------------------------------------------------===//
// 架构状态
//===----------------------------------------------------------------------===//

struct Sim {
  std::map<int, FILE *> fdtab;  // 用户态 fd -> 宿主 FILE*
  int nextFd = 3;

  uint64_t r[64] = {};  // 统一寄存器文件（标量与 FP 共用）
  std::vector<uint8_t> mem;
  uint64_t csr[4096] = {};  // 0x300 mstatus, 0x305 mtvec, 0x341 mepc, 0x342 mcause
  bool syscallMode = false;
  uint64_t brk = 0x80000;
  uint64_t mmapTop = 0x400000;  // 简易 mmap 分配区（4MB 起）
  int trapCount = 0;
  // 动态控制流统计（执行过的指令计数）
  uint64_t dynBranches = 0;  // 条件分支 + jal/jalr
  uint64_t dynCond = 0;      // 条件分支
  uint64_t dynTaken = 0;     // taken 的条件分支
  uint64_t dynJumps = 0;     // jal/jalr（调用/返回/跳转）
  uint64_t pc = 0;
  uint64_t steps = 0;
  bool halt = false;
  int exitCode = 0;
  uint64_t virtNs = 0;           // 虚拟时钟（ns）：clock_gettime/gettimeofday 读它，
                                 // nanosleep/clock_nanosleep 推进它，futex 超时
                                 // 在全阻塞时把它推进到最早 deadline

  // ---- 信号（用户态模拟）----
  // Linux ABI 的 rt_sigaction / rt_sigprocmask / rt_sigreturn + kill / tkill /
  // tgkill。信号帧布局见 docs/RM-ABI-v1.md §8.3。
  uint64_t sigHandler[65] = {};  // 0 = SIG_DFL，1 = SIG_IGN，其它 = handler 地址
  uint64_t sigFlags[65] = {};
  uint64_t sigRestorer[65] = {}; // SA_RESTORER：libc 提供的 rt_sigreturn 跳板
  uint64_t sigSaMask[65] = {};   // sa_mask（内核 sigset：8 字节）
  bool inExec = false;           // 正在执行用户指令（fault → 信号）
  uint64_t sigFaultAddr = 0;     // 硬件异常时的 si_addr / si_code
  int sigFaultCode = 0;
  uint64_t altSp = 0;            // sigaltstack 备用栈
  uint64_t altSize = 0;
  int altFlags = 2;              // SS_DISABLE

  // ---- 线程（clone + 协作式调度）----
  // 每个线程保存自己的寄存器/PC 与 futex 阻塞状态；内存共享（CLONE_VM）。
  struct Thread {
    uint64_t r[64] = {};
    uint64_t pc = 0;
    uint64_t clearTid = 0;    // CLONE_CHILD_CLEARTID：退出时写 0 + futex wake
    uint64_t sigBlocked = 0;  // 每线程信号掩码：bit(sig-1) = 被阻塞
    uint64_t sigPending = 0;  // 每线程待处理信号：bit(sig-1) = 待投递
    uint64_t robustHead = 0;  // set_robust_list 注册的 head 指针
    uint64_t robustLen = 0;
    int tid = 0;
    bool alive = false;
    bool blocked = false;
    uint64_t waitAddr = 0;      // futex 等待地址
    uint64_t waitDeadline = 0;  // futex 超时（虚拟时钟 ns；0 = 无超时）
  };
  std::vector<Thread> threads;
  int curThread = 0;
  int nextTid = 2;

  Sim() : mem(kMemSize, 0) {
    threads.resize(1);
    threads[0].tid = 1;
    threads[0].alive = true;
    // restorer trampoline：handler 返回时跳到它，执行 SYS_rt_sigreturn。
    store32(kSigRestorer + 0, 0x72000008u);  // lu12i r28, 0
    store32(kSigRestorer + 4, 0x71C008B4u);  // addi r28, r28, 139
    store32(kSigRestorer + 8, 0x02800008u);  // ecall
  }

  inline void checkMem(uint64_t addr, unsigned n) const {
    // 注意：addr 来自 64 位寄存器，可能是"负数"（极大 uint64）。用 addr+n 判断会溢出回绕，
    // 必须拆成两个比较，否则非法访问会静默越界写堆（UB）。
    if (addr > kMemSize || n > kMemSize - addr) {
      if (inExec) throw SimFault{11, addr, n, "bad memory access"};
      std::fprintf(stderr, "rmsim: bad memory access addr=0x%llx size=%u\n",
                   (unsigned long long)addr, n);
      if (getenv("RM_DEBUG_REGS")) {
        std::fprintf(stderr, " pc=0x%llx steps=%llu",
                     (unsigned long long)(pc ? pc - 4 : 0),
                     (unsigned long long)steps);
        for (int i = 0; i < 64; i++)
          std::fprintf(stderr, " r%d=0x%llx", i, (unsigned long long)r[i]);

        std::fprintf(stderr, "\n");
      }
      std::exit(3);
    }
  }
  inline uint64_t load64(uint64_t addr) const {
    checkMem(addr, 8);
    uint64_t v;
    std::memcpy(&v, mem.data() + addr, 8);
    return v;
  }
  inline void store64(uint64_t addr, uint64_t v) {
    checkMem(addr, 8);
    std::memcpy(mem.data() + addr, &v, 8);
  }
  inline uint32_t load32(uint64_t addr) const {
    checkMem(addr, 4);
    uint32_t v;
    std::memcpy(&v, mem.data() + addr, 4);
    return v;
  }
  inline void store32(uint64_t addr, uint32_t v) {
    checkMem(addr, 4);
    std::memcpy(mem.data() + addr, &v, 4);
  }
  inline uint16_t load16(uint64_t addr) const {
    checkMem(addr, 2);
    uint16_t v;
    std::memcpy(&v, mem.data() + addr, 2);
    return v;
  }
  inline void store16(uint64_t addr, uint16_t v) {
    checkMem(addr, 2);
    std::memcpy(mem.data() + addr, &v, 2);
  }
  inline uint8_t load8(uint64_t addr) const {
    checkMem(addr, 1);
    return mem[addr];
  }
  inline void store8(uint64_t addr, uint8_t v) {
    checkMem(addr, 1);
    mem[addr] = v;
  }
};

static inline int64_t sext(uint64_t v, unsigned bits) {
  const unsigned shift = 64 - bits;
  return static_cast<int64_t>(v << shift) >> shift;
}

[[noreturn]] static void fatal(const char *msg, uint64_t /*pc*/) {
  // 非法指令/非法字段 → SIGILL；无 handler 时由 handleUserFault 还原原诊断。
  throw SimFault{4, 0, 0, msg};
}

// 进入 trap：写 mepc/mcause；若设置了 mtvec 则跳过去，否则报错退出。
static void trap(Sim &s, uint64_t pc, uint64_t cause) {
  s.csr[0x341] = pc;
  s.csr[0x342] = cause;
  if (s.csr[0x305] != 0) {
    s.pc = s.csr[0x305];
    ++s.trapCount;
    return;
  }
  if (s.inExec && s.syscallMode && s.sigHandler[5] > 1)  // SIGTRAP
    throw SimFault{5, 0, 0, "trap"};
  std::fprintf(stderr, "rmsim: trap cause=%llu at pc=0x%llx (no mtvec)\n",
               static_cast<unsigned long long>(cause),
               static_cast<unsigned long long>(pc));
  std::exit(3);
}

//===----------------------------------------------------------------------===//
// 译码（v1.3.1）
//===----------------------------------------------------------------------===//

enum OpKind : uint8_t { OP_REG = 0, OP_IMM = 1, OP_COND = 2 };

struct Operand {
  uint8_t kind = OP_REG;
  int64_t value = 0;
};

struct Insn {
  uint32_t w = 0;
  uint8_t cls = 0;   // class = bits[3:1]
  uint8_t sub = 0;   // 类内 subop（g）：class 0/1 为 group，class 2/4/6 为 subop
  uint8_t op = 0;    // sub 内的 functor（class 0/1 用 op5/op6；其它为 funct4/3/2）
  uint8_t fmt = 0;   // class 1：flags2 = fmt（0 s,1 d,2 h,3 bf）
  uint8_t rd = 0;    // bits[31:26]
  uint8_t rs1 = 0;   // bits[25:20]
  uint8_t rs2 = 0;   // bits[19:14]
  uint8_t cond = 0;  // CSEL 条件寄存器号 c0-c15
  int64_t imm = 0;   // 已按访问宽度/指令单位缩放的立即数/偏移
  uint8_t nops = 0;  // 汇编形式操作数（--check-encoding / --trace 用）
  Operand ops[4];
  char mn[24] = {};  // 助记符（withAsm 时填写）
};

static const char *const kG0[] = {
    "add", "sub", "mul",  "div",  "rem",  "min", "max",  "sll",
    "srl", "sra", "and",  "or",   "xor",  "nor", "slt",  "sltu",
    "addw", "subw", "sllw", "srlw", "sraw", "mulw", "divw", "divuw",
    "remw", "remuw", "mulh", "mulhsu", "mulhu", "minu", "maxu"};
static const char *const kG1[] = {"clz",  "ctz",  "cpop", "rev8",  "rev16",
                                  "rol",  "ror",  "andn", "orn",   "xnor",
                                  "sext.b", "sext.h", "zext.b", "zext.h", "orc.b"};
static const char *const kG1X[] = {"pack",  "packh", "bclr", "bclri", "binv",
                                   "binvi", "bset",  "bseti", "bext", "bexti"};
static const char *const kG2[] = {"mv",  "neg", "not",  "sltz", "sgtz",
                                  "seqz", "snez", "divu", "remu"};
static const char *const kIdx[] = {"lbx", "lbux", "lhx", "lhux", "lwx", "lwux",
                                   "ldx", "sbx", "shx", "swx",  "sdx"};
static const char *const kAmo[] = {"amoadd", "amoswap", "amoand", "amoor", "amoxor",
                                   "amomin", "amomax", "amominu", "amomaxu"};
static const char *const kFpArith[] = {"fadd", "fsub", "fmul", "fdiv"};
static const char *const kFpFma[] = {"fmadd", "fmsub", "fnmadd", "fnmsub"};
static const char *const kFpCmp[] = {"feq", "flt", "fle"};
static const char *const kIalu[] = {"addi", "addiw", nullptr, nullptr, nullptr, nullptr,
                                    nullptr, "slli", "srli", "srai", "andi", "ori",
                                    "xori", nullptr, "slti", "sltiu"};
static const char *const kLoadNames[] = {"lb", "lbu", "lh", "lhu", "lw", "lwu", "ld", "ldp"};
static const char *const kStoreNames[] = {"sb", "sh", "sw", "sd", "stp"};
static const char *const kCsrNames[] = {"csrrw", "csrrwi", "csrrs", "csrrsi", "csrrc", "csrrci"};
static const char *const kSysNames[] = {"ecall", "ebreak", "wfi", "fence",
                                       "fence.i", "pause", "rdcycle", "rdtime"};
static const char *const kBrCond[] = {"beq", "bne", "blt", "bge", "bltu", "bgeu"};
static const char *const kBrZero[] = {"beqz", "bnez", "bltz", "bgez", "blez", "bgtz"};
static const char *const kIntKind[] = {"w", "wu", "l", "lu"};

static inline void setMn(Insn &d, const char *s) {
  std::snprintf(d.mn, sizeof(d.mn), "%s", s);
}

// 按 class 解出 sub/op/操作数字段，并填汇编形式操作数（用于 trace/check）。
static bool decodeInsn(uint32_t w, Insn &d, bool withAsm) {
  d.w = w;
  d.cls = static_cast<uint8_t>((w >> 1) & 7);
  d.sub = d.op = d.fmt = d.cond = d.nops = 0;
  d.rd = static_cast<uint8_t>((w >> 26) & 0x3f);
  d.rs1 = static_cast<uint8_t>((w >> 20) & 0x3f);
  d.rs2 = static_cast<uint8_t>((w >> 14) & 0x3f);
  d.imm = 0;
  d.mn[0] = '\0';
  if (w & 1) return false;  // bit0=1：64 位扩展，预留

  auto reg = [](int64_t v) { return Operand{OP_REG, v}; };
  auto imm = [](int64_t v) { return Operand{OP_IMM, v}; };
  auto cond = [](int64_t v) { return Operand{OP_COND, v}; };

  switch (d.cls) {
  case 0: {  // R3 整数：funct8 = group3<<5 | op5
    const uint32_t funct = (w >> 6) & 0xff;
    d.sub = static_cast<uint8_t>(funct >> 5);
    d.op = static_cast<uint8_t>(funct & 0x1f);
    switch (d.sub) {
    case 0:  // 整数 ALU（op 0x00-0x1E 连续：统一编号 + W 扩展 + mulh 家族）
      if (d.op > 0x1e) return false;
      if (withAsm) setMn(d, kG0[d.op]);
      d.nops = 3;
      d.ops[0] = reg(d.rd); d.ops[1] = reg(d.rs1); d.ops[2] = reg(d.rs2);
      return true;
    case 1:  // 位操作
      if (d.op < 0x0f) {
        const bool three = (d.op >= 5 && d.op <= 9);  // rol/ror/andn/orn/xnor
        if (withAsm) setMn(d, kG1[d.op]);
        d.nops = static_cast<uint8_t>(three ? 3 : 2);
        d.ops[0] = reg(d.rd); d.ops[1] = reg(d.rs1);
        if (three) d.ops[2] = reg(d.rs2);
      } else if (d.op <= 0x18) {
        const int x = d.op - 0x0f;
        if (withAsm) setMn(d, kG1X[x]);
        const bool immForm = (x == 3 || x == 5 || x == 7 || x == 9);  // bclri/binvi/bseti/bexti
        d.nops = 3;
        d.ops[0] = reg(d.rd); d.ops[1] = reg(d.rs1);
        d.ops[2] = immForm ? imm(static_cast<int64_t>(d.rs2)) : reg(d.rs2);
      } else {
        return false;
      }
      return true;
    case 2:  // 一元/伪
      if (d.op > 8) return false;
      if (withAsm) setMn(d, kG2[d.op]);
      if (d.op == 7 || d.op == 8) {  // divu / remu 是 3 寄存器
        d.nops = 3;
        d.ops[0] = reg(d.rd); d.ops[1] = reg(d.rs1); d.ops[2] = reg(d.rs2);
      } else {
        d.nops = 2;
        d.ops[0] = reg(d.rd); d.ops[1] = reg(d.rs1);
      }
      return true;
    case 3:  // 索引访存
      if (d.op > 0x0a) return false;
      if (withAsm) setMn(d, kIdx[d.op]);
      d.nops = 3;
      d.ops[0] = reg(d.rd); d.ops[1] = reg(d.rs1); d.ops[2] = reg(d.rs2);
      return true;
    case 4:  // AMO（低 16）+ CAS
      if (d.op < 18) {
        if (withAsm)
          std::snprintf(d.mn, sizeof(d.mn), "%s.%s", kAmo[d.op >> 1],
                        (d.op & 1) ? "w" : "d");
      } else if (d.op == 0x12 || d.op == 0x13) {
        if (withAsm)
          std::snprintf(d.mn, sizeof(d.mn), "cas.%s", (d.op & 1) ? "w" : "d");
      } else {
        return false;
      }
      // 汇编顺序：rd, rs2(数据), (rs1 地址)
      d.nops = 3;
      d.ops[0] = reg(d.rd); d.ops[1] = reg(d.rs2); d.ops[2] = reg(d.rs1);
      return true;
    default:
      return false;  // group 5-7 预留
    }
  }
  case 1: {  // R3 FP：funct8 = group2<<6 | op6，flags2 = fmt
    const uint32_t funct = (w >> 6) & 0xff;
    d.sub = static_cast<uint8_t>(funct >> 6);
    d.op = static_cast<uint8_t>(funct & 0x3f);
    d.fmt = static_cast<uint8_t>((w >> 4) & 0x3);
    const char *fn = fpName(d.fmt);
    switch (d.sub) {
    case 0:  // 算术
      if (d.op < 4) {
        if (withAsm) std::snprintf(d.mn, sizeof(d.mn), "%s.%s", kFpArith[d.op], fn);
        d.nops = 3;
      } else if (d.op == 5 || d.op == 6) {
        if (withAsm) std::snprintf(d.mn, sizeof(d.mn), "%s.%s", d.op == 5 ? "fmin" : "fmax", fn);
        d.nops = 3;
      } else if (d.op >= 0x10 && d.op <= 0x12) {
        if (withAsm)
          std::snprintf(d.mn, sizeof(d.mn), "%s.%s",
                        d.op == 0x10 ? "fsgnj" : d.op == 0x11 ? "fsgnjn" : "fsgnjx", fn);
        d.nops = 3;
      } else if (d.op == 0x13) {
        if (withAsm) std::snprintf(d.mn, sizeof(d.mn), "fsqrt.%s", fn);
        d.nops = 2;
      } else {
        return false;
      }
      d.ops[0] = reg(d.rd); d.ops[1] = reg(d.rs1);
      if (d.nops == 3) d.ops[2] = reg(d.rs2);
      return true;
    case 1:  // FMA
      if (d.op > 3) return false;
      if (withAsm) std::snprintf(d.mn, sizeof(d.mn), "%s.%s", kFpFma[d.op], fn);
      d.nops = 3;
      d.ops[0] = reg(d.rd); d.ops[1] = reg(d.rs1); d.ops[2] = reg(d.rs2);
      return true;
    case 2:  // 比较（0-2）+ 浮点→整数（op 8-23）
      if (d.op < 3) {
        if (withAsm) std::snprintf(d.mn, sizeof(d.mn), "%s.%s", kFpCmp[d.op], fn);
        d.nops = 3;
        d.ops[0] = reg(d.rd); d.ops[1] = reg(d.rs1); d.ops[2] = reg(d.rs2);
        return true;
      }
      if (d.op >= 8 && d.op < 24) {
        const int q = d.op - 8, f = q / 4, kind = q % 4;
        if (withAsm)
          std::snprintf(d.mn, sizeof(d.mn), "fcvt.%s.%s", kIntKind[kind], fpName(f));
        d.nops = 2;
        d.ops[0] = reg(d.rd); d.ops[1] = reg(d.rs1);
        return true;
      }
      return false;
    case 3: {  // 转换/分类
      if (d.op < 42) {  // fp <-> fp：op = 6*src + dst'（dst'=dst 或 dst-1）
        const int src = d.op / 6, dd = d.op % 6;
        const int dst = (dd < src) ? dd : dd + 1;
        if (withAsm)
          std::snprintf(d.mn, sizeof(d.mn), "fcvt.%s.%s", fpName(dst), fpName(src));
        d.nops = 2;
        d.ops[0] = reg(d.rd); d.ops[1] = reg(d.rs1);
        return true;
      }
      if (d.op < 46) {  // fclass：op = 42 + fmt
        if (withAsm) std::snprintf(d.mn, sizeof(d.mn), "fclass.%s", fpName(d.op - 42));
        d.nops = 2;
        d.ops[0] = reg(d.rd); d.ops[1] = reg(d.rs1);
        return true;
      }
      if (d.op >= 48) {  // 整数 -> 浮点：op = 48 + fmt*4 + kind
        const int q = d.op - 48, f = q / 4, kind = q % 4;
        if (withAsm)
          std::snprintf(d.mn, sizeof(d.mn), "fcvt.%s.%s", fpName(f), kIntKind[kind]);
        d.nops = 2;
        d.ops[0] = reg(d.rd); d.ops[1] = reg(d.rs1);
        return true;
      }
      return false;
    }
    default:
      return false;
    }
  }
  case 2: {  // ALU/CSEL：payload = rd6, rs1 6, subop1, 15 位
    const uint32_t sub = (w >> 19) & 1;
    d.sub = static_cast<uint8_t>(sub);
    if (sub == 0) {  // I-ALU：funct4[18:15] + imm11[14:4]
      d.op = static_cast<uint8_t>((w >> 15) & 0xf);
      d.imm = sext((w >> 4) & 0x7ff, 11);
      if (!kIalu[d.op]) return false;
      if (withAsm) setMn(d, kIalu[d.op]);
      d.nops = 3;
      d.ops[0] = reg(d.rd); d.ops[1] = reg(d.rs1); d.ops[2] = imm(d.imm);
      return true;
    }
    d.op = static_cast<uint8_t>((w >> 17) & 0x3);  // CSEL：funct2[18:17]
    if (d.op == 0) {  // csel：rs2 6[16:11] + cr4[10:7]
      d.rs2 = static_cast<uint8_t>((w >> 11) & 0x3f);
      d.cond = static_cast<uint8_t>((w >> 7) & 0xf);
      if (withAsm) setMn(d, "csel");
      d.nops = 4;
      d.ops[0] = reg(d.rd); d.ops[1] = reg(d.rs1); d.ops[2] = reg(d.rs2);
      d.ops[3] = cond(d.cond);
      return true;
    }
    if (d.op == 1) {  // cmov：cr4[10:7]
      d.cond = static_cast<uint8_t>((w >> 7) & 0xf);
      if (withAsm) setMn(d, "cmov");
      d.nops = 3;
      d.ops[0] = reg(d.rd); d.ops[1] = reg(d.rs1); d.ops[2] = cond(d.cond);
      return true;
    }
    if (d.op == 2) {  // cseli：imm7[16:10] + cr4[9:6]
      d.imm = sext((w >> 10) & 0x7f, 7);
      d.cond = static_cast<uint8_t>((w >> 6) & 0xf);
      if (withAsm) setMn(d, "cseli");
      d.nops = 4;
      d.ops[0] = reg(d.rd); d.ops[1] = reg(d.rs1); d.ops[2] = imm(d.imm);
      d.ops[3] = cond(d.cond);
      return true;
    }
    return false;
  }
  case 3: {  // LOAD/STORE：rd6, rs1 6, funct4[19:16], imm12[15:4]（按宽度缩放）
    d.op = static_cast<uint8_t>((w >> 16) & 0xf);
    const int64_t raw = sext((w >> 4) & 0xfff, 12);
    int64_t scale;
    if (d.op < 8) scale = (d.op == 0 || d.op == 1) ? 1 : (d.op == 2 || d.op == 3) ? 2
                     : (d.op == 4 || d.op == 5) ? 4 : 8;
    else if (d.op < 13) scale = (d.op == 8) ? 1 : (d.op == 9) ? 2 : (d.op == 10) ? 4 : 8;
    else return false;
    d.imm = raw * scale;
    if (withAsm)
      setMn(d, d.op < 8 ? kLoadNames[d.op] : kStoreNames[d.op - 8]);
    // 汇编顺序：数据寄存器 rd, 偏移, 基址 rs1
    d.nops = 3;
    d.ops[0] = reg(d.rd); d.ops[1] = imm(d.imm); d.ops[2] = reg(d.rs1);
    return true;
  }
  case 4: {  // SYSTEM：rd6, subop1, 21 位
    const uint32_t sub = (w >> 25) & 1;
    d.sub = static_cast<uint8_t>(sub);
    if (sub == 0) {  // CSR：rs1 6[24:19] + funct3[18:16] + csr12[15:4]
      const uint32_t rv = (w >> 19) & 0x3f;
      d.op = static_cast<uint8_t>((w >> 16) & 0x7);
      d.imm = static_cast<int64_t>((w >> 4) & 0xfff);
      if (d.op > 5) return false;
      d.rs1 = static_cast<uint8_t>(rv);
      if (withAsm) setMn(d, kCsrNames[d.op]);
      d.nops = 3;
      d.ops[0] = reg(d.rd); d.ops[1] = imm(d.imm);
      d.ops[2] = (d.op & 1) ? imm(static_cast<int64_t>(rv & 0x1f)) : reg(rv);
      return true;
    }
    d.op = static_cast<uint8_t>((w >> 22) & 0x7);  // SYS/T-U：funct3[24:22] + imm18[21:4]
    d.imm = static_cast<int64_t>((w >> 4) & 0x3ffff);
    if (d.op == 0 || d.op == 1) {  // lu12i / auipc
      d.imm = sext(static_cast<uint64_t>(d.imm), 18);
      if (withAsm) setMn(d, d.op == 0 ? "lu12i" : "auipc");
      d.nops = 2;
      d.ops[0] = reg(d.rd); d.ops[1] = imm(d.imm);
      return true;
    }
    if (d.op == 2) {  // SYS：d.imm = 系统操作号（imm18）
      const uint32_t sys = static_cast<uint32_t>(d.imm);
      if (sys > 7) return false;
      if (withAsm) setMn(d, kSysNames[sys]);
      d.nops = (sys >= 6) ? 1 : 0;
      if (sys >= 6) d.ops[0] = reg(d.rd);
      return true;
    }
    return false;
  }
  case 5: {  // BRANCH：funct4[19:16] + off12[15:4]；bit0 操作数在 bits[31:26]
    d.op = static_cast<uint8_t>((w >> 16) & 0xf);
    d.imm = sext((w >> 4) & 0xfff, 12) * 4;
    d.rs2 = d.rs1;  // bits[25:20]：第二寄存器 / 位号
    if (d.op < 6) {
      if (withAsm) setMn(d, kBrCond[d.op]);
      d.nops = 3;
      d.ops[0] = reg(d.rd); d.ops[1] = reg(d.rs2); d.ops[2] = imm(d.imm);
      return true;
    }
    if (d.op < 12) {
      if (withAsm) setMn(d, kBrZero[d.op - 6]);
      d.nops = 2;
      d.ops[0] = reg(d.rd); d.ops[1] = imm(d.imm);
      return true;
    }
    if (d.op < 14) {
      if (withAsm) setMn(d, d.op == 12 ? "tbz" : "tbnz");
      d.nops = 3;
      d.ops[0] = reg(d.rd); d.ops[1] = imm(static_cast<int64_t>(d.rs2 & 0x3f));
      d.ops[2] = imm(d.imm);
      return true;
    }
    return false;
  }
  case 6: {  // JAL/JALR：rd6, subop1, 21 位
    const uint32_t sub = (w >> 25) & 1;
    d.sub = static_cast<uint8_t>(sub);
    if (sub == 0) {  // JAL：off21[24:4]×4
      d.imm = sext((w >> 4) & 0x1fffff, 21) * 4;
      if (withAsm) setMn(d, "jal");
      d.nops = 2;
      d.ops[0] = reg(d.rd); d.ops[1] = imm(d.imm);
      return true;
    }
    d.rs1 = static_cast<uint8_t>((w >> 19) & 0x3f);  // JALR：rs1 6[24:19] + imm15[18:4]
    d.imm = sext((w >> 4) & 0x7fff, 15);
    if (withAsm) setMn(d, "jalr");
    d.nops = 3;
    d.ops[0] = reg(d.rd); d.ops[1] = reg(d.rs1); d.ops[2] = imm(d.imm);
    return true;
  }
  default:
    return false;  // class 7 预留
  }
}

//===----------------------------------------------------------------------===//
// 执行
//===----------------------------------------------------------------------===//

//===----------------------------------------------------------------------===//
// 信号投递（用户态模拟）
//===----------------------------------------------------------------------===//

// 投递一个信号：按 ABI 在用户栈上构造信号帧，跳到 handler。
// 返回 true 表示已经跳到用户 handler（调用方应停止继续投递）。
static bool deliverSignal(Sim &s, int sig) {
  if (sig <= 0 || sig > 64) return false;
  const uint64_t handler = s.sigHandler[sig];
  const uint64_t flags = s.sigFlags[sig];
  if (handler == 1) return false;  // SIG_IGN
  if (handler == 0) {              // SIG_DFL
    // 默认忽略的：SIGCHLD/SIGCONT/SIGURG/SIGWINCH；其它终止进程（128+sig）。
    if (sig == 17 || sig == 18 || sig == 23 || sig == 28) return false;
    s.halt = true;
    s.exitCode = 128 + sig;
    return false;
  }

  // SA_ONSTACK + 已装 sigaltstack → 帧放备用栈顶。
  uint64_t base = s.r[18];
  if ((flags & 0x08000000u /* SA_ONSTACK */) && !(s.altFlags & 2 /* SS_DISABLE */) &&
      s.altSize) {
    const uint64_t asp = (s.altSp + s.altSize - kSigFrameSize) & ~uint64_t(0xF);
    if (asp >= s.altSp && asp + kSigFrameSize <= kMemSize) base = s.altSp + s.altSize;
  }
  const uint64_t sp = (base - kSigFrameSize) & ~uint64_t(0xF);
  if (sp + kSigFrameSize > kMemSize) {
    std::fprintf(stderr, "rmsim: signal %d: stack overflow building frame\n", sig);
    s.halt = true;
    s.exitCode = 139;
    return false;
  }
  char *f = reinterpret_cast<char *>(s.mem.data() + sp);
  std::memset(f, 0, kSigFrameSize);

  // ucontext_t：保存被中断时的全部 GPR + pc；gregs[18] = 压帧前的 sp。
  uint64_t *gregs = reinterpret_cast<uint64_t *>(f + kUcMcontextOff);
  for (int i = 0; i < 64; i++) gregs[i] = s.r[i];
  std::memcpy(f + kUcMcontextOff + 512, &s.pc, 8);
  std::memcpy(f + kUcSigMaskOff, &s.threads[s.curThread].sigBlocked, 8);
  // uc_stack：备用栈信息（uc_stack@16：ss_sp@16, ss_flags@24, ss_size@32）。
  if (s.altSize) {
    std::memcpy(f + 16, &s.altSp, 8);
    const int32_t ssf = (base != s.r[18]) ? 1 : 0;  // SS_ONSTACK
    std::memcpy(f + 24, &ssf, 4);
    std::memcpy(f + 32, &s.altSize, 8);
  }

  // siginfo_t：kill/raise 用 SI_USER（si_pid/si_uid@16/20）；硬件异常写
  // si_code + si_addr（si_addr 与 si_pid 同偏移 @16，8 字节）。
  const int32_t signo = sig, err = 0;
  std::memcpy(f + kUcSize + 0, &signo, 4);
  std::memcpy(f + kUcSize + 4, &err, 4);
  if (s.sigFaultCode) {
    const int32_t code = s.sigFaultCode;
    std::memcpy(f + kUcSize + 8, &code, 4);
    const uint64_t fa = s.sigFaultAddr;
    std::memcpy(f + kUcSize + 16, &fa, 8);
  } else {
    const int32_t code = 0, pid = 1, uid = 0;
    std::memcpy(f + kUcSize + 8, &code, 4);
    std::memcpy(f + kUcSize + 16, &pid, 4);
    std::memcpy(f + kUcSize + 20, &uid, 4);
  }

  // 进入 handler 的寄存器：a0 = signo；SA_SIGINFO 时 a1 = &siginfo,
  // a2 = &ucontext；ra = restorer（SA_RESTORER 时用 libc 传下来的 sa_restorer；
  // 没装 restorer 时退回 rmsim 的固定 trampoline）。
  s.r[16] = s.sigRestorer[sig] ? s.sigRestorer[sig] : kSigRestorer;
  s.r[18] = sp;
  s.r[21] = static_cast<uint64_t>(sig);
  if (flags & 0x4u /* SA_SIGINFO */) {
    s.r[22] = sp + kUcSize;
    s.r[23] = sp;
  } else {
    s.r[22] = 0;
    s.r[23] = 0;
  }
  // 屏蔽集：当前线程的阻塞集 ∪ sa_mask ∪ {sig}（SA_NODEFER 时不含 sig）。
  Sim::Thread &sth = s.threads[s.curThread];
  uint64_t m = sth.sigBlocked | s.sigSaMask[sig];
  if (!(flags & 0x40000000u /* SA_NODEFER */))
    m |= uint64_t(1) << (sig - 1);
  sth.sigBlocked = m;
  s.pc = handler;
  return true;
}

// 投递所有"未阻塞且未决"的信号（在 sigprocmask 解阻塞 / rt_sigreturn 之后调用）。
static void deliverPending(Sim &s) {
  for (;;) {
    if (s.halt) return;
    Sim::Thread &th = s.threads[s.curThread];
    const uint64_t pend = th.sigPending & ~th.sigBlocked;
    if (!pend) return;
    const int sig = __builtin_ctzll(pend) + 1;
    th.sigPending &= ~(uint64_t(1) << (sig - 1));
    if (deliverSignal(s, sig)) return;  // 已跳进 handler
  }
}

// 进程给自己发信号（kill/tkill/tgkill 共用；单进程单线程，pid/tid 忽略）。
// 把信号发给指定线程（tid<=0 或找不到 → 当前线程）。发往别的线程时先记为
// 该线程的 pendingSig，等它被调度时在它的上下文里投递。
static void raiseSignalTo(Sim &s, int tid, int sig) {
  if (sig <= 0 || sig > 64) {
    s.r[21] = static_cast<uint64_t>(-22);
    return;
  }
  s.r[21] = 0;
  int target = s.curThread;
  if (tid > 0) {
    for (size_t i = 0; i < s.threads.size(); i++)
      if (s.threads[i].alive && s.threads[i].tid == tid) {
        target = static_cast<int>(i);
        break;
      }
  }
  if (target == s.curThread) {
    Sim::Thread &ct = s.threads[s.curThread];
    const uint64_t bit = uint64_t(1) << (sig - 1);
    if (ct.sigBlocked & bit) {
      ct.sigPending |= bit;
      return;
    }
    if (deliverSignal(s, sig)) return;
    deliverPending(s);
    return;
  }
  Sim::Thread &tg = s.threads[target];
  tg.sigPending |= uint64_t(1) << (sig - 1);
  if (tg.blocked) {  // 正在 futex 等：唤醒它，调度到它时投递
    tg.blocked = false;
    tg.waitAddr = 0;
    tg.waitDeadline = 0;
  }
}

//===----------------------------------------------------------------------===//
// 线程：clone + 协作式调度（futex / sched_yield / 线程退出）
//===----------------------------------------------------------------------===//

static void saveCurrent(Sim &s) {
  Sim::Thread &t = s.threads[s.curThread];
  std::memcpy(t.r, s.r, sizeof t.r);
  t.pc = s.pc;
}

static void loadCurrent(Sim &s) {
  Sim::Thread &t = s.threads[s.curThread];
  std::memcpy(s.r, t.r, sizeof t.r);
  s.pc = t.pc;
}

// 选下一个可运行线程（round-robin）；找不到（全阻塞/已退出）返回 false。
static bool pickNext(Sim &s) {
  const int n = static_cast<int>(s.threads.size());
  for (int k = 1; k <= n; k++) {
    const int i = (s.curThread + k) % n;
    if (s.threads[i].alive && !s.threads[i].blocked) {
      s.curThread = i;
      return true;
    }
  }
  return false;
}

// 当前线程让出 CPU（sched_yield / 抢占点）。
static void yieldThread(Sim &s) {
  saveCurrent(s);
  if (pickNext(s)) loadCurrent(s);
}

// 唤醒最多 n 个阻塞在 addr 上的线程；返回唤醒数。
static int wakeFutex(Sim &s, uint64_t addr, int n) {
  int woken = 0;
  for (auto &t : s.threads) {
    if (woken >= n) break;
    if (t.alive && t.blocked && t.waitAddr == addr) {
      t.blocked = false;
      t.waitAddr = 0;
      t.waitDeadline = 0;
      woken++;
    }
  }
  return woken;
}

// 全阻塞（没有可运行线程）时：把所有带 futex 超时的阻塞线程里最早的那个
// 以 -ETIMEDOUT 唤醒——推进虚拟时钟到它的 deadline，切到它并让它的 futex
// 调用返回 -ETIMEDOUT（Linux 语义）。没有定时等待者时返回 false（调用方按
// 死锁/结束处理）。
static bool wakeNextTimeout(Sim &s) {
  int best = -1;
  uint64_t bestDl = ~uint64_t(0);
  for (size_t i = 0; i < s.threads.size(); i++) {
    const Sim::Thread &th = s.threads[i];
    if (th.alive && th.blocked && th.waitDeadline && th.waitDeadline < bestDl) {
      bestDl = th.waitDeadline;
      best = static_cast<int>(i);
    }
  }
  if (best < 0) return false;
  s.virtNs = bestDl;
  Sim::Thread &bt = s.threads[best];
  bt.blocked = false;
  bt.waitAddr = 0;
  bt.waitDeadline = 0;
  s.curThread = best;
  loadCurrent(s);
  s.r[21] = static_cast<uint64_t>(-110);  // -ETIMEDOUT
  return true;
}

// 创建一个线程（clone(220) / clone3(435) 共用）。父线程 r21 = 子 tid；
// 子线程 r21 = 0、pc = ecall 之后、sp = stack、tp = tls（CLONE_SETTLS），
// 继承父线程的信号掩码（POSIX）。
static void doCloneThread(Sim &s, uint64_t flags, uint64_t stack, uint64_t ptid,
                          uint64_t tls, uint64_t ctid) {
  if (!(flags & 0x100 /* CLONE_VM */)) {
    // 没有独立地址空间（不支持 fork 语义）
    s.r[21] = static_cast<uint64_t>(-38);  // -ENOSYS
    return;
  }
  Sim::Thread t;
  std::memcpy(t.r, s.r, sizeof t.r);
  t.r[18] = stack;  // 新栈（musl 已在栈顶留好 func/arg）
  if (flags & 0x80000 /* CLONE_SETTLS */) t.r[17] = tls;
  t.r[21] = 0;      // 子线程 clone 返回 0
  t.pc = s.pc;      // ecall 之后
  t.tid = s.nextTid++;
  t.alive = true;
  t.sigBlocked = s.threads[s.curThread].sigBlocked;
  if (flags & 0x200000 /* CLONE_CHILD_CLEARTID */) t.clearTid = ctid;
  if ((flags & 0x100000 /* CLONE_PARENT_SETTID */) && ptid &&
      ptid + 4 <= kMemSize) {
    const int32_t tid32 = t.tid;
    std::memcpy(s.mem.data() + ptid, &tid32, 4);
  }
  s.r[21] = static_cast<uint64_t>(t.tid);  // 父线程返回子 tid
  saveCurrent(s);                          // 保存父线程（含新 r21）
  s.threads.push_back(t);
}

// robust futex：线程退出时把仍持有的健壮锁标记 FUTEX_OWNER_DIED 并唤醒等待者
// （Linux 内核 do_exit -> exit_robust_list 的模拟）。musl 的 pthread_exit 会先在
// 用户态走一遍链表并把 head 置空，所以这里主要覆盖非 musl / 异常退出路径。
// 布局（内核 ABI；musl 的 struct robust_list 同构）：
//   head: { next@0, futex_offset@8, list_op_pending@16 }
//   node: { next@0 }；futex 地址 = node + futex_offset（有符号字节偏移）
static void robustCleanup(Sim &s, Sim::Thread &t) {
  const uint64_t head = t.robustHead;
  if (!head || head + 24 > kMemSize) return;
  uint64_t next = 0, pend = 0;
  int64_t off = 0;
  std::memcpy(&next, s.mem.data() + head + 0, 8);
  std::memcpy(&off, s.mem.data() + head + 8, 8);
  std::memcpy(&pend, s.mem.data() + head + 16, 8);
  auto die = [&](uint64_t node) {
    if (!node || node + 8 > kMemSize) return;
    const uint64_t futex = static_cast<uint64_t>(static_cast<int64_t>(node) + off);
    if (futex + 4 > kMemSize) return;
    int32_t v = 0;
    std::memcpy(&v, s.mem.data() + futex, 4);
    if ((static_cast<uint32_t>(v) & 0x3fffffffu) !=
        static_cast<uint32_t>(t.tid))
      return;
    const int32_t nv = static_cast<int32_t>(
        (static_cast<uint32_t>(v) & 0x80000000u) | 0x40000000u);
    std::memcpy(s.mem.data() + futex, &nv, 4);
    wakeFutex(s, futex, 1);
  };
  for (int it = 0; it < 2048; it++) {
    if (!next || next == head || next + 8 > kMemSize) break;
    uint64_t nxt = 0;
    std::memcpy(&nxt, s.mem.data() + next, 8);
    die(next);
    next = nxt;
  }
  die(pend);
}

// 执行期硬件异常 → 信号：有 handler 就投递，否则还原旧诊断并退出。
static bool handleUserFault(Sim &s, const SimFault &f, uint64_t faultPc) {
  if (s.syscallMode && f.sig >= 1 && f.sig <= 64 && s.sigHandler[f.sig] > 1) {
    s.pc = faultPc;  // 被中断的 pc = 引发异常的指令
    s.sigFaultAddr = (f.sig == 11) ? f.addr : faultPc;  // si_addr
    s.sigFaultCode = 1;                                 // SEGV_MAPERR / ILL_ILLOPC
    const bool delivered = deliverSignal(s, f.sig);
    s.sigFaultCode = 0;
    if (delivered) return true;
  }
  if (f.sig == 11) {
    std::fprintf(stderr, "rmsim: bad memory access addr=0x%llx size=%u\n",
                 (unsigned long long)f.addr, f.size);
    if (getenv("RM_DEBUG_REGS")) {
      std::fprintf(stderr, " pc=0x%llx steps=%llu", (unsigned long long)faultPc,
                   (unsigned long long)s.steps);
      for (int i = 0; i < 64; i++)
        std::fprintf(stderr, " r%d=0x%llx", i, (unsigned long long)s.r[i]);
      std::fprintf(stderr, "\n");
    }
    std::exit(3);
  }
  if (f.msg && std::strcmp(f.msg, "unknown encoding") == 0) {
    std::fprintf(stderr, "rmsim: unknown encoding 0x%08x at pc=0x%llx\n",
                 static_cast<unsigned>(f.addr), (unsigned long long)faultPc);
    std::exit(3);
  }
  std::fprintf(stderr, "rmsim: %s (pc=0x%llx)\n", f.msg ? f.msg : "fault",
               (unsigned long long)faultPc);
  std::exit(2);
}

static bool execute(Sim &s) {
  const uint64_t pc = s.pc;
  if (pc + 4 > kMemSize) fatal("pc out of range", pc);
  const uint32_t w = s.load32(pc);
  Insn d;
  if (!decodeInsn(w, d, false))
    throw SimFault{4, w, 0, "unknown encoding"};
  s.pc = pc + 4;
  ++s.steps;

  switch (d.cls) {
  case 0: {  // R3 整数
    const uint64_t a = s.r[d.rs1], b = s.r[d.rs2];
    const int64_t sa = static_cast<int64_t>(a), sb = static_cast<int64_t>(b);
    uint64_t v = 0;
    switch (d.sub) {
    case 0:
      switch (d.op) {
      case 0x00: v = a + b; break;
      case 0x01: v = a - b; break;
      case 0x02: v = a * b; break;
      case 0x03:
        if (b == 0) v = ~0ull;
        else if (sa == INT64_MIN && sb == -1) v = static_cast<uint64_t>(INT64_MIN);
        else v = static_cast<uint64_t>(sa / sb);
        break;
      case 0x04:
        if (b == 0) v = a;
        else if (sa == INT64_MIN && sb == -1) v = 0;
        else v = static_cast<uint64_t>(sa % sb);
        break;
      case 0x05: v = (sa < sb) ? a : b; break;
      case 0x06: v = (sa > sb) ? a : b; break;
      case 0x07: v = a << (b & 63); break;
      case 0x08: v = a >> (b & 63); break;
      case 0x09: v = static_cast<uint64_t>(sa >> (b & 63)); break;
      case 0x0a: v = a & b; break;
      case 0x0b: v = a | b; break;
      case 0x0c: v = a ^ b; break;
      case 0x0d: v = ~(a | b); break;
      case 0x0e: v = (sa < sb) ? 1 : 0; break;
      case 0x0f: v = (a < b) ? 1 : 0; break;
      // RV64-W 扩展（group0 op 0x10-0x19）
      case 0x10: v = static_cast<uint64_t>(sext(a + b, 32)); break;
      case 0x11: v = static_cast<uint64_t>(sext(a - b, 32)); break;
      case 0x12: v = static_cast<uint64_t>(sext(static_cast<uint32_t>(a) << (b & 31), 32)); break;
      case 0x13: v = static_cast<uint64_t>(sext(static_cast<uint32_t>(a) >> (b & 31), 32)); break;
      case 0x14: v = static_cast<uint64_t>(sext(static_cast<uint32_t>(static_cast<int32_t>(a) >> (b & 31)), 32)); break;
      case 0x15: v = static_cast<uint64_t>(sext(a * b, 32)); break;
      case 0x16: {
        const int32_t x = static_cast<int32_t>(a), y = static_cast<int32_t>(b);
        if (y == 0) v = ~0ull;
        else if (x == INT32_MIN && y == -1) v = static_cast<uint64_t>(static_cast<int64_t>(INT32_MIN));
        else v = static_cast<uint64_t>(static_cast<int64_t>(x / y));
        break;
      }
      case 0x17: {
        const uint32_t x = static_cast<uint32_t>(a), y = static_cast<uint32_t>(b);
        v = static_cast<uint64_t>(sext((y == 0) ? 0xffffffffu : x / y, 32));
        break;
      }
      case 0x18: {
        const int32_t x = static_cast<int32_t>(a), y = static_cast<int32_t>(b);
        int32_t r = 0;
        if (y == 0) r = x;
        else if (x == INT32_MIN && y == -1) r = 0;
        else r = x % y;
        v = static_cast<uint64_t>(static_cast<int64_t>(r));
        break;
      }
      case 0x19: {
        const uint32_t x = static_cast<uint32_t>(a), y = static_cast<uint32_t>(b);
        v = static_cast<uint64_t>(sext((y == 0) ? x : x % y, 32));
        break;
      }
      // mulh 家族 + minu/maxu
      case 0x1a: v = static_cast<uint64_t>((static_cast<__int128>(sa) * sb) >> 64); break;
      case 0x1b: v = static_cast<uint64_t>((static_cast<__int128>(sa) * static_cast<__int128>(b)) >> 64); break;
      case 0x1c: v = static_cast<uint64_t>((static_cast<unsigned __int128>(a) * b) >> 64); break;
      case 0x1d: v = (a < b) ? a : b; break;
      case 0x1e: v = (a > b) ? a : b; break;
      default: fatal("R3 int ALU op", pc);
      }
      s.r[d.rd] = v;
      break;
    case 1:
      switch (d.op) {
      case 0x00: v = (a == 0) ? 64 : static_cast<uint64_t>(__builtin_clzll(a)); break;
      case 0x01: v = (a == 0) ? 64 : static_cast<uint64_t>(__builtin_ctzll(a)); break;
      case 0x02: v = static_cast<uint64_t>(__builtin_popcountll(a)); break;
      case 0x03: v = __builtin_bswap64(a); break;
      case 0x04: v = ((a & 0xffff) << 48) | (((a >> 16) & 0xffff) << 32) |
                     (((a >> 32) & 0xffff) << 16) | ((a >> 48) & 0xffff); break;
      case 0x05: { const uint64_t sh = b & 63; v = (sh == 0) ? a : (a << sh) | (a >> (64 - sh)); break; }
      case 0x06: { const uint64_t sh = b & 63; v = (sh == 0) ? a : (a >> sh) | (a << (64 - sh)); break; }
      case 0x07: v = a & ~b; break;
      case 0x08: v = a | ~b; break;
      case 0x09: v = ~(a ^ b); break;
      case 0x0a: v = static_cast<uint64_t>(sext(a & 0xff, 8)); break;
      case 0x0b: v = static_cast<uint64_t>(sext(a & 0xffff, 16)); break;
      case 0x0c: v = a & 0xff; break;
      case 0x0d: v = a & 0xffff; break;
      case 0x0e: {
        uint64_t x = a, r = 0;
        for (int i = 0; i < 8; i++) { r |= ((x & 0xff) ? 0xffull : 0) << (8 * i); x >>= 8; }
        v = r;
        break;
      }
      case 0x0f: v = ((a & 0xffff) << 16) | (b & 0xffff); break;         // pack
      case 0x10: v = ((a & 0xff) << 8) | (b & 0xff); break;              // packh
      case 0x11: v = a & ~(1ull << (b & 63)); break;                     // bclr
      case 0x12: v = a & ~(1ull << (d.rs2 & 63)); break;                 // bclri
      case 0x13: v = a ^ (1ull << (b & 63)); break;                      // binv
      case 0x14: v = a ^ (1ull << (d.rs2 & 63)); break;                  // binvi
      case 0x15: v = a | (1ull << (b & 63)); break;                      // bset
      case 0x16: v = a | (1ull << (d.rs2 & 63)); break;                  // bseti
      case 0x17: v = (a >> (b & 63)) & 1; break;                         // bext
      case 0x18: v = (a >> (d.rs2 & 63)) & 1; break;                     // bexti
      default: fatal("R3 bit op", pc);
      }
      s.r[d.rd] = v;
      break;
    case 2:
      switch (d.op) {
      case 0: s.r[d.rd] = a; break;
      case 1: s.r[d.rd] = static_cast<uint64_t>(-sa); break;
      case 2: s.r[d.rd] = ~a; break;
      case 3: s.r[d.rd] = (sa < 0) ? 1 : 0; break;
      case 4: s.r[d.rd] = (sa > 0) ? 1 : 0; break;
      case 5: s.r[d.rd] = (a == 0) ? 1 : 0; break;
      case 6: s.r[d.rd] = (a != 0) ? 1 : 0; break;
      case 7: s.r[d.rd] = (b == 0) ? ~0ull : a / b; break;   // divu
      case 8: s.r[d.rd] = (b == 0) ? a : a % b; break;       // remu
      default: fatal("R3 unary op", pc);
      }
      break;
    case 3: {  // 索引访存
      const uint64_t addr = a + b;
      switch (d.op) {
      case 0: s.r[d.rd] = static_cast<uint64_t>(sext(s.load8(addr), 8)); break;
      case 1: s.r[d.rd] = s.load8(addr); break;
      case 2: s.r[d.rd] = static_cast<uint64_t>(sext(s.load16(addr), 16)); break;
      case 3: s.r[d.rd] = s.load16(addr); break;
      case 4: s.r[d.rd] = static_cast<uint64_t>(sext(s.load32(addr), 32)); break;
      case 5: s.r[d.rd] = s.load32(addr); break;
      case 6: s.r[d.rd] = s.load64(addr); break;
      case 7: s.store8(addr, static_cast<uint8_t>(s.r[d.rd])); break;
      case 8: s.store16(addr, static_cast<uint16_t>(s.r[d.rd])); break;
      case 9: s.store32(addr, static_cast<uint32_t>(s.r[d.rd])); break;
      case 10: s.store64(addr, s.r[d.rd]); break;
      default: fatal("R3 index mem op", pc);
      }
      break;
    }
    case 4: {  // AMO / CAS
      if (d.op < 18) {
        const bool isW = (d.op & 1) != 0;
        const int base = d.op >> 1;
        const uint64_t addr = a;  // rs1 = 地址
        uint64_t old, data, nv;
        if (isW) {
          const uint32_t old32 = s.load32(addr);
          const uint32_t data32 = static_cast<uint32_t>(b);
          const int32_t sold = static_cast<int32_t>(old32), sdata = static_cast<int32_t>(data32);
          uint32_t n32 = 0;
          switch (base) {
          case 0: n32 = old32 + data32; break;
          case 1: n32 = data32; break;
          case 2: n32 = old32 & data32; break;
          case 3: n32 = old32 | data32; break;
          case 4: n32 = old32 ^ data32; break;
          case 5: n32 = (sold < sdata) ? old32 : data32; break;
          case 6: n32 = (sold > sdata) ? old32 : data32; break;
          case 7: n32 = (old32 < data32) ? old32 : data32; break;
          case 8: n32 = (old32 > data32) ? old32 : data32; break;
          default: fatal("AMO op", pc);
          }
          s.store32(addr, n32);
          s.r[d.rd] = static_cast<uint64_t>(static_cast<int64_t>(sold));
        } else {
          old = s.load64(addr);
          data = b;
          const int64_t sold = static_cast<int64_t>(old), sdata = static_cast<int64_t>(data);
          switch (base) {
          case 0: nv = old + data; break;
          case 1: nv = data; break;
          case 2: nv = old & data; break;
          case 3: nv = old | data; break;
          case 4: nv = old ^ data; break;
          case 5: nv = (sold < sdata) ? old : data; break;
          case 6: nv = (sold > sdata) ? old : data; break;
          case 7: nv = (old < data) ? old : data; break;
          case 8: nv = (old > data) ? old : data; break;
          default: fatal("AMO op", pc);
          }
          s.store64(addr, nv);
          s.r[d.rd] = old;
        }
      } else {  // cas.d / cas.w：rd = 期望值兼结果，rs2 = 新值，rs1 = 地址
        const bool isW = (d.op == 0x13);
        const uint64_t addr = a;
        if (isW) {
          const uint32_t old32 = s.load32(addr);
          const uint32_t exp32 = static_cast<uint32_t>(s.r[d.rd]);
          if (old32 == exp32) s.store32(addr, static_cast<uint32_t>(b));
          s.r[d.rd] = static_cast<uint64_t>(static_cast<int64_t>(static_cast<int32_t>(old32)));
        } else {
          const uint64_t old = s.load64(addr);
          const uint64_t exp = s.r[d.rd];
          if (old == exp) s.store64(addr, b);
          s.r[d.rd] = old;
        }
      }
      break;
    }
    default:
      fatal("R3 group", pc);
    }
    break;
  }
  case 1: {  // R3 FP
    const int fmt = d.fmt;
    switch (d.sub) {
    case 0: {
      if (d.op >= 0x10 && d.op <= 0x12) {  // fsgnj / fsgnjn / fsgnjx
        const int nb = fpBits(fmt);
        const uint64_t mask = fpMask(fmt);
        const int sp = nb - 1;
        const uint64_t ra = s.r[d.rs1] & mask, rb = s.r[d.rs2] & mask;
        const uint64_t sgnA = (ra >> sp) & 1, sgnB = (rb >> sp) & 1;
        const uint64_t sgn = (d.op == 0x10) ? sgnA
                           : (d.op == 0x11) ? (sgnA ^ 1) : (sgnA ^ sgnB);
        s.r[d.rd] = (rb & (mask ^ (1ull << sp))) | (sgn << sp);
        break;
      }
      const double a = getFp(s.r, d.rs1, fmt);
      const double b = getFp(s.r, d.rs2, fmt);
      double v = 0;
      switch (d.op) {
      case 0: v = a + b; break;
      case 1: v = a - b; break;
      case 2: v = a * b; break;
      case 3: v = a / b; break;
      case 5: v = (std::isnan(a) || std::isnan(b)) ? NAN : std::fmin(a, b); break;
      case 6: v = (std::isnan(a) || std::isnan(b)) ? NAN : std::fmax(a, b); break;
      case 0x13: v = std::sqrt(a); break;
      default: fatal("FP arith op", pc);
      }
      setFp(s.r, d.rd, fmt, v);
      break;
    }
    case 1: {  // FMA：rd = rd (+|-) rs1*rs2（两地址累加形式）
      const double acc0 = getFp(s.r, d.rd, fmt);
      const double x = getFp(s.r, d.rs1, fmt);
      const double y = getFp(s.r, d.rs2, fmt);
      double acc;
      switch (d.op) {
      case 0: acc = acc0 + x * y; break;   // fma
      case 1: acc = acc0 - x * y; break;   // fms
      case 2: acc = -(acc0 + x * y); break;  // fnma
      case 3: acc = -(acc0 - x * y); break;  // fnms
      default: fatal("FMA op", pc);
      }
      setFp(s.r, d.rd, fmt, acc);
      break;
    }
    case 2:
      if (d.op < 3) {  // 比较，结果写通用寄存器 0/1
        const double a = getFp(s.r, d.rs1, fmt);
        const double b = getFp(s.r, d.rs2, fmt);
        uint64_t res = 0;
        switch (d.op) {
        case 0: res = (a == b) ? 1 : 0; break;
        case 1: res = (a < b) ? 1 : 0; break;
        case 2: res = (a <= b) ? 1 : 0; break;
        }
        s.r[d.rd] = res;
        break;
      }
      if (d.op >= 8 && d.op < 24) {  // 浮点 -> 整数
        const int q = d.op - 8, f = q / 4, kind = q % 4;
        const double x = getFp(s.r, d.rs1, f);
        const double k2p31 = 2147483648.0, k2p32 = 4294967296.0;
        const double k2p63 = 9223372036854775808.0, k2p64 = 18446744073709551616.0;
        uint64_t res = 0;
        switch (kind) {
        case 0:  // w：符号扩展 32 位
          if (std::isnan(x)) res = 0x7fffffffull;
          else if (x <= -k2p31) res = static_cast<uint64_t>(static_cast<int64_t>(INT32_MIN));
          else if (x >= k2p31) res = 0x7fffffffull;
          else res = static_cast<uint64_t>(static_cast<int64_t>(static_cast<int32_t>(std::trunc(x))));
          break;
        case 1: {  // wu：32 位结果，按 32 位符号扩展到 64 位（手册 §2.4）
          uint32_t r32;
          if (std::isnan(x)) r32 = 0xffffffffu;
          else if (x <= 0.0) r32 = 0;
          else if (x >= k2p32) r32 = 0xffffffffu;
          else r32 = static_cast<uint32_t>(std::trunc(x));
          res = static_cast<uint64_t>(sext(r32, 32));
          break;
        }
        case 2:  // l
          if (std::isnan(x)) res = static_cast<uint64_t>(INT64_MAX);
          else if (x <= -k2p63) res = static_cast<uint64_t>(INT64_MIN);
          else if (x >= k2p63) res = static_cast<uint64_t>(INT64_MAX);
          else res = static_cast<uint64_t>(static_cast<int64_t>(std::trunc(x)));
          break;
        default:  // lu
          if (std::isnan(x)) res = ~0ull;
          else if (x <= 0.0) res = 0;
          else if (x >= k2p64) res = ~0ull;
          else res = static_cast<uint64_t>(std::trunc(x));
          break;
        }
        s.r[d.rd] = res;
        break;
      }
      fatal("FP compare/convert op", pc);
      break;
    case 3: {
      if (d.op < 42) {  // fp <-> fp 转换：op = 6*src + dst'
        const int src = d.op / 6, dd = d.op % 6;
        const int dst = (dd < src) ? dd : dd + 1;
        const double v = getFp(s.r, d.rs1, src);
        setFp(s.r, d.rd, dst, v);
        break;
      }
      if (d.op < 46) {  // fclass
        const int f = d.op - 42;
        s.r[d.rd] = fpClassify(getFpRaw(s.r, d.rs1, f), f);
        break;
      }
      // 整数 -> 浮点：op = 48 + fmt*4 + kind
      const int q = d.op - 48, f = q / 4, kind = q % 4;
      const uint64_t raw = s.r[d.rs1];
      double x;
      switch (kind) {
      case 0: x = static_cast<double>(static_cast<int64_t>(static_cast<int32_t>(raw))); break;
      case 1: x = static_cast<double>(static_cast<uint64_t>(static_cast<uint32_t>(raw))); break;
      case 2: x = static_cast<double>(static_cast<int64_t>(raw)); break;
      default: x = static_cast<double>(raw); break;
      }
      setFp(s.r, d.rd, f, x);
      break;
    }
    default:
      fatal("FP group", pc);
    }
    break;
  }
  case 2: {  // ALU/CSEL
    const uint64_t a = s.r[d.rs1];
    if (d.sub == 0) {
      const int64_t imm = d.imm;
      uint64_t v = 0;
      switch (d.op) {
      case 0: v = a + static_cast<uint64_t>(imm); break;             // addi
      case 1: v = static_cast<uint64_t>(sext(a + static_cast<uint64_t>(imm), 32)); break;  // addiw
      case 7: v = a << (static_cast<uint64_t>(imm) & 63); break;     // slli
      case 8: v = a >> (static_cast<uint64_t>(imm) & 63); break;     // srli
      case 9: v = static_cast<uint64_t>(static_cast<int64_t>(a) >> (static_cast<uint64_t>(imm) & 63)); break;  // srai
      case 0xa: v = a & static_cast<uint64_t>(imm); break;           // andi
      case 0xb: v = a | static_cast<uint64_t>(imm); break;           // ori
      case 0xc: v = a ^ static_cast<uint64_t>(imm); break;           // xori
      case 0xe: v = (static_cast<int64_t>(a) < imm) ? 1 : 0; break;  // slti
      case 0xf: v = (a < static_cast<uint64_t>(imm)) ? 1 : 0; break; // sltiu
      default: fatal("I-ALU funct", pc);
      }
      s.r[d.rd] = v;
      break;
    }
    if (d.op == 0) {  // csel：cond ? rs1 : rs2
      const uint64_t r2 = s.r[d.rs2];
      s.r[d.rd] = ((s.r[d.cond] & 1) != 0) ? a : r2;
    } else if (d.op == 1) {  // cmov：cond ? rs1 : rd
      if ((s.r[d.cond] & 1) != 0) s.r[d.rd] = a;
    } else if (d.op == 2) {  // cseli：cond ? rs1 : imm7
      s.r[d.rd] = ((s.r[d.cond] & 1) != 0) ? a : static_cast<uint64_t>(d.imm);
    } else {
      fatal("CSEL funct", pc);
    }
    break;
  }
  case 3: {  // LOAD/STORE（立即数已按访问宽度缩放）
    const uint64_t addr = s.r[d.rs1] + static_cast<uint64_t>(d.imm);
    switch (d.op) {
    case 0: s.r[d.rd] = static_cast<uint64_t>(sext(s.load8(addr), 8)); break;
    case 1: s.r[d.rd] = s.load8(addr); break;
    case 2: s.r[d.rd] = static_cast<uint64_t>(sext(s.load16(addr), 16)); break;
    case 3: s.r[d.rd] = s.load16(addr); break;
    case 4: s.r[d.rd] = static_cast<uint64_t>(sext(s.load32(addr), 32)); break;
    case 5: s.r[d.rd] = s.load32(addr); break;
    case 6: s.r[d.rd] = s.load64(addr); break;
    case 7:  // ldp：rd 与 rd+1 成对
      s.r[d.rd] = s.load64(addr);
      s.r[(d.rd + 1) & 63] = s.load64(addr + 8);
      break;
    case 8: s.store8(addr, static_cast<uint8_t>(s.r[d.rd])); break;
    case 9: s.store16(addr, static_cast<uint16_t>(s.r[d.rd])); break;
    case 10: s.store32(addr, static_cast<uint32_t>(s.r[d.rd])); break;
    case 11: s.store64(addr, s.r[d.rd]); break;
    case 12:  // stp
      s.store64(addr, s.r[d.rd]);
      s.store64(addr + 8, s.r[(d.rd + 1) & 63]);
      break;
    default: fatal("LOAD/STORE funct", pc);
    }
    break;
  }
  case 4: {  // SYSTEM
    if (d.sub == 0) {  // CSR
      const uint32_t csrno = static_cast<uint32_t>(d.imm) & 0xfff;
      const uint64_t src = (d.op & 1) ? static_cast<uint64_t>(d.rs1 & 0x1f) : s.r[d.rs1];
      const uint64_t old = s.csr[csrno];
      uint64_t nv = old;
      switch (d.op >> 1) {
      case 0: nv = src; break;        // csrrw(i)
      case 1: nv = old | src; break;  // csrrs(i)
      default: nv = old & ~src; break;  // csrrc(i)
      }
      s.csr[csrno] = nv;
      s.r[d.rd] = old;
      break;
    }
    if (d.op == 0) {  // lu12i：rd = sext(imm18) << 12
      s.r[d.rd] = static_cast<uint64_t>(d.imm) << 12;
      break;
    }
    if (d.op == 1) {  // auipc：rd = pc + sext(imm18) << 11（与 11 位 addi 配对，地址只需两条）
      s.r[d.rd] = pc + (static_cast<uint64_t>(d.imm) << 11);
      break;
    }
    switch (static_cast<uint32_t>(d.imm)) {  // SYS（imm18 = 系统操作号）
    case 0:  // ecall
      if (s.syscallMode) {
        const uint64_t nr = s.r[28];
        if (getenv("RM_SYSCALL_TRACE"))
          std::fprintf(stderr, "[sc] nr=%llu a0=%llx a1=%llx a2=%llx a3=%llx\n",
                       (unsigned long long)nr, (unsigned long long)s.r[21],
                       (unsigned long long)s.r[22], (unsigned long long)s.r[23],
                       (unsigned long long)s.r[24]);
        if (nr == 64) {  // write(fd, buf, len)
          const uint64_t fd = s.r[21], buf = s.r[22], len = s.r[23];
          if (buf + len > kMemSize) { s.r[21] = static_cast<uint64_t>(-14); break; }
          if (fd == 1) std::fwrite(s.mem.data() + buf, 1, len, stdout);
          else if (fd == 2) std::fwrite(s.mem.data() + buf, 1, len, stderr);
          else {
            auto it = s.fdtab.find(static_cast<int>(fd));
            if (it == s.fdtab.end()) {
              s.r[21] = static_cast<uint64_t>(-9);  // -EBADF
              break;
            }
            std::fwrite(s.mem.data() + buf, 1, len, it->second);
          }
          s.r[21] = len;
        } else if (nr == 93) {  // exit(code)：结束当前线程（最后一个 = 进程退出）
          Sim::Thread &t = s.threads[s.curThread];
          robustCleanup(s, t);  // 健壮锁：置 FUTEX_OWNER_DIED + wake
          if (t.clearTid && t.clearTid + 4 <= kMemSize) {
            // CLONE_CHILD_CLEARTID：清 tid 并唤醒 futex 等待者（pthread_join）
            const int32_t zero = 0;
            std::memcpy(s.mem.data() + t.clearTid, &zero, 4);
            wakeFutex(s, t.clearTid, 0x7fffffff);
          }
          t.alive = false;
          t.blocked = false;
          bool any = false;
          for (const auto &th : s.threads)
            if (th.alive) { any = true; break; }
          if (!any) {
            s.halt = true;
            s.exitCode = static_cast<int>(s.r[21] & 0xff);
          } else if (pickNext(s)) {
            loadCurrent(s);
          } else if (!wakeNextTimeout(s)) {
            s.halt = true;  // 其它线程全被阻塞且无超时 → 视为结束
            s.exitCode = static_cast<int>(s.r[21] & 0xff);
          }
          // else: 已切到超时线程（其 futex 返回 -ETIMEDOUT）继续跑
        } else if (nr == 63) {  // read(fd, buf, len)
          const uint64_t fd = s.r[21], buf = s.r[22], len = s.r[23];
          auto it = fd == 0 ? s.fdtab.end() : s.fdtab.find(static_cast<int>(fd));
          if (fd != 0 && it == s.fdtab.end()) {
            s.r[21] = static_cast<uint64_t>(-9);  // -EBADF
          } else if (buf + len > kMemSize) {
            s.r[21] = static_cast<uint64_t>(-14);  // -EFAULT
          } else {
            FILE *fp = fd == 0 ? stdin : it->second;
            const size_t got = std::fread(s.mem.data() + buf, 1, len, fp);
            s.r[21] = got;
          }
        } else if (nr == 56) {  // openat(dirfd, path, flags, mode)
          const uint64_t path = s.r[22], flags = s.r[23];
          std::string p;
          for (int i = 0; i < 4096; i++) {
            if (path + i >= kMemSize) break;
            const char c = static_cast<char>(s.mem[path + i]);
            if (c == 0) break;
            p.push_back(c);
          }
          // 按 Linux open(2) 的 access/creat/trunc 位决定模式（不是只认 1/2）。
          // O_WRONLY=1、O_RDWR=2、O_CREAT=0x40、O_TRUNC=0x200。
          const int fl = static_cast<int>(flags);
          const bool write = (fl & 3) != 0;
          const bool create = (fl & 0x40) != 0;
          const bool trunc = (fl & 0x200) != 0;
          const char *mode = write ? ((create || trunc) ? "wb" : "r+b") : "rb";
          FILE *fp = std::fopen(p.c_str(), mode);
          if (!fp) {
            s.r[21] = static_cast<uint64_t>(-2);  // -ENOENT
          } else {
            const int fd = s.nextFd++;
            s.fdtab[fd] = fp;
            s.r[21] = static_cast<uint64_t>(fd);
          }
        } else if (nr == 57) {  // close(fd)
          const int fd = static_cast<int>(s.r[21]);
          if (fd >= 0 && fd <= 2) {  // 标准流：允许关闭，当作成功
            s.r[21] = 0;
            break;
          }
          auto it = s.fdtab.find(fd);
          if (it == s.fdtab.end()) {
            s.r[21] = static_cast<uint64_t>(-9);
          } else {
            std::fclose(it->second);
            s.fdtab.erase(it);
            s.r[21] = 0;
          }
        } else if (nr == 62) {  // lseek(fd, off, whence)
          const int fd = static_cast<int>(s.r[21]);
          const long off = static_cast<long>(s.r[22]);
          const int whence = static_cast<int>(s.r[23]);
          const int w = whence == 0 ? SEEK_SET : (whence == 1 ? SEEK_CUR : SEEK_END);
          auto it = s.fdtab.find(fd);
          if (it == s.fdtab.end()) {
            s.r[21] = static_cast<uint64_t>(-9);
          } else {
            std::fseek(it->second, off, w);
            s.r[21] = static_cast<uint64_t>(std::ftell(it->second));
          }
        } else if (nr == 214) {  // brk(addr)
          // brk 区不得越过 mmap 区起点，否则两套分配器会重叠。
          if (s.r[21] != 0 && s.r[21] < s.mmapTop) s.brk = s.r[21];
          s.r[21] = s.brk;
        } else if (nr == 94) {  // exit_group(code)：结束所有线程
          for (auto &th : s.threads)
            if (th.alive) robustCleanup(s, th);
          for (auto &th : s.threads) {
            th.alive = false;
            th.blocked = false;
          }
          s.halt = true;
          s.exitCode = static_cast<int>(s.r[21] & 0xff);
        } else if (nr == 220) {  // clone(flags, stack, ptid, tls, ctid)：线程创建
          doCloneThread(s, s.r[21], s.r[22], s.r[23], s.r[24], s.r[25]);
        } else if (nr == 435) {  // clone3(cl_args, size)：结构体版线程创建
          // struct clone_args（前 64 字节 = 8 个 u64）：
          //   flags@0 pidfd@8 child_tid@16 parent_tid@24 exit_signal@32
          //   stack@40 stack_size@48 tls@56 ...
          const uint64_t ap = s.r[21], sz = s.r[22];
          if (ap + 64 > kMemSize) {
            s.r[21] = static_cast<uint64_t>(-14);  // -EFAULT
          } else if (sz < 64 || sz > 4096) {
            s.r[21] = static_cast<uint64_t>(sz > 4096 ? -7 : -22);  // -E2BIG/-EINVAL
          } else {
            uint64_t f[8] = {};
            for (unsigned i = 0; i < 8; i++)
              std::memcpy(&f[i], s.mem.data() + ap + i * 8, 8);
            const uint64_t flags = f[0], ctid = f[2], ptid = f[3];
            const uint64_t stackBase = f[5], stackSize = f[6], tls = f[7];
            if (stackBase && (stackBase > kMemSize ||
                              stackSize > kMemSize - stackBase)) {
              s.r[21] = static_cast<uint64_t>(-14);
            } else if (!(flags & 0x100 /* CLONE_VM */)) {
              s.r[21] = static_cast<uint64_t>(-38);  // 不支持 fork 语义
            } else if (!stackBase) {
              s.r[21] = static_cast<uint64_t>(-22);  // CLONE_VM 需要新栈
            } else {
              // clone3 的栈是 (base, size)：子线程 sp = base + size（向下取 16 对齐）。
              uint64_t sp = (stackBase + stackSize) & ~uint64_t(0xf);
              doCloneThread(s, flags, sp, ptid, tls, ctid);
            }
          }
        } else if (nr == 222) {  // mmap(addr,len,prot,flags,fd,off)
          // 支持：匿名映射、文件映射（musl 的 map_library 用 mmap(fd) 加载 .so）、
          // MAP_FIXED（把各 PT_LOAD 段覆盖到预留区）。
          const uint64_t addr = s.r[21], len = s.r[22];
          const uint64_t flags = s.r[24], fd = s.r[25], off = s.r[26];
          const bool fixed = (flags & 0x10) != 0;  // MAP_FIXED
          const bool anon = (flags & 0x20) != 0;   // MAP_ANONYMOUS
          uint64_t a = (fixed && addr) ? (addr & ~uint64_t(0xfff))
                                       : ((s.mmapTop + 0xfff) & ~uint64_t(0xfff));
          if (len == 0) {
            s.r[21] = static_cast<uint64_t>(-22);  // -EINVAL
          } else if (len > kMemSize || a > kMemSize - len) {
            s.r[21] = static_cast<uint64_t>(-12);  // -ENOMEM
          } else {
            std::memset(s.mem.data() + a, 0, len);
            if (!anon) {
              // 文件映射：把 fd 在 off 处的 len 字节读进来；超出 EOF 的部分保持 0。
              auto it = s.fdtab.find(static_cast<int>(fd));
              if (it != s.fdtab.end()) {
                std::fseek(it->second, static_cast<long>(off), SEEK_SET);
                if (std::fread(s.mem.data() + a, 1, len, it->second) == 0) {
                  // 读失败/空文件：保留零填充即可
                }
              }
            }
            if (!fixed) s.mmapTop = a + len;
            s.r[21] = a;
          }
        } else if (nr == 67) {  // pread(fd, buf, len, off)
          const uint64_t fd = s.r[21], buf = s.r[22], len = s.r[23], off = s.r[24];
          auto it = s.fdtab.find(static_cast<int>(fd));
          if (it == s.fdtab.end() || buf + len > kMemSize) {
            s.r[21] = static_cast<uint64_t>(-9);
          } else {
            std::fseek(it->second, static_cast<long>(off), SEEK_SET);
            const size_t got = std::fread(s.mem.data() + buf, 1, len, it->second);
            s.r[21] = static_cast<uint64_t>(static_cast<int64_t>(got));
          }
        } else if (nr == 215) {  // munmap
          s.r[21] = 0;
        } else if (nr == 226) {  // mprotect
          s.r[21] = 0;
        } else if (nr == 172) {  // getpid
          s.r[21] = 1;
        } else if (nr == 96) {  // set_tid_address(ptr) -> tid
          Sim::Thread &t = s.threads[s.curThread];
          t.clearTid = s.r[21];
          s.r[21] = static_cast<uint64_t>(t.tid);
        } else if (nr == 98) {  // futex(uaddr, op, val, timeout, ...)
          const uint64_t uaddr = s.r[21], op = s.r[22], val = s.r[23];
          const int cmd = static_cast<int>(op) & 0x7f;  // 去掉 PRIVATE/CLOCK_REALTIME
          if (uaddr + 4 > kMemSize) {
            s.r[21] = static_cast<uint64_t>(-14);
          } else if (cmd == 0) {  // FUTEX_WAIT：值不等 → -EAGAIN；否则阻塞
            int32_t cur = 0;
            std::memcpy(&cur, s.mem.data() + uaddr, 4);
            if (cur != static_cast<int32_t>(val)) {
              s.r[21] = static_cast<uint64_t>(-11);  // -EAGAIN
            } else {
              // timeout = r24，相对时间 struct timespec*（虚拟时钟）；0 = 无限等。
              const uint64_t to = s.r[24];
              uint64_t deadline = 0;
              bool bad = false;
              if (to) {
                if (to + 16 > kMemSize) {
                  bad = true;
                } else {
                  int64_t sec = 0, nsec = 0;
                  std::memcpy(&sec, s.mem.data() + to, 8);
                  std::memcpy(&nsec, s.mem.data() + to + 8, 8);
                  if (sec < 0 || nsec < 0 || nsec >= 1000000000) {
                    bad = true;
                  } else {
                    deadline = s.virtNs +
                               static_cast<uint64_t>(sec) * 1000000000ull +
                               static_cast<uint64_t>(nsec);
                    if (!deadline) deadline = 1;  // 0 留作"无超时"
                  }
                }
              }
              if (bad) {
                s.r[21] = static_cast<uint64_t>(-14);  // -EFAULT
              } else {
                s.r[21] = 0;  // 被正常唤醒时返回 0；超时由 wakeNextTimeout 改 -ETIMEDOUT
                Sim::Thread &t = s.threads[s.curThread];
                t.blocked = true;
                t.waitAddr = uaddr;
                t.waitDeadline = deadline;
                saveCurrent(s);
                if (pickNext(s)) {
                  loadCurrent(s);
                } else if (wakeNextTimeout(s)) {
                  // 没有可运行线程：已推进虚拟时钟并切到最早的定时等待者，
                  // 它的 futex 返回 -ETIMEDOUT；当前线程保持阻塞。
                } else {
                  // 全阻塞且无人设超时：按旧行为不死等（不阻塞，返回 0，
                  // 调用方会重新检查条件）。
                  t.blocked = false;
                  t.waitAddr = 0;
                  t.waitDeadline = 0;
                }
              }
            }
          } else if (cmd == 1) {  // FUTEX_WAKE
            const int cnt = static_cast<int>(val);
            s.r[21] = static_cast<uint64_t>(
                wakeFutex(s, uaddr, cnt <= 0 ? 0x7fffffff : cnt));
          } else {
            s.r[21] = static_cast<uint64_t>(-38);  // -ENOSYS（REQUEUE 等不支持）
          }
        } else if (nr == 134) {  // rt_sigaction(sig, act, oldact, sigsetsize)
          // 内核 struct k_sigaction（arch/rm 定义了 SA_RESTORER，同 aarch64/
          // x86-64/powerpc/s390x 的布局）：
          //   handler@0, flags@8, restorer@16, mask@24（8 字节）；共 32 字节。
          const int sig = static_cast<int>(s.r[21]);
          const uint64_t act = s.r[22], oldact = s.r[23];
          const uint64_t setsize = s.r[24];
          if (sig < 1 || sig > 64 || setsize != 8) {
            s.r[21] = static_cast<uint64_t>(-22);  // -EINVAL
          } else if ((act && act + 32 > kMemSize) ||
                     (oldact && oldact + 32 > kMemSize)) {
            s.r[21] = static_cast<uint64_t>(-14);  // -EFAULT
          } else {
            if (oldact) {
              char *o = reinterpret_cast<char *>(s.mem.data() + oldact);
              std::memset(o, 0, 32);
              std::memcpy(o + 0, &s.sigHandler[sig], 8);
              std::memcpy(o + 8, &s.sigFlags[sig], 8);
              std::memcpy(o + 16, &s.sigRestorer[sig], 8);
              std::memcpy(o + 24, &s.sigSaMask[sig], 8);
            }
            if (act) {
              const char *a = reinterpret_cast<const char *>(s.mem.data() + act);
              std::memcpy(&s.sigHandler[sig], a + 0, 8);
              std::memcpy(&s.sigFlags[sig], a + 8, 8);
              std::memcpy(&s.sigRestorer[sig], a + 16, 8);
              std::memcpy(&s.sigSaMask[sig], a + 24, 8);
            }
            s.r[21] = 0;
          }
        } else if (nr == 135) {  // rt_sigprocmask(how, set, oldset, sigsetsize)
          const uint64_t how = s.r[21], set = s.r[22], oldset = s.r[23];
          const uint64_t setsize = s.r[24];
          if (setsize != 8 || (set && set + 8 > kMemSize) ||
              (oldset && oldset + 8 > kMemSize)) {
            s.r[21] = static_cast<uint64_t>(-22);
          } else {
            Sim::Thread &ct = s.threads[s.curThread];
            if (oldset) std::memcpy(s.mem.data() + oldset, &ct.sigBlocked, 8);
            bool badhow = false;
            if (set) {
              uint64_t m = 0;
              std::memcpy(&m, s.mem.data() + set, 8);
              if (how == 0) ct.sigBlocked |= m;        // SIG_BLOCK
              else if (how == 1) ct.sigBlocked &= ~m;   // SIG_UNBLOCK
              else if (how == 2) ct.sigBlocked = m;     // SIG_SETMASK
              else badhow = true;
            }
            if (badhow) s.r[21] = static_cast<uint64_t>(-22);
            else {
              s.r[21] = 0;
              deliverPending(s);  // 解阻塞后投递未决信号
            }
          }
        } else if (nr == 136) {  // rt_sigpending(set, sigsetsize)
          const uint64_t set = s.r[21], setsize = s.r[22];
          if (setsize != 8 || (set && set + 8 > kMemSize)) {
            s.r[21] = static_cast<uint64_t>(-22);
          } else {
            if (set)
              std::memcpy(s.mem.data() + set,
                          &s.threads[s.curThread].sigPending, 8);
            s.r[21] = 0;
          }
        } else if (nr == 129) {  // kill(pid, sig)（单进程：pid 忽略）
          raiseSignalTo(s, 0, static_cast<int>(s.r[22]));
        } else if (nr == 130) {  // tkill(tid, sig)
          raiseSignalTo(s, static_cast<int>(s.r[21]), static_cast<int>(s.r[22]));
        } else if (nr == 131) {  // tgkill(tgid, tid, sig)
          raiseSignalTo(s, static_cast<int>(s.r[22]), static_cast<int>(s.r[23]));
        } else if (nr == 132) {  // sigaltstack(ss, old_ss)
          const uint64_t ss = s.r[21], oss = s.r[22];
          if ((ss && ss + 24 > kMemSize) || (oss && oss + 24 > kMemSize)) {
            s.r[21] = static_cast<uint64_t>(-14);
          } else {
            if (oss) {
              char *o = reinterpret_cast<char *>(s.mem.data() + oss);
              std::memset(o, 0, 24);
              std::memcpy(o + 0, &s.altSp, 8);
              int32_t fl = s.altFlags;
              std::memcpy(o + 8, &fl, 4);
              std::memcpy(o + 16, &s.altSize, 8);
            }
            bool bad = false;
            if (ss) {
              const char *a = reinterpret_cast<const char *>(s.mem.data() + ss);
              uint64_t sp = 0, sz = 0;
              int32_t fl = 0;
              std::memcpy(&sp, a + 0, 8);
              std::memcpy(&fl, a + 8, 4);
              std::memcpy(&sz, a + 16, 8);
              if (fl & 2) {  // SS_DISABLE
                s.altSp = 0;
                s.altSize = 0;
                s.altFlags = 2;
              } else if (sz < 2048 || (fl & ~1)) {
                bad = true;  // 小于 MINSIGSTKSZ 或非法 flags
              } else {
                s.altSp = sp;
                s.altSize = sz;
                s.altFlags = 0;
              }
            }
            s.r[21] = bad ? static_cast<uint64_t>(-12) : 0;  // -ENOMEM
          }
        } else if (nr == 133) {  // rt_sigsuspend(set, sigsetsize)
          // 原子地把掩码换成 set，然后等待；单线程模拟器里"等待"只可能是
          // 已经 pending 的信号 → 投递后返回 -EINTR；否则也直接返回 -EINTR
          // （没有其它线程/定时器能再发信号，避免挂死）。
          const uint64_t set = s.r[21], setsize = s.r[22];
          if (setsize != 8 || (set && set + 8 > kMemSize)) {
            s.r[21] = static_cast<uint64_t>(-22);
          } else {
            uint64_t m = 0;
            if (set) std::memcpy(&m, s.mem.data() + set, 8);
            s.threads[s.curThread].sigBlocked = m;
            s.r[21] = static_cast<uint64_t>(-4);  // -EINTR
            deliverPending(s);
          }
        } else if (nr == 137) {  // rt_sigtimedwait(set, info, timeout, sigsetsize)
          const uint64_t set = s.r[21], info = s.r[22];
          const uint64_t setsize = s.r[24];
          if (setsize != 8 || (set && set + 8 > kMemSize) ||
              (info && info + 128 > kMemSize)) {
            s.r[21] = static_cast<uint64_t>(-22);
          } else {
            uint64_t m = 0;
            if (set) std::memcpy(&m, s.mem.data() + set, 8);
            Sim::Thread &ct = s.threads[s.curThread];
            const uint64_t hit = ct.sigPending & m;
            if (!hit) {
              s.r[21] = static_cast<uint64_t>(-11);  // -EAGAIN（无阻塞等待）
            } else {
              const int sig = __builtin_ctzll(hit) + 1;
              ct.sigPending &= ~(uint64_t(1) << (sig - 1));
              if (info) {
                char *b = reinterpret_cast<char *>(s.mem.data() + info);
                std::memset(b, 0, 128);
                const int32_t signo = sig, err = 0, code = 0, pid = 1, uid = 0;
                std::memcpy(b + 0, &signo, 4);
                std::memcpy(b + 4, &err, 4);
                std::memcpy(b + 8, &code, 4);
                std::memcpy(b + 16, &pid, 4);
                std::memcpy(b + 20, &uid, 4);
              }
              s.r[21] = static_cast<uint64_t>(sig);
            }
          }
        } else if (nr == 178) {  // gettid
          s.r[21] = static_cast<uint64_t>(s.threads[s.curThread].tid);
        } else if (nr == 99) {  // set_robust_list(head, len)（asm-generic）
          Sim::Thread &t = s.threads[s.curThread];
          if (s.r[22] != 24) {  // sizeof(struct robust_list_head) = 3*sizeof(long)
            s.r[21] = static_cast<uint64_t>(-22);  // -EINVAL
          } else {
            t.robustHead = s.r[21];
            t.robustLen = s.r[22];
            s.r[21] = 0;
          }
        } else if (nr == 100) {  // get_robust_list(pid, head_ptr, len_ptr)
          const uint64_t hp = s.r[22], lp = s.r[23];
          Sim::Thread &t = s.threads[s.curThread];
          if ((hp && hp + 8 > kMemSize) || (lp && lp + 8 > kMemSize)) {
            s.r[21] = static_cast<uint64_t>(-14);
          } else {
            if (hp) std::memcpy(s.mem.data() + hp, &t.robustHead, 8);
            if (lp) std::memcpy(s.mem.data() + lp, &t.robustLen, 8);
            s.r[21] = 0;
          }
        } else if (nr == 139) {  // rt_sigreturn：从 sp 指向的 ucontext 恢复
          const uint64_t sp = s.r[18];
          if (sp + kSigFrameSize > kMemSize) {
            s.r[21] = static_cast<uint64_t>(-14);
          } else {
            const char *f = reinterpret_cast<const char *>(s.mem.data() + sp);
            uint64_t m = 0;
            std::memcpy(&m, f + kUcSigMaskOff, 8);
            uint64_t saved[64];
            std::memcpy(saved, f + kUcMcontextOff, sizeof saved);
            std::memcpy(&s.r, saved, sizeof saved);
            uint64_t newpc = 0;
            std::memcpy(&newpc, f + kUcMcontextOff + 512, 8);
            s.pc = newpc;
            s.threads[s.curThread].sigBlocked = m;
            deliverPending(s);
          }
        } else if (nr == 80) {  // fstat(fd, statbuf)
          const uint64_t fd = s.r[21], buf = s.r[22];
          auto it = s.fdtab.find(static_cast<int>(fd));
          if (buf + 128 > kMemSize) {
            s.r[21] = static_cast<uint64_t>(-14);
          } else if (it == s.fdtab.end()) {
            // stdin/stdout/stderr 不在 fdtab 里：保持旧的"写零 + 成功"行为
            // （与 spike-rm 对齐；M6 的 fstat(0) 差分测试依赖这一点）。
            if (fd <= 2) {
              std::memset(s.mem.data() + buf, 0, 128);
              s.r[21] = 0;
            } else {
              s.r[21] = static_cast<uint64_t>(-9);
            }
          } else {
            struct stat hst;
            std::memset(&hst, 0, sizeof hst);
            if (fstat(fileno(it->second), &hst) != 0) {
              s.r[21] = static_cast<uint64_t>(-9);
            } else {
              // 按 musl arch/rm/bits/stat.h 的布局填写。
              // st_dev / st_ino 必须是**真实且互异**的：musl 的 dlopen 用
              // (dev, ino) 判断"这个文件是不是已经加载过的 DSO"；全零会让
              // 任何 .so 都匹配到第一个已加载的库（libc.so）→ dlsym 找不到。
              char *m = reinterpret_cast<char *>(s.mem.data() + buf);
              std::memset(m, 0, 128);
              const uint64_t dev = static_cast<uint64_t>(hst.st_dev);
              const uint64_t ino = static_cast<uint64_t>(hst.st_ino);
              const uint32_t mode = static_cast<uint32_t>(hst.st_mode);
              const uint32_t nlink = static_cast<uint32_t>(hst.st_nlink);
              const uint32_t uid = static_cast<uint32_t>(hst.st_uid);
              const uint32_t gid = static_cast<uint32_t>(hst.st_gid);
              const int64_t size = static_cast<int64_t>(hst.st_size);
              const uint32_t blksize = static_cast<uint32_t>(hst.st_blksize);
              const int64_t blocks = static_cast<int64_t>(hst.st_blocks);
              std::memcpy(m + 0, &dev, 8);
              std::memcpy(m + 8, &ino, 8);
              std::memcpy(m + 16, &mode, 4);
              std::memcpy(m + 20, &nlink, 4);
              std::memcpy(m + 24, &uid, 4);
              std::memcpy(m + 28, &gid, 4);
              std::memcpy(m + 48, &size, 8);
              std::memcpy(m + 56, &blksize, 4);
              std::memcpy(m + 64, &blocks, 8);
              s.r[21] = 0;
            }
          }
        } else if (nr == 79) {  // newfstatat(dirfd, path, statbuf, flags)
          const uint64_t path = s.r[22], buf = s.r[23];
          std::string pth;
          for (int i = 0; i < 4096; i++) {
            if (path + i >= kMemSize) break;
            const char c = static_cast<char>(s.mem[path + i]);
            if (c == 0) break;
            pth.push_back(c);
          }
          if (buf + 128 > kMemSize) {
            s.r[21] = static_cast<uint64_t>(-14);
          } else {
            struct stat hst;
            std::memset(&hst, 0, sizeof hst);
            if (stat(pth.c_str(), &hst) != 0) {
              s.r[21] = static_cast<uint64_t>(-2);
            } else {
              char *m = reinterpret_cast<char *>(s.mem.data() + buf);
              std::memset(m, 0, 128);
              const uint64_t dev = static_cast<uint64_t>(hst.st_dev);
              const uint64_t ino = static_cast<uint64_t>(hst.st_ino);
              const uint32_t mode = static_cast<uint32_t>(hst.st_mode);
              const uint32_t nlink = static_cast<uint32_t>(hst.st_nlink);
              const uint32_t uid = static_cast<uint32_t>(hst.st_uid);
              const uint32_t gid = static_cast<uint32_t>(hst.st_gid);
              const int64_t size = static_cast<int64_t>(hst.st_size);
              const uint32_t blksize = static_cast<uint32_t>(hst.st_blksize);
              const int64_t blocks = static_cast<int64_t>(hst.st_blocks);
              std::memcpy(m + 0, &dev, 8);
              std::memcpy(m + 8, &ino, 8);
              std::memcpy(m + 16, &mode, 4);
              std::memcpy(m + 20, &nlink, 4);
              std::memcpy(m + 24, &uid, 4);
              std::memcpy(m + 28, &gid, 4);
              std::memcpy(m + 48, &size, 8);
              std::memcpy(m + 56, &blksize, 4);
              std::memcpy(m + 64, &blocks, 8);
              s.r[21] = 0;
            }
          }
        } else if (nr == 291) {  // statx(dirfd,path,flags,buf)：写零
          const uint64_t buf = s.r[24];
          if (buf + 256 > kMemSize) {
            s.r[21] = static_cast<uint64_t>(-14);
          } else {
            std::memset(s.mem.data() + buf, 0, 256);
            s.r[21] = 0;
          }
        } else if (nr == 174 || nr == 175 || nr == 176 || nr == 177) {  // getuid/euid/gid/egid
          s.r[21] = 0;
        } else if (nr == 124) {  // sched_yield
          s.r[21] = 0;
          yieldThread(s);
        } else if (nr == 101) {  // nanosleep(req, rem)：musl 的 nanosleep 走这个号
          const uint64_t req = s.r[21];
          if (req && req + 16 <= kMemSize) {
            int64_t sec = 0, nsec = 0;
            std::memcpy(&sec, s.mem.data() + req, 8);
            std::memcpy(&nsec, s.mem.data() + req + 8, 8);
            if (sec >= 0 && nsec >= 0 && nsec < 1000000000) {
              s.virtNs += static_cast<uint64_t>(sec) * 1000000000ull +
                          static_cast<uint64_t>(nsec);
            }
          }
          s.r[21] = 0;
        } else if (nr == 115) {  // clock_nanosleep(clk, flags, req, rem)
          // 虚拟时钟：睡眠直接推进 virtNs（无真实计时器；顺序执行即可）。
          const uint64_t req = s.r[23];
          if (req && req + 16 <= kMemSize) {
            int64_t sec = 0, nsec = 0;
            std::memcpy(&sec, s.mem.data() + req, 8);
            std::memcpy(&nsec, s.mem.data() + req + 8, 8);
            if (sec >= 0 && nsec >= 0 && nsec < 1000000000) {
              const uint64_t d = static_cast<uint64_t>(sec) * 1000000000ull +
                                 static_cast<uint64_t>(nsec);
              if (s.r[22] & 1 /* TIMER_ABSTIME */) {
                if (d > s.virtNs) s.virtNs = d;
              } else {
                s.virtNs += d;
              }
            }
          }
          s.r[21] = 0;
        } else if (nr == 216) {  // mremap：不支持，返回 -ENOSYS 让 musl 走回退路径
          s.r[21] = static_cast<uint64_t>(-38);
        } else if (nr == 113) {  // clock_gettime(clk, ts)
          const uint64_t ts = s.r[22];
          if (ts + 16 > kMemSize) {
            s.r[21] = static_cast<uint64_t>(-14);
          } else {
            const int64_t sec = static_cast<int64_t>(s.virtNs / 1000000000ull);
            const int64_t nsec = static_cast<int64_t>(s.virtNs % 1000000000ull);
            std::memcpy(s.mem.data() + ts, &sec, 8);
            std::memcpy(s.mem.data() + ts + 8, &nsec, 8);
            s.r[21] = 0;
          }
        } else if (nr == 169) {  // gettimeofday(tv, tz)
          const uint64_t tv = s.r[21];
          if (tv + 16 > kMemSize) {
            s.r[21] = static_cast<uint64_t>(-14);
          } else {
            const int64_t sec = static_cast<int64_t>(s.virtNs / 1000000000ull);
            const int64_t usec = static_cast<int64_t>((s.virtNs % 1000000000ull) / 1000);
            std::memcpy(s.mem.data() + tv, &sec, 8);
            std::memcpy(s.mem.data() + tv + 8, &usec, 8);
            s.r[21] = 0;
          }
        } else if (nr == 278) {  // getrandom(buf,len,flags)：a0=buf, a1=len, a2=flags
          const uint64_t buf = s.r[21], len = s.r[22];
          if (buf + len > kMemSize) {
            s.r[21] = static_cast<uint64_t>(-14);
          } else {
            for (uint64_t i = 0; i < len; i++)
              s.mem[buf + i] = static_cast<uint8_t>(i * 37 + 11);
            s.r[21] = len;
          }
        } else if (nr == 66) {  // writev(fd, iov, cnt)
          const uint64_t fd = s.r[21], iov = s.r[22], cnt = s.r[23];
          uint64_t total = 0;
          bool bad = false;
          for (uint64_t i = 0; i < cnt && !bad; i++) {
            const uint64_t ent = iov + i * 16;
            if (ent + 16 > kMemSize) { bad = true; break; }
            uint64_t base = 0, len = 0;
            std::memcpy(&base, s.mem.data() + ent, 8);
            std::memcpy(&len, s.mem.data() + ent + 8, 8);
            if (base + len > kMemSize) { bad = true; break; }
            if (fd == 1) std::fwrite(s.mem.data() + base, 1, len, stdout);
            else if (fd == 2) std::fwrite(s.mem.data() + base, 1, len, stderr);
            else {
              auto it = s.fdtab.find(static_cast<int>(fd));
              if (it != s.fdtab.end()) std::fwrite(s.mem.data() + base, 1, len, it->second);
            }
            total += len;
          }
          s.r[21] = bad ? static_cast<uint64_t>(-14) : total;
        } else {
          s.r[21] = static_cast<uint64_t>(-38);  // -ENOSYS
        }
      } else {
        s.halt = true;
        s.exitCode = static_cast<int>(s.r[21] & 0xff);
      }
      break;
    case 1:  // ebreak
      if (s.csr[0x305] != 0) trap(s, pc, 3);
      else { s.halt = true; s.exitCode = static_cast<int>(s.r[21] & 0xff); }
      break;
    case 2: break;  // wfi（功能模拟：NOP）
    case 3: break;  // fence
    case 4: break;  // fence.i
    case 5: break;  // pause
    case 6: s.r[d.rd] = s.steps; break;  // rdcycle
    case 7: s.r[d.rd] = s.steps; break;  // rdtime
    default: fatal("SYS op", pc);
    }
    break;
  }
  case 5: {  // BRANCH
    const uint64_t a = s.r[d.rd];   // bits[31:26]
    const uint64_t b = s.r[d.rs2];  // bits[25:20]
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
    default: fatal("branch funct", pc);
    }
    ++s.dynBranches;
    ++s.dynCond;
    if (take) {
      ++s.dynTaken;
      s.pc = pc + static_cast<uint64_t>(d.imm);
    }
    break;
  }
  case 6: {  // JAL / JALR
    ++s.dynBranches;
    ++s.dynJumps;
    if (d.sub == 0) {
      const uint64_t target = pc + static_cast<uint64_t>(d.imm);
      if (d.rd != 0) s.r[d.rd] = pc + 4;
      s.pc = target;
    } else {
      const uint64_t target = s.r[d.rs1] + static_cast<uint64_t>(d.imm);
      if (d.rd != 0) s.r[d.rd] = pc + 4;
      s.pc = target;
    }
    break;
  }
  default:
    fatal("class 7 reserved", pc);
  }
  return !s.halt;
}

//===----------------------------------------------------------------------===//
// --check-encoding：用 CSV（mnemonic,class,encoding,assembly）逐行校验译码
//===----------------------------------------------------------------------===//

struct CheckTok {
  int kind;
  int64_t value;
};

static std::string trimStr(const std::string &s) {
  size_t b = 0, e = s.size();
  while (b < e && std::isspace(static_cast<unsigned char>(s[b]))) ++b;
  while (e > b && std::isspace(static_cast<unsigned char>(s[e - 1]))) --e;
  return s.substr(b, e - b);
}

static bool parseNumber(const std::string &s, int64_t &out) {
  if (s.empty()) return false;
  char *end = nullptr;
  const long long v = std::strtoll(s.c_str(), &end, 0);
  if (end == s.c_str() || *end != '\0') return false;
  out = static_cast<int64_t>(v);
  return true;
}

static bool parseRegName(const std::string &s, int &out) {
  if (s == "ra") { out = 16; return true; }
  if (s == "sp") { out = 18; return true; }
  if (s == "gp") { out = 19; return true; }
  if (s == "tp") { out = 20; return true; }
  if (s.size() >= 2 && (s[0] == 'r' || s[0] == 'f')) {
    for (size_t i = 1; i < s.size(); ++i)
      if (!std::isdigit(static_cast<unsigned char>(s[i]))) return false;
    const long v = std::strtol(s.c_str() + 1, nullptr, 10);
    if (v < 0 || v > 63) return false;
    out = static_cast<int>(v);
    return true;
  }
  return false;
}

static bool isCsrImmMnem(const std::string &m) {
  return m == "csrrwi" || m == "csrrsi" || m == "csrrci";
}

static bool isAmoMnem(const std::string &m) {
  return m.compare(0, 3, "amo") == 0 || m.compare(0, 4, "cas.") == 0;
}

static bool isMemMnem(const std::string &m) {
  static const char *const kNames[] = {"lb", "lbu", "lh", "lhu", "lw", "lwu", "ld", "ldp",
                                       "sb", "sh", "sw", "sd", "stp"};
  for (const char *n : kNames)
    if (m == n) return true;
  return false;
}

// 把 CSV 汇编串解析成（寄存器/立即数/条件）数值序列，用于与译码器结果比较。
// 归一化：rN；fN 视为 rN；内存操作数 imm(base) 拆成 立即数+基址；
// csrr*i 的第三操作数虽是 rN，但按 5 位立即数编码。
static bool parseAsmTokens(const std::string &mnem, const std::string &asmStr,
                           CheckTok *toks, int &ntok) {
  ntok = 0;
  const std::string s = trimStr(asmStr);
  size_t sp = 0;
  while (sp < s.size() && !std::isspace(static_cast<unsigned char>(s[sp]))) ++sp;
  if (s.substr(0, sp) != mnem) return false;
  const std::string rest = trimStr(s.substr(sp));
  if (!rest.empty()) {
    size_t start = 0;
    while (true) {
      const size_t comma = rest.find(',', start);
      const std::string part = trimStr(rest.substr(
          start, comma == std::string::npos ? std::string::npos : comma - start));
      if (ntok >= 4) return false;
      int rn = 0;
      if (parseRegName(part, rn)) {
        if (ntok == 2 && isCsrImmMnem(mnem)) toks[ntok++] = {OP_IMM, rn};
        else toks[ntok++] = {OP_REG, rn};
      } else if (part.size() >= 2 && part[0] == 'c') {
        bool digits = true;
        for (size_t i = 1; i < part.size(); ++i)
          if (!std::isdigit(static_cast<unsigned char>(part[i]))) { digits = false; break; }
        if (!digits) return false;
        toks[ntok++] = {OP_COND, std::strtoll(part.c_str() + 1, nullptr, 10)};
      } else if (isAmoMnem(mnem) && part.size() >= 3 && part.front() == '(' &&
                 part.back() == ')') {
        int br = 0;
        if (!parseRegName(trimStr(part.substr(1, part.size() - 2)), br)) return false;
        toks[ntok++] = {OP_REG, br};
      } else if (isMemMnem(mnem) && part.find('(') != std::string::npos) {
        const size_t lp = part.find('(');
        const size_t rp = part.rfind(')');
        if (rp == std::string::npos || rp < lp) return false;
        const std::string offs = trimStr(part.substr(0, lp));
        const std::string base = trimStr(part.substr(lp + 1, rp - lp - 1));
        int br = 0;
        if (!parseRegName(base, br)) return false;
        int64_t off = 0;
        if (!offs.empty() && !parseNumber(offs, off)) return false;
        toks[ntok++] = {OP_IMM, off};
        toks[ntok++] = {OP_REG, br};
      } else {
        int64_t v = 0;
        if (!parseNumber(part, v)) return false;
        toks[ntok++] = {OP_IMM, v};
      }
      if (comma == std::string::npos) break;
      start = comma + 1;
    }
  }
  // rdcycle/rdtime 的汇编可省略 rd（隐含 r0）
  if (ntok == 0 && (mnem == "rdcycle" || mnem == "rdtime")) toks[ntok++] = {OP_REG, 0};
  return true;
}

static std::string tokStr(int kind, int64_t v) {
  char buf[32];
  if (kind == OP_REG) std::snprintf(buf, sizeof(buf), "r%lld", (long long)v);
  else if (kind == OP_COND) std::snprintf(buf, sizeof(buf), "c%lld", (long long)v);
  else std::snprintf(buf, sizeof(buf), "%lld", (long long)v);
  return buf;
}

static std::string fmtCheckToks(const CheckTok *t, int n) {
  std::string s;
  for (int i = 0; i < n; ++i) { if (i) s += ", "; s += tokStr(t[i].kind, t[i].value); }
  s += "]";
  return s;
}

static std::string fmtInsnToks(const Insn &d, int n) {
  std::string s;
  for (int i = 0; i < n; ++i) {
    if (i) s += ", ";
    s += tokStr(d.ops[i].kind, d.ops[i].value);
  }
  s += "]";
  return s;
}

static int runCheckEncoding(const char *path) {
  FILE *fp = std::fopen(path, "r");
  if (!fp) {
    std::fprintf(stderr, "rmsim: cannot open %s\n", path);
    return 1;
  }
  char line[1024];
  int total = 0, pass = 0, clsHist[8] = {0};
  while (std::fgets(line, sizeof(line), fp)) {
    std::string ln(line);
    while (!ln.empty() && (ln.back() == '\n' || ln.back() == '\r')) ln.pop_back();
    if (ln.empty()) continue;
    const size_t c1 = ln.find(',');
    if (c1 == std::string::npos) continue;
    const std::string mn = ln.substr(0, c1);
    if (mn == "mnemonic") continue;  // 表头
    const size_t c2 = ln.find(',', c1 + 1);
    if (c2 == std::string::npos) continue;
    const size_t c3 = ln.find(',', c2 + 1);
    if (c3 == std::string::npos) continue;
    const int clsClaim = std::atoi(ln.c_str() + c1 + 1);
    const std::string enc = trimStr(ln.substr(c2 + 1, c3 - c2 - 1));
    std::string asmStr = trimStr(ln.substr(c3 + 1));
    if (asmStr.size() >= 2 && asmStr.front() == '"' && asmStr.back() == '"')
      asmStr = asmStr.substr(1, asmStr.size() - 2);
    ++total;
    const uint32_t w = static_cast<uint32_t>(std::strtoul(enc.c_str(), nullptr, 16));

    Insn d;
    const bool decOk = decodeInsn(w, d, true);
    CheckTok toks[4];
    int ntok = 0;
    const bool asmOk = parseAsmTokens(mn, asmStr, toks, ntok);

    std::string issues;
    const int cls = static_cast<int>((w >> 1) & 7);
    clsHist[cls & 7]++;
    if ((w & 1) != 0) issues += "bit0!=0; ";
    if (cls != clsClaim) {
      char b[64];
      std::snprintf(b, sizeof(b), "class %d != %d; ", cls, clsClaim);
      issues += b;
    }
    if (!decOk) {
      issues += "decode failed; ";
    } else {
      if (std::string(d.mn) != mn) issues += "mnemonic " + std::string(d.mn) + " != " + mn + "; ";
      if (asmOk) {
        bool same = (d.nops == ntok);
        if (same)
          for (int i = 0; i < ntok; ++i)
            if (d.ops[i].kind != toks[i].kind || d.ops[i].value != toks[i].value) {
              same = false;
              break;
            }
        if (!same)
          issues += "operands decoded=[" + fmtInsnToks(d, d.nops) +
                    " expected=[" + fmtCheckToks(toks, ntok) + "; ";
      }
    }
    if (issues.empty()) {
      ++pass;
      std::printf("PASS  %-12s %s  %s\n", mn.c_str(), enc.c_str(), asmStr.c_str());
    } else {
      std::printf("FAIL  %-12s %s  %s  :: %s\n", mn.c_str(), enc.c_str(),
                  asmStr.c_str(), issues.c_str());
    }
  }
  std::fclose(fp);
  std::printf("check-encoding: %d/%d pass\n", pass, total);
  if (total > 0 && pass == total) {
    std::printf("class histogram:");
    for (int c = 0; c < 8; ++c) std::printf(" %d:%d", c, clsHist[c]);
    std::printf("\n");
    return 0;
  }
  return 1;
}

//===----------------------------------------------------------------------===//
// 镜像装载 / main
//===----------------------------------------------------------------------===//

static bool loadImage(Sim &s, const char *path) {
  FILE *fp = std::fopen(path, "rb");
  if (!fp) return false;
  std::fseek(fp, 0, SEEK_END);
  const long n = std::ftell(fp);
  std::fseek(fp, 0, SEEK_SET);
  if (n < 0 || static_cast<size_t>(n) > kMemSize) { std::fclose(fp); return false; }
  if (std::fread(s.mem.data(), 1, static_cast<size_t>(n), fp) != static_cast<size_t>(n)) {
    std::fclose(fp);
    return false;
  }
  std::fclose(fp);
  return true;
}

// 写给 auxv 的 ELF 信息：musl 的 static_init_tls 靠 AT_PHDR/AT_PHNUM 找到
// PT_TLS 段来初始化 TLS；没有它们 __thread 变量读出来全是 0。
struct ElfAuxInfo {
  uint64_t phdr = 0;   // 程序头在内存中的地址（PT_PHDR 或第一个 PT_LOAD 里）
  uint32_t phent = 56;
  uint32_t phnum = 0;
  uint64_t entry = 0;  // 主程序入口（AT_ENTRY）
  uint64_t base = 0;   // 动态解释器加载基址（AT_BASE）
  std::string interp;  // PT_INTERP（动态链接器路径）
};

// ELF64（RM ELF，e_machine=EM_RM）装载：把 PT_LOAD 段复制到平面内存；
// 返回入口地址（失败返回 0xFFFFFFFFFFFFFFFF）。
static uint64_t loadElf(Sim &s, const char *path, ElfAuxInfo &aux,
                        uint64_t bias = 0) {
  FILE *fp = std::fopen(path, "rb");
  if (!fp) return ~0ull;
  std::fseek(fp, 0, SEEK_END);
  const long flen = std::ftell(fp);
  std::fseek(fp, 0, SEEK_SET);
  if (flen <= 0 || static_cast<size_t>(flen) > kMemSize * 8) {
    std::fclose(fp);
    return ~0ull;
  }
  std::vector<uint8_t> buf(static_cast<size_t>(flen));
  const bool ok = std::fread(buf.data(), 1, buf.size(), fp) == buf.size();
  std::fclose(fp);
  if (!ok || buf.size() < 64 || buf[0] != 0x7f || buf[1] != 'E' || buf[2] != 'L' ||
      buf[3] != 'F' || buf[4] != 2)
    return ~0ull;
  auto rd16 = [&](size_t off) -> uint16_t {
    uint16_t v; std::memcpy(&v, buf.data() + off, 2); return v;
  };
  auto rd32 = [&](size_t off) -> uint32_t {
    uint32_t v; std::memcpy(&v, buf.data() + off, 4); return v;
  };
  auto rd64 = [&](size_t off) -> uint64_t {
    uint64_t v; std::memcpy(&v, buf.data() + off, 8); return v;
  };
  // 只接受 RM 的 ELF（e_machine = EM_RM）。避免把别的架构的 ELF 当 RM 跑，
  // 得到"看起来跑通但结果无意义"的假象。
  const uint16_t machine = rd16(18);
  if (machine != 0xcd52) return ~0ull;  // 'RM'
  const uint64_t entry = rd64(24);
  const uint64_t phoff = rd64(32);
  const uint16_t phentsize = rd16(54);
  const uint16_t phnum = rd16(56);
  uint64_t phdrAddr = 0;
  for (unsigned i = 0; i < phnum; i++) {
    const size_t ph = static_cast<size_t>(phoff) + i * phentsize;
    if (ph + 56 > buf.size()) return ~0ull;
    const uint32_t type = rd32(ph);
    const uint64_t off = rd64(ph + 8), vaddr = rd64(ph + 16);
    const uint64_t filesz = rd64(ph + 32), memsz = rd64(ph + 40);
    if (type == 3 && aux.interp.empty()) {  // PT_INTERP：动态链接器路径
      if (off < buf.size() && filesz <= buf.size() - off && filesz < 256) {
        aux.interp.assign(reinterpret_cast<const char *>(buf.data() + off),
                          static_cast<size_t>(filesz));
        while (!aux.interp.empty() && aux.interp.back() == '\0')
          aux.interp.pop_back();
      }
      continue;
    }
    if (type == 6 && !phdrAddr) {  // PT_PHDR：程序头自己的映射地址
      phdrAddr = bias + vaddr;
      continue;
    }
    if (type != 1) continue;  // PT_LOAD
    // 程序头通常落在第一个 PT_LOAD 里（offset 0 的文件头 + 程序头）。
    if (!phdrAddr && phoff >= off && phoff < off + filesz)
      phdrAddr = bias + vaddr + (phoff - off);
    // 用减法做边界判断，避免 vaddr+memsz / off+filesz 的整数回绕。
    const uint64_t va = bias + vaddr;
    if (va > kMemSize || memsz > kMemSize - va) return ~0ull;
    if (off > buf.size() || filesz > buf.size() - off) return ~0ull;
    if (filesz) std::memcpy(s.mem.data() + va, buf.data() + off, filesz);
    if (memsz > filesz) std::memset(s.mem.data() + va + filesz, 0, memsz - filesz);
  }
  aux.phdr = phdrAddr;
  aux.phent = phentsize;
  aux.phnum = phnum;
  aux.entry = bias + entry;
  return bias + entry;
}

// 进程初始栈（与 Linux 类似）：sp -> [argc][argv0..argvN][NULL][envp NULL]
// argv[0] 固定为 "prog"。返回 sp。
static uint64_t buildStack(Sim &s, const std::vector<std::string> &args,
                          const ElfAuxInfo &aux) {
  std::vector<std::string> av;
  av.push_back("prog");
  for (const auto &a : args) av.push_back(a);
  uint64_t p = kMemSize - 0x100;  // 从内存顶部向下留出栈区
  std::vector<uint64_t> addrs;
  for (const auto &a : av) {
    const uint64_t need = a.size() + 1;
    p -= need;
    if (p < 0x1000) return 0;
    std::memcpy(s.mem.data() + p, a.c_str(), need);
    addrs.push_back(p);
  }
  // AT_RANDOM 的 16 字节（固定种子 → 模拟可重复；__stack_chk_guard 用）。
  p = (p - 16) & ~uint64_t(15);
  if (p < 0x1000) return 0;
  const uint64_t randomAddr = p;
  {
    uint64_t x = 0x9E3779B97F4A7C15ull ^ static_cast<uint64_t>(av.size() * 0x100000001B3ull);
    for (int i = 0; i < 2; i++) {
      x ^= x >> 12;
      x ^= x << 25;
      x ^= x >> 27;
      std::memcpy(s.mem.data() + p + 8 * i, &x, 8);
    }
  }
  p &= ~uint64_t(15);
  const uint64_t n = av.size();
  // auxv：按 Linux 惯例提供（musl 的 __init_libc 读 AT_PAGESZ/AT_RANDOM/
  // AT_UID…/AT_SECURE/AT_HWCAP/AT_EXECFN；glibc 也依赖 AT_RANDOM 等）。
  const struct { uint64_t k, v; } auxv[] = {
      {3, aux.phdr},           // AT_PHDR
      {4, aux.phent},          // AT_PHENT
      {5, aux.phnum},          // AT_PHNUM
      {6, 4096},               // AT_PAGESZ
      {7, aux.base},           // AT_BASE（动态解释器基址；静态程序为 0）
      {9, aux.entry},          // AT_ENTRY（主程序入口）
      {11, 0},                 // AT_UID
      {12, 0},                 // AT_EUID
      {13, 0},                 // AT_GID
      {14, 0},                 // AT_EGID
      {16, 0},                 // AT_HWCAP（无扩展位）
      {17, 100},               // AT_CLKTCK
      {23, 0},                 // AT_SECURE
      {25, randomAddr},        // AT_RANDOM
      {31, addrs[0]},          // AT_EXECFN
      {0, 0},                  // AT_NULL
  };
  const size_t naux = sizeof(auxv) / sizeof(auxv[0]);
  // argc + argv[] + NULL + envp NULL + auxv；整体 16 字节对齐 → 入口 sp 16 对齐。
  uint64_t total = (n + 3) * 8 + naux * 16;
  total = (total + 15) & ~uint64_t(15);
  p -= total;
  if (p < 0x1000) return 0;
  const uint64_t sp = p;
  auto wr64 = [&](uint64_t off, uint64_t v) {
    std::memcpy(s.mem.data() + sp + off, &v, 8);
  };
  wr64(0, n);
  for (size_t i = 0; i < n; i++) wr64((i + 1) * 8, addrs[i]);
  wr64((n + 1) * 8, 0);  // argv NULL
  wr64((n + 2) * 8, 0);  // envp NULL
  for (size_t i = 0; i < naux; i++) {
    wr64((n + 3) * 8 + i * 16 + 0, auxv[i].k);
    wr64((n + 3) * 8 + i * 16 + 8, auxv[i].v);
  }
  return sp;
}

static void formatInsn(const Insn &d, char *buf, size_t n) {
  int off = std::snprintf(buf, n, "%s", d.mn);
  for (int i = 0; i < d.nops && off < static_cast<int>(n); ++i) {
    const char *sep = (i == 0) ? " " : ", ";
    const int64_t v = d.ops[i].value;
    if (d.ops[i].kind == OP_REG)
      off += std::snprintf(buf + off, n - off, "%sr%lld", sep, (long long)v);
    else if (d.ops[i].kind == OP_COND)
      off += std::snprintf(buf + off, n - off, "%sc%lld", sep, (long long)v);
    else
      off += std::snprintf(buf + off, n - off, "%s%lld", sep, (long long)v);
  }
}

}  // namespace

int main(int argc, char **argv) {
  const char *image = nullptr;
  const char *elf = nullptr;
  const char *argsStr = nullptr;
  const char *outAddrStr = nullptr;
  const char *entryStr = nullptr;
  const char *checkCsv = nullptr;
  long maxSteps = kMaxStepsDefault;
  bool trace = false, stats = false, dumpRegs = false, syscallMode = false;
  long traceFrom = 0, traceTo = 64;
  for (int i = 1; i < argc; i++) {
    std::string a = argv[i];
    if (a == "--image" && i + 1 < argc) image = argv[++i];
    else if (a == "--elf" && i + 1 < argc) elf = argv[++i];
    else if (a == "--args" && i + 1 < argc) argsStr = argv[++i];
    else if (a == "--check-encoding" && i + 1 < argc) checkCsv = argv[++i];
    else if (a == "--out-addr" && i + 1 < argc) outAddrStr = argv[++i];
    else if (a == "--entry" && i + 1 < argc) entryStr = argv[++i];
    else if (a == "--max-steps" && i + 1 < argc) maxSteps = std::atol(argv[++i]);
    else if (a == "--trace") trace = true;
    else if (a == "--trace-from" && i + 1 < argc) traceFrom = std::atol(argv[++i]);
    else if (a == "--trace-to" && i + 1 < argc) traceTo = std::atol(argv[++i]);
    else if (a == "--stats") stats = true;
    else if (a == "--syscall") syscallMode = true;
    else if (a == "--dump-regs") dumpRegs = true;
    else {
      std::fprintf(stderr, "rmsim: unknown arg %s\n", argv[i]);
      return 1;
    }
  }
  if (checkCsv) return runCheckEncoding(checkCsv);
  if (!image && !elf) {
    std::fprintf(stderr,
                 "usage: rmsim (--image prog.bin | --elf prog.elf) [--out-addr HEX] [--max-steps N] "
                 "[--entry HEX] [--trace] [--stats] [--dump-regs] [--syscall] [--args \"a b\"]\n"
                 "       rmsim --check-encoding RM-Test-Vectors-v13.csv\n");
    return 1;
  }
  Sim s;
  ElfAuxInfo aux;
  if (elf) {
    const uint64_t e = loadElf(s, elf, aux);
    if (e == ~0ull) {
      std::fprintf(stderr, "rmsim: cannot load ELF %s\n", elf);
      return 2;
    }
    s.pc = e;
    // 动态链接：主程序有 PT_INTERP 时，把解释器（ld-musl-rm.so.1）加载到固定
    // 基址，AT_BASE 指向它、AT_ENTRY 是主程序入口，PC 交给解释器。
    // 之后 musl 的 ldso 自己 mmap DT_NEEDED 的库、做重定位并跳到 AT_ENTRY。
    if (!aux.interp.empty()) {
      ElfAuxInfo iaux;
      const uint64_t kInterpBase = 0x200000;  // 2MB，避开主程序（0x10000）与 mmap 区（4MB 起）
      const uint64_t ientry = loadElf(s, aux.interp.c_str(), iaux, kInterpBase);
      if (ientry == ~0ull) {
        std::fprintf(stderr, "rmsim: cannot load interpreter %s\n",
                     aux.interp.c_str());
        return 2;
      }
      aux.base = kInterpBase;
      s.pc = ientry;
    }
  } else if (!loadImage(s, image)) {
    std::fprintf(stderr, "rmsim: cannot load image %s\n", image);
    return 1;
  }
  if (entryStr) s.pc = std::strtoull(entryStr, nullptr, 16);
  {
    std::vector<std::string> args;
    if (argsStr) {
      std::string cur;
      for (const char *q = argsStr;; q++) {
        if (*q == ' ' || *q == '\0') {
          if (!cur.empty()) args.push_back(cur);
          cur.clear();
          if (*q == '\0') break;
        } else {
          cur.push_back(*q);
        }
      }
    }
    const uint64_t sp = buildStack(s, args, aux);
    if (!sp) {
      std::fprintf(stderr, "rmsim: cannot build initial stack\n");
      return 2;
    }
    s.r[18] = sp;
  }
  s.syscallMode = syscallMode;
  const auto t0 = std::chrono::steady_clock::now();
  while (!s.halt && static_cast<long>(s.steps) < maxSteps) {
    // 线程调度：多线程时每 4096 步让出一次 CPU（协作式 + 抢占点）
    if (s.threads.size() > 1 && (s.steps & 0xFFF) == 0 &&
        s.threads[s.curThread].alive)
      yieldThread(s);
    // 发给当前线程的待处理信号：在它的上下文里投递
    if (s.syscallMode && s.threads[s.curThread].sigPending) {
      Sim::Thread &ct = s.threads[s.curThread];
      const uint64_t p = ct.sigPending & ~ct.sigBlocked;
      if (p) {
        const int sig = __builtin_ctzll(p) + 1;
        ct.sigPending &= ~(uint64_t(1) << (sig - 1));
        deliverSignal(s, sig);
      }
    }
    const uint64_t curPc = s.pc;
    uint32_t curW = 0;
    bool faulted = false;
    s.inExec = true;
    try {
      curW = s.load32(curPc);
      if (!execute(s)) {
        s.inExec = false;
        break;
      }
    } catch (const SimFault &f) {
      faulted = handleUserFault(s, f, curPc);
    }
    s.inExec = false;
    if (faulted) continue;  // 已跳进信号 handler
    if (trace && static_cast<long>(s.steps) >= traceFrom &&
        static_cast<long>(s.steps) <= traceTo) {
      Insn t;
      decodeInsn(curW, t, true);
      char asmbuf[128];
      formatInsn(t, asmbuf, sizeof(asmbuf));
      std::fprintf(stderr,
                   "step %llu pc=0x%llx w=0x%08x %-32s r16=0x%llx r18=0x%llx "
                   "r21=0x%llx r29=0x%llx r30=0x%llx\n",
                   (unsigned long long)s.steps, (unsigned long long)curPc, curW, asmbuf,
                   (unsigned long long)s.r[16], (unsigned long long)s.r[18],
                   (unsigned long long)s.r[21], (unsigned long long)s.r[29],
                   (unsigned long long)s.r[30]);
    }
  }
  const auto t1 = std::chrono::steady_clock::now();
  const double ms = std::chrono::duration<double, std::milli>(t1 - t0).count();
  if (outAddrStr) {
    const uint64_t addr = std::strtoull(outAddrStr, nullptr, 16);
    std::string out;
    for (size_t i = 0; addr + i < kMemSize; i++) {
      const char c = static_cast<char>(s.mem[addr + i]);
      if (!c) break;
      out += c;
    }
    std::fputs(out.c_str(), stdout);
    if (!out.empty() && out.back() != '\n') std::fputc('\n', stdout);
  }
  if (dumpRegs) {
    for (int i = 0; i < 64; i++)
      if (s.r[i]) std::fprintf(stderr, "r%d=0x%llx ", i, (unsigned long long)s.r[i]);
    std::fprintf(stderr, "pc=0x%llx\n", (unsigned long long)s.pc);
  }
  if (stats) {
    std::fprintf(stderr, "steps=%llu  branches=%llu  condbr=%llu  taken=%llu  jumps=%llu  time=%.1fms  speed=%.1f Msteps/s  exit=%d\n",
                 (unsigned long long)s.steps, (unsigned long long)s.dynBranches,
                 (unsigned long long)s.dynCond, (unsigned long long)s.dynTaken,
                 (unsigned long long)s.dynJumps, ms,
                 ms > 0 ? (s.steps / 1e6) / (ms / 1000.0) : 0.0, s.exitCode);
  }
  return s.exitCode;
}
