#!/bin/bash
echo "INS total=$(grep -c '^INS' /tmp/br.tr)  INS cond-empty=$(grep -c '^INS .*cond=00' /tmp/br.tr)  INS cond-nonzero=$(grep -cE '^INS .*cond=[0-9]+[1-9]' /tmp/br.tr)"
echo "RMV total=$(grep -c '^RMV' /tmp/br.tr) removed>0=$(grep -cE '^RMV .*removed=[1-9]' /tmp/br.tr)"
echo '--- INS lines with cond size 3 sample'; grep -E '^INS .*cond=3' /tmp/br.tr | head -5
echo '--- asm branches'; grep -cE '^\s+(beq|bne|blt|bge|bltu|bgeu)' /tmp/cu2.s; grep -nE 'beq|bne|blt|bge' /tmp/cu2.s | head -5
