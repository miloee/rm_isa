#!/bin/bash
# 拉取 Mbed-TLS 稳定标签，只抽取 freestanding 可裁剪部分：
#   include/（头文件）、library/（算法实现）、programs/benchmark/（基准驱动）。
# 不取 tests/、docs/、visualc/、3rdparty/、programs/*. 其余示例。
set -uo pipefail
ROOT=/mnt/d/dsh_workspace
DEST=$ROOT/benchmarks/mbedtls/upstream
TMP=$ROOT/_tmp/mbedtls.tar.gz
EX=$ROOT/_tmp/mbedtls-extract
TAG=${TAG:-v2.28.7}

rm -f "$TMP"; rm -rf "$EX"; mkdir -p "$EX" "$DEST"

ok=0
for attempt in 1 2 3; do
  if curl -sL --max-time 300 -o "$TMP" "https://codeload.github.com/Mbed-TLS/mbedtls/tar.gz/refs/tags/$TAG"; then
    [ -s "$TMP" ] && { ok=1; break; }
  fi
  echo "fetch attempt $attempt failed"; sleep 2
done
[ "$ok" = "1" ] || { echo 'RESULT: FAIL download'; exit 1; }
echo "tarball bytes: $(wc -c < "$TMP")"

if ! tar -tzf "$TMP" >/dev/null 2>&1; then
  echo 'RESULT: FAIL tarball corrupt'; exit 1
fi

DIR="mbedtls-${TAG#v}"
# 注：2.28.x 无 programs/benchmark（该基准驱动 3.x 才引入）；只取可 freestanding
# 编译的算法库 include/ + library/，一次性驱动在 port_rm 下自写。
tar -xzf "$TMP" -C "$EX" --strip-components=1 \
  --wildcards \
  "$DIR/include/*" \
  "$DIR/library/*" || { echo 'RESULT: FAIL tar'; exit 1; }

# 整理到 DEST：include / library
mkdir -p "$DEST/include" "$DEST/library"
cp -r "$EX/include/."  "$DEST/include/" 2>/dev/null || true
cp -r "$EX/library/." "$DEST/library/" 2>/dev/null || true

rm -f "$TMP"; rm -rf "$EX"
echo "--- fetched tree ---"
find "$DEST" -type f | sort | head -80
echo "files: $(find "$DEST" -type f | wc -l)"
echo 'RESULT: OK mbedtls subset fetched'
