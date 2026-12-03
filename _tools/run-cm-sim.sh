#!/bin/bash
cd /mnt/d/dsh_workspace/RM-Tools/sim
./rmsim --image /mnt/d/dsh_workspace/RM-Compiler/build-coremark/coremark.img --max-steps 2000000000 --stats > /tmp/cm.out 2> /tmp/cm.err
echo "exit=$?"
echo "--- err ---"; head -5 /tmp/cm.err
echo "--- out head ---"; head -20 /tmp/cm.out
