#!/bin/bash
D=/mnt/d/dsh_workspace/_tmp/m6grep
SPIKE=/home/milo/rvv-alt/riscv-isa-sim/riscv-isa-sim/build/rm-spike
RMSIM=/mnt/d/dsh_workspace/RM-Tools/sim/rmsim
timeout 30 "$SPIKE" --image "$D/grep.bin" --entry 0 --syscall --args "$D/in.txt the" > /tmp/so.txt 2>/tmp/se.txt; echo "spike rc=$? out=$(wc -c < /tmp/so.txt) err=$(wc -c < /tmp/se.txt)"; tail -3 /tmp/so.txt; echo '-- err'; tail -2 /tmp/se.txt
timeout 30 "$RMSIM" --image "$D/grep.bin" --entry 0 --syscall --args "$D/in.txt the" > /tmp/ro.txt 2>/tmp/re.txt; echo "rmsim rc=$? out=$(wc -c < /tmp/ro.txt) err=$(wc -c < /tmp/re.txt)"
