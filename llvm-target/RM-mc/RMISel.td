//===- RMISel.td - RM SelectionDAG Nodes ------------------*- tablegen -*-===//

def SDT_RMRet : SDTypeProfile<0, 0, []>;

def RMRet : SDNode<"RMISD::RET", SDT_RMRet, [SDNPHasChain, SDNPInGlue]>;


// 调用序列节点（ADJCALLSTACKDOWN/UP 用）
def SDT_RMCallSeqStart : SDCallSeqStart<[SDTCisVT<0, i64>, SDTCisVT<1, i64>]>;
def SDT_RMCallSeqEnd : SDCallSeqEnd<[SDTCisVT<0, i64>, SDTCisVT<1, i64>]>;
def callseq_start : SDNode<"ISD::CALLSEQ_START", SDT_RMCallSeqStart,
                           [SDNPHasChain, SDNPInGlue]>;
def callseq_end : SDNode<"ISD::CALLSEQ_END", SDT_RMCallSeqEnd,
                         [SDNPHasChain, SDNPInGlue]>;

// 条件分支：chain, lhs, rhs, cc(目标常量), 目标基本块
// 操作数：chain, lhs, rhs, cc, 目标基本块
def SDT_RMBrCC : SDTypeProfile<0, 5, [SDTCisInt<1>, SDTCisInt<2>]>;
def RMBrCC : SDNode<"RMISD::BR_CC", SDT_RMBrCC, [SDNPHasChain]>;

// 符号地址物化（M4）：操作数 = TargetGlobalAddress，结果 = i64 指针值。
// ISel 把它变成 LA_CG 机器伪指令，由 RMAsmPrinter 展开成
// auipc + 3 x addi（4 条指令、16 字节、一个 R_RM_PCREL_ADDR 重定位）。
def SDT_RMAddr : SDTypeProfile<1, 1, [SDTCisVT<0, i64>, SDTCisPtrTy<1>]>;
def RMAddr : SDNode<"RMISD::ADDR", SDT_RMAddr>;

// 直接调用：操作数 = 调用目标地址；结果 = chain, glue
def SDT_RMCall : SDTypeProfile<0, 1, [SDTCisPtrTy<0>]>;
def RMCall : SDNode<"RMISD::CALL", SDT_RMCall,
                    [SDNPHasChain, SDNPOutGlue, SDNPInGlue]>;
