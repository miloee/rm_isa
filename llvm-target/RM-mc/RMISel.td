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
