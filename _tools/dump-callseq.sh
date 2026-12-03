#!/bin/bash
grep -rn 'callseq_start' /home/milo/rvv-alt/llvm-project/llvm/include/llvm/Target/Target.td | head -3
grep -rn 'callseq_start' /home/milo/rvv-alt/llvm-project/llvm/lib/Target/RISCV/*.td | head -3
echo '--- where defined ---'
grep -rn 'def callseq_start\|SDNode.*CALLSEQ_START' /home/milo/rvv-alt/llvm-project/llvm/include/llvm/Target/*.td | head -3
