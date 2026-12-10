#!/bin/bash
echo ===apt-cache===
apt-cache policy gcc-aarch64-linux-gnu qemu-user 2>/dev/null | head -30
echo ===src-list===
cat /etc/apt/sources.list 2>/dev/null | head -10
ls /etc/apt/sources.list.d/ 2>/dev/null
