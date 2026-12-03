#!/bin/bash
T=/mnt/d/dsh_workspace/llvm-target/RM-mc/RMInstrInfo.td
grep -nE 'def (SEQZ|SNEZ|SLT|SLTU|SLTI|SLTIU) ' "$T" | head -10
