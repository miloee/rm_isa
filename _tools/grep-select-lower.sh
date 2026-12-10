#!/bin/bash
SRC=/home/milo/rvv-alt/llvm-official/llvm-project-23.1.7.src/llvm/lib/Target/RM/CodeGen/RMISelLowering.cpp
grep -n -A70 "case ISD::SELECT:" $SRC | head -90
