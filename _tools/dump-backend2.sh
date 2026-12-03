#!/bin/bash
cd /home/milo/rvv-alt/llvm-project/llvm
sed -n '90,200p' include/llvm/MC/MCAsmBackend.h
