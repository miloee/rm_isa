#!/bin/bash
ls /home/milo/rvv-alt/llvm-project/build/bin/ | grep -iE "reduce|bugpoint" ;
ls /home/milo/rvv-alt/llvm-official/build-official/bin/ | head -20