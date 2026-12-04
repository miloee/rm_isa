#!/bin/bash
echo '--- last commits'; tail -8 /tmp/rv2.log
echo '--- err'; cat /tmp/rv2.err
echo '--- entry region disasm'; riscv64-linux-gnu-objdump -d /mnt/d/dsh_workspace/_tmp/rvbench/dhrystone.elf | sed -n '1,40p'
