#!/bin/bash
cd /mnt/d/dsh_workspace/RM-Tools/sim
ls -la /mnt/d/dsh_workspace/RM-Compiler/build/dhry.img
./rmsim --image /mnt/d/dsh_workspace/RM-Compiler/build/dhry.img --max-steps 100000 --stats > /tmp/dhry.out 2> /tmp/dhry.err
echo "exit=$?"
echo "--- stdout ---"; head -20 /tmp/dhry.out
echo "--- stderr ---"; head -20 /tmp/dhry.err
