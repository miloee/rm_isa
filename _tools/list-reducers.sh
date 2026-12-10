#!/bin/bash
ls /home/milo/rvv-alt/llvm-official/build-official/bin/ | grep -E "reduce|bugpoint|opt" || echo NONE
