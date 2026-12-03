//===- RMISel.td - RM SelectionDAG Nodes ------------------*- tablegen -*-===//

def SDT_RMRet : SDTypeProfile<0, 1, [SDTCisInt<0>]>;

def RMRet : SDNode<"RMISD::RET", SDT_RMRet, [SDNPHasChain]>;


// 调用序列节点（ADJCALLSTACKDOWN/UP 用）
def SDT_RMCallSeqStart : SDCallSeqStart<[SDTCisVT<0, i64>, SDTCisVT<1, i64>]>;
def SDT_RMCallSeqEnd : SDCallSeqEnd<[SDTCisVT<0, i64>, SDTCisVT<1, i64>]>;
def callseq_start : SDNode<"ISD::CALLSEQ_START", SDT_RMCallSeqStart,
                           [SDNPHasChain, SDNPInGlue]>;
def callseq_end : SDNode<"ISD::CALLSEQ_END", SDT_RMCallSeqEnd,
                         [SDNPHasChain, SDNPInGlue]>;
