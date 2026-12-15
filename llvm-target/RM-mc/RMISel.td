//===- RMISel.td - RM SelectionDAG Nodes ------------------*- tablegen -*-===//

def SDT_RMRet : SDTypeProfile<0, 0, []>;

// RMISD::RET 的操作数：chain、[glue]、若干返回寄存器（DAG.getRegister 的
// Register 节点；LowerReturn 按 RetCC_RM 填入）。SDNPVariadic 允许这些额外的
// Register 操作数；SDNPOptInGlue 让 void 返回（没有 CopyToReg，因而没有 glue）
// 也能建节点（与 RISCV 的 RET_GLUE 相同）。
def RMRet : SDNode<"RMISD::RET", SDT_RMRet,
                   [SDNPHasChain, SDNPOptInGlue, SDNPVariadic]>;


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
// auipc + 2 x addi（3 条指令、12 字节、一个 R_RM_PCREL_ADDR 重定位）。
def SDT_RMAddr : SDTypeProfile<1, 1, [SDTCisVT<0, i64>, SDTCisPtrTy<1>]>;
def RMAddr : SDNode<"RMISD::ADDR", SDT_RMAddr>;

// TLS local-exec 地址物化：操作数 = 目标全局符号（TLS 符号），结果 = 指针值。
// ISel 变成 TLS_LE_CG 伪指令，AsmPrinter 展开为
//   lu12i rd, %tprel ; addi rd, rd, lo1 ; addi rd, rd, lo2 ; add rd, rd, tp
// 第一条指令带 R_RM_TLS_TPREL 重定位（值 = TP 相对偏移）。
def SDT_RMTlsAddr : SDTypeProfile<1, 1, [SDTCisVT<0, i64>, SDTCisPtrTy<1>]>;
def RMTlsAddr : SDNode<"RMISD::TLS_ADDR", SDT_RMTlsAddr>;

// GOT 槽地址物化（PIC）：操作数 = 目标全局符号，结果 = GOT 槽的地址。
// ISel 变成 GOT_CG 伪指令，AsmPrinter 展开为 auipc+addi（R_RM_GOT_PCREL），
// 随后由 ISel 生成的 load 从槽里取出真正的符号地址。
def SDT_RMGotAddr : SDTypeProfile<1, 1, [SDTCisVT<0, i64>, SDTCisPtrTy<1>]>;
def RMGotAddr : SDNode<"RMISD::GOT_ADDR", SDT_RMGotAddr>;

// TLS general-dynamic：操作数 = TLS 符号，结果 = GOT {mod,off} 槽对地址。
def SDT_RMTlsGdAddr : SDTypeProfile<1, 1, [SDTCisVT<0, i64>, SDTCisPtrTy<1>]>;
def RMTlsGdAddr : SDNode<"RMISD::TLS_GD_ADDR", SDT_RMTlsGdAddr>;

// TLS initial-exec（PIC）：操作数 = TLS 符号，结果 = GOT 的 TP 偏移槽地址。
def SDT_RMTlsIeAddr : SDTypeProfile<1, 1, [SDTCisVT<0, i64>, SDTCisPtrTy<1>]>;
def RMTlsIeAddr : SDNode<"RMISD::TLS_IE_ADDR", SDT_RMTlsIeAddr>;

// 直接调用：操作数 = 调用目标地址；结果 = chain, glue
def SDT_RMCall : SDTypeProfile<0, 1, [SDTCisPtrTy<0>]>;
def RMCall : SDNode<"RMISD::CALL", SDT_RMCall,
                    [SDNPHasChain, SDNPOutGlue, SDNPInGlue]>;

// 条件选择（利用 ISA 的 csel）：操作数 = (trueVal, falseVal, cond)，cond bit0 为真选 trueVal。
// 结果 i64；FP 选择先 bitcast 到 i64。选择器把它变成 CSEL_CG 伪指令，由 AsmPrinter
// 展开为 "mv r15, cond; csel rd, rs1, rs2, r15"（r15/c15 是保留的条件传送寄存器）。
// 值类型可以是 i64 或 i32（i32 合法后直接按 32 位值域选择；条件恒为 i64）。
def SDT_RMCSel : SDTypeProfile<1, 3, [SDTCisSameAs<0, 1>, SDTCisSameAs<0, 2>,
                                     SDTCisInt<3>]>;
def RMCSel : SDNode<"RMISD::CSEL", SDT_RMCSel>;
