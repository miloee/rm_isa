//===- RMISel.td - RM SelectionDAG Nodes ------------------*- tablegen -*-===//

def SDT_RMRet : SDTypeProfile<0, 1, [SDTCisInt<0>]>;

def RMRet : SDNode<"RMISD::RET", SDT_RMRet, [SDNPHasChain]>;

