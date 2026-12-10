#!/bin/bash
# 拉取 SciMark 2.0 C 内核源码到 benchmarks/scimark2/src
set -uo pipefail
ROOT=/mnt/d/dsh_workspace
DEST=$ROOT/benchmarks/scimark2/src
mkdir -p "$DEST"
TMP=$ROOT/_tmp/scimark2.tar.gz
curl -sL --max-time 60 -o "$TMP" https://codeload.github.com/zlim/scimark2/tar.gz/refs/heads/master || exit 1
tar -xzf "$TMP" -C "$DEST" --strip-components=2 --wildcards '*/src/c/*' && rm -f "$TMP"
echo "--- fetched:"
ls -1 "$DEST"
