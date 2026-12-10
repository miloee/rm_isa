#!/bin/bash
echo ===existing-arm-binaries===
find /usr /opt /home/milo -type f -exec sh -c "file $1 2>/dev/null | grep -q "ARM aarch64" && echo $1" _ {} ; 2>/dev/null | head -10
echo ===install-libc-dev===
echo y | apt-get install -y --no-install-recommends libc6-dev-arm64-cross 2>&1 | tail -3
