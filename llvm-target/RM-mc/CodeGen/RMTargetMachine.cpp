//===- RMTargetMachine.cpp - RM Target Machine -------------*- C++ -*-===//
#include "RMTargetMachine.h"
#include "RMMachineFunctionInfo.h"
#include "RMCSelCondFold.h"
#include "RMPairMem.h"
#include "RMPreCoalesceSink.h"
#include "RMRedundantExtensionElim.h"
#include "llvm/CodeGen/CodeGenTargetMachineImpl.h"
#include "llvm/Target/TargetMachine.h"
#include "RM.h"
#include "RMTargetObjectFile.h"
#include "RMTargetTransformInfo.h"
#include "TargetInfo/RMTargetInfo.h"
#include "llvm/CodeGen/Passes.h"
#include "llvm/CodeGen/TargetPassConfig.h"
#include "llvm/MC/MCAsmInfo.h"
#include "llvm/MC/TargetRegistry.h"
#include "llvm/Support/Compiler.h"

using namespace llvm;

extern "C" LLVM_EXTERNAL_VISIBILITY void LLVMInitializeRMTarget() {
  RegisterTargetMachine<RMTargetMachine> X(getTheRMTarget());
}

RMTargetMachine::RMTargetMachine(const Target &T, const Triple &TT,
                                 StringRef CPU, StringRef FS,
                                 const TargetOptions &Options,
                                 std::optional<Reloc::Model> RM,
                                 std::optional<CodeModel::Model> CM,
                                 CodeGenOptLevel OL, bool JIT)
    : CodeGenTargetMachineImpl(T, TT.computeDataLayout(), TT, CPU, FS, Options,
                               RM.value_or(Reloc::Static),
                               CM.value_or(CodeModel::Medium), OL),
      Subtarget(TT, CPU, FS, *this) {
  initAsmInfo();
  // initAsmInfo() 会用 TargetOptions::ExceptionModel（默认 None）覆盖 MCAsmInfo
  // 构造函数里的设置；RM 始终生成 DwarfCFI 调用帧信息（.eh_frame）。
  const_cast<MCAsmInfo &>(getMCAsmInfo())
      .setExceptionsType(ExceptionHandling::DwarfCFI);
  TLOF = std::make_unique<RMTargetObjectFile>();
}

TargetTransformInfo
RMTargetMachine::getTargetTransformInfo(const Function &F) const {
  return TargetTransformInfo(std::make_unique<RMTTIImpl>(this, F));
}

namespace {
class RMPassConfig : public TargetPassConfig {
public:
  RMPassConfig(RMTargetMachine &TM, PassManagerBase &PM)
      : TargetPassConfig(TM, PM) {}

  // 与 RISC-V 后端一致：把若干全局变量合并成一个结构体，这样同一函数里访问
  // 多个全局时只物化一次基址（RM 的基址物化是 auipc+3×addi 四条指令，比
  // RISC-V 的 auipc+addi 更贵），其余访问把常量偏移折进 load/store 立即数。
  // MaxOffset 取 2047 与访问指令的缩放立即数范围（±2047 字节）匹配。
  bool addPreISel() override {
    if (getOptLevel() != CodeGenOptLevel::None)
      addPass(createGlobalMergePass(TM, /*MaxOffset=*/2047,
                                    /*OnlyOptimizeForSize=*/false,
                                    /*MergeExternalByDefault=*/true));
    return false;
  }

  bool addInstSelector() override {
    addPass(createRMISelDag(getTM<RMTargetMachine>(), getOptLevel()));
    return false;
  }

  // 寄存器分配前（机器函数仍是 SSA）删掉冗余的 i8/i16 扩展指令。
  // 这类冗余来自 PHI 携带的窄值：DAG 层看到的是 CopyFromReg，无法证明高位
  // 已为零，但在机器 SSA 里可以看到定义点（lbu/lhu/zext...）。
  //
  // 另外在 PHI elimination 之前把"单 use 的纯 ALU 定义"沉到它的 phi 回边/
  // COPY 使用者旁边：这样 RegisterCoalescer 才能把它合并成 in-place 更新
  // （见 RMPreCoalesceSink.cpp 里 strcmp 循环的例子）。
  void addPreRegAlloc() override {
    addPass(createRMRedundantExtensionElimPass());
    addPass(createRMPreCoalesceSinkPass());
    // csel 的条件必须经 r15(c15)：把"同块、单 use"的比较结果直接写进 r15，
    // 省掉 AsmPrinter 展开时那条 mv r15, cond（每个条件选择一条）。
    addPass(createRMCSelCondFoldPass());
  }

  // PEI（prologue/epilogue 插入 + 帧索引消解）之后：把物理寄存器天然相邻的
  // 两条 ld/sd 合并成 ldp/stp。主要收益在序言/尾声的 callee-saved 保存恢复
  // （CSR_RM 是连续寄存器，RMFrameLowering 又把它们放进连续栈槽）。
  // 必须放在 PEI 之后——保存/恢复指令是 PEI 才插进来的，帧偏移也要等它消解
  // 成立即数。见 RMPairMem.cpp。
  void addPreEmitPass() override {
    // 分支放松必须在成对访存之前：它可能插入新块、反转条件，
    // 而 RMPairMem 只做相邻指令合并，两者互不影响，但放松应尽早，
    // 让后面的指令尺寸估算准确（JAL 与 beq 都是 4 字节，顺序其实无所谓，
    // 放在前面更符合其它后端的习惯）。
    addPass(&BranchRelaxationPassID);
    addPass(createRMPairMemPass());
  }

  // 把 C11 atomics 展开成 libatomic 风格调用（见 RMISelLowering.h 的
  // shouldExpandAtomic*InIR）：RM 是单核模拟器目标，运行库用普通 load/store
  // 实现 __atomic_load/store/fetch_add/compare_exchange 等。
  void addIRPasses() override {
    TargetPassConfig::addIRPasses();
    addPass(createAtomicExpandLegacyPass());
  }
};
} // namespace

MachineFunctionInfo *
RMTargetMachine::createMachineFunctionInfo(BumpPtrAllocator &Allocator,
                                           const Function & /*F*/,
                                           const TargetSubtargetInfo * /*STI*/) const {
  return new (Allocator.Allocate<RMMachineFunctionInfo>()) RMMachineFunctionInfo();
}

TargetPassConfig *RMTargetMachine::createPassConfig(PassManagerBase &PM) {
  return new RMPassConfig(*this, PM);
}
