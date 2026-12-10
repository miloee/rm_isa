#!/bin/bash
# 拉取 SciMark2 上游源码到 benchmarks/scimark2/upstream（不进入交付编译路径）
set -uo pipefail
ROOT=/mnt/d/dsh_workspace
DEST=$ROOT/benchmarks/scimark2/upstream
mkdir -p "$DEST"
TMP=$ROOT/_tmp/scimark2.tar.gz
rm -f "$TMP"
for attempt in 1 2 3; do
  curl -sL --max-time 60 -o "$TMP" "https://codeload.github.com/zlim/scimark2/tar.gz/refs/heads/master" && break
  echo "fetch attempt $attempt failed, retrying"; sleep 2
done
[ -s "$TMP" ] || { echo "RESULT: FAIL download"; exit 1; }
tar -xzf "$TMP" -C "$DEST" --strip-components=1
rm -f "$TMP"
echo "--- tree ---"
find "$DEST" -type f | sort
