#!/bin/bash
# MiBench "small" 批量三方差分入口；单核参数见 _tools/m5-mibench-llc.sh
set -uo pipefail
ROOT=/mnt/d/dsh_workspace
UP=$ROOT/benchmarks/mibench/upstream
PORT=$ROOT/benchmarks/mibench/port_rm
pass=0; fail=0; failed=""

run_kernel() {
  local name="$1" src="$2" srcs="$3" extra="${4:-}"
  local out rc
  out=$(env KERNEL="$name" SRC_DIR="$src" SRCS="$srcs" PORT_DIR="$PORT/$name" $extra bash "$ROOT/_tools/m5-mibench-llc.sh" 2>&1); rc=$?
  local last
  last=$(printf "%s\n" "$out" | grep -E "RESULT:|\[$name\]" | tail -1)
  if [ "$rc" = 0 ]; then pass=$((pass+1)); printf "  [PASS] %-14s %s\n" "$name" "$last";
  else fail=$((fail+1)); failed="$failed $name"; printf "  [FAIL] %-14s %s\n" "$name" "$last"; printf "%s\n" "$out" | tail -8; fi
}

run_kernel bitcount  "$UP/automotive/bitcount"  "bitcnt_1.c bitcnt_2.c bitcnt_3.c bitcnt_4.c"
run_kernel crc32     "$UP/telecomm/CRC32"       "crc_32.c" UP_MAIN_RENAME=up_crc32_main
run_kernel dijkstra  "$UP/network/dijkstra"     "dijkstra_small.c" UP_MAIN_RENAME=up_dijkstra_main
run_kernel stringsearch "$UP/office/stringsearch" "pbmsrch_small.c" UP_MAIN_RENAME=up_pbmsrch_main
run_kernel rijndael  "$UP/security/rijndael"    "aes.c"
run_kernel sha32     "$UP/security/sha"         "sha32.c" DRIVER="$PORT/sha/bench_rm32.c"
run_kernel blowfish  "$UP/security/blowfish"    "bf_enc.c bf_ecb.c bf_skey.c bf_cbc.c bf_cfb64.c bf_ofb64.c bftest_nomain.c" DRIVER="$PORT/blowfish/bench_rm_ecb.c"

echo "==== MiBench small: PASS=$pass FAIL=$fail"
[ "$fail" = 0 ] || { echo "FAILED:$failed"; exit 1; }
echo "RESULT: PASS"
