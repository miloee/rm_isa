#!/bin/bash
# 拉取 embecosm/mibench tarball，只解压高可行整数/字符串/CRC/密码学子集到
# benchmarks/mibench/upstream（仅源码归档，不进交付编译路径）。
# 媒体解码（jpeg/lame/mad/tiff/gsm/FFT/pgp/ghostscript/ispell/rsynth/sphinx）不取。
set -uo pipefail
ROOT=/mnt/d/dsh_workspace
DEST=$ROOT/benchmarks/mibench/upstream
TMP=$ROOT/_tmp/mibench.tar.gz
EX=$ROOT/_tmp/mibench-extract

PATHS=(
  automotive/basicmath
  automotive/bitcount
  automotive/qsort
  automotive/susan
  network/dijkstra
  network/patricia
  security/blowfish
  security/rijndael
  security/sha
  telecomm/CRC32
  telecomm/adpcm
  office/stringsearch
)

rm -f "$TMP"; rm -rf "$EX"; mkdir -p "$EX" "$DEST"

ok=0
for attempt in 1 2 3; do
  if curl -sL --max-time 180 -o "$TMP" "https://codeload.github.com/embecosm/mibench/tar.gz/refs/heads/master"; then
    [ -s "$TMP" ] && { ok=1; break; }
  fi
  echo "fetch attempt $attempt failed"; sleep 2
done
[ "$ok" = "1" ] || { echo 'RESULT: FAIL download'; exit 1; }
echo "tarball bytes: $(wc -c < "$TMP")"

ARGS=()
for p in "${PATHS[@]}"; do ARGS+=( "--wildcards" "mibench-master/$p/*" ); done
tar -xzf "$TMP" -C "$EX" --strip-components=1 "${ARGS[@]}" || { echo 'RESULT: FAIL tar'; exit 1; }

for p in "${PATHS[@]}"; do
  mkdir -p "$DEST/$(dirname "$p")"
  cp -r "$EX/$p" "$DEST/$p"
done

rm -f "$TMP"; rm -rf "$EX"
echo "--- fetched tree ---"
find "$DEST" -type f | sort
echo "files: $(find "$DEST" -type f | wc -l)"
echo 'RESULT: OK mibench subset fetched'
