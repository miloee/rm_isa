#!/bin/bash
F=/home/milo/rvv-alt/llvm-official/build-official/lib/Target/RM/RMGenRegisterInfoMCDesc.inc
grep -nE 'MCPhysReg (RA|PC)|const.*(RA|PC) ' "$F" | head -6
sed -n '1175,1195p' "$F"
