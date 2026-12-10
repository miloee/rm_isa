#!/bin/bash
export DEBIAN_FRONTEND=noninteractive
apt-get install -y --no-install-recommends gcc-aarch64-linux-gnu binutils-aarch64-linux-gnu qemu-user > /mnt/d/dsh_workspace/_tmp/arm-install.log 2>&1
echo "APT_RC=$?" >> /mnt/d/dsh_workspace/_tmp/arm-install.log
command -v aarch64-linux-gnu-gcc >> /mnt/d/dsh_workspace/_tmp/arm-install.log 2>&1
command -v qemu-aarch64-static >> /mnt/d/dsh_workspace/_tmp/arm-install.log 2>&1
