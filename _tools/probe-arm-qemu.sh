#!/bin/bash
echo ===qemu-plugin===
find /usr/lib -name "libinsn.so" -o -name "lib*.so" 2>/dev/null | grep qemu | head -10
echo ===build-test===
printf "int main(){return 42;}
" > /mnt/d/dsh_workspace/_tmp/armtest.c
aarch64-linux-gnu-gcc -static -O2 /mnt/d/dsh_workspace/_tmp/armtest.c -o /mnt/d/dsh_workspace/_tmp/armtest.elf && echo BUILD_OK
qemu-aarch64 /mnt/d/dsh_workspace/_tmp/armtest.elf; echo RUN_RC=$?
echo ===insn-plugin===
qemu-aarch64 -d in_asm -plugin /usr/lib/aarch64-linux-gnu/qemu/libinsn.so -plugin-arg-libinsn count /mnt/d/dsh_workspace/_tmp/armtest.elf 2>&1 | head -15
