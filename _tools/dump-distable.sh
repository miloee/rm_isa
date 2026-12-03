#!/bin/bash
f=/home/milo/rvv-alt/llvm-project/build-rm/lib/Target/RM/Disassembler/../RMGenDisassemblerTables.inc
grep -n 'DecoderTable' $f | head -10
echo '--- search names ---'
grep -n 'static const uint8_t.*\[\]' $f | head -10
