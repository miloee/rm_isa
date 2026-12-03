#!/bin/bash
d=/home/milo/rvv-alt/llvm-project/build-rm/lib/Target/RM
grep -c 'MatchRegisterName' $d/RMGenAsmMatcher.inc
grep -n 'static MCRegister MatchRegisterName' $d/RMGenAsmMatcher.inc | head -2
