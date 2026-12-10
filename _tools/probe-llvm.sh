#!/bin/bash
ls /usr/lib/llvm-*/bin/llc /usr/local/bin/llc /usr/bin/llc* 2>/dev/null || echo NO_LLC
echo ---
/usr/bin/clang --version 2>/dev/null | head -3 || echo NO_CLANG
echo ---
dpkg -l 2>/dev/null | grep -E "llvm|clang" | head -20
