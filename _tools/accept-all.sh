#!/bin/bash
# RM 官方 LLVM 工具链：全阶段验收总入口
# 用法: bash _tools/accept-all.sh [--full]
#   默认: M1 + M4 + M5 核心差分 + M6 用户态
#   --full: 额外跑基准多级别矩阵、随机差分多种子、C 套件全优化级别
set -uo pipefail
ROOT=/mnt/d/dsh_workspace
cd "$ROOT"
FULL=0
[ "${1:-}" = "--full" ] && FULL=1
pass=0; fail=0; failed=""
start_all=$(date +%s)

run() {
  local name="$1"; shift
  local t0=$(date +%s)
  local out rc
  out=$("$@" 2>&1); rc=$?
  local dt=$(( $(date +%s) - t0 ))
  local last
  last=$(printf '%s\n' "$out" | grep -E 'RESULT:|ALL [0-9]+/|PASS=[0-9]+|RESULT ' | tail -1)
  [ -z "$last" ] && last=$(printf '%s\n' "$out" | tail -1)
  if [ "$rc" = "0" ]; then
    pass=$((pass+1)); printf '  [PASS] %-28s %3ds  %s\n' "$name" "$dt" "$last"
  else
    fail=$((fail+1)); failed="$failed $name"
    printf '  [FAIL] %-28s %3ds  %s\n' "$name" "$dt" "$last"
  fi
}

echo '==== RM LLVM toolchain acceptance ===='
echo '--- M1: MC 层（编码/反汇编往返/伪指令）'
run 'M1 encodings'  python3 _tools/check-encodings-v13.py
run 'M1 roundtrip'  python3 _tools/check-roundtrip-v13.py
run 'M1 pseudo'     python3 _tools/check-pseudo-v13.py
echo '--- M3: 浮点 lowering（统一寄存器模型）'
run 'M3 FP suite' bash _tools/m3-fp-accept.sh
echo '--- M4: ELF 重定位 + lld'
run 'M4 elf-object' python3 _tools/check-elf-v13.py
run 'M4 link'       bash _tools/check-link-v13.sh
run 'M4 lld-extra'  bash _tools/m5-lld-extra.sh
echo '--- M5: 差分测试 / 调试信息 / 生产化'
run 'M5 C suite -O0' bash _tools/m5-c-suite.sh
run 'M5 C suite -O2' bash _tools/m5-c-suite-opt.sh
run 'M5 random diff' python3 _tools/m5-random-diff.py 20 20261204
run 'M5 uint'       bash _tools/uint-check.sh
run 'M5 i32 ops'    bash _tools/i32-ops-check.sh
run 'M5 DWARF'       bash _tools/m5-dwarf-accept.sh
run 'M5 CFI/.eh_frame' bash _tools/m5-cfi-accept.sh
run 'M5 jump-table'  bash _tools/m5-jumpswitch.sh
run 'M5 Dhrystone'   bash _tools/m5-dhrystone-llc.sh
run 'M5 CoreMark'    bash _tools/m5-coremark-llc.sh
run 'M5 LINPACK'     bash _tools/m5-linpack-llc.sh
if [ "$FULL" = "1" ]; then
  echo '--- M5 FULL: 优化级别矩阵 / 随机多种子'
  run 'M5 C levels'      bash _tools/m5-c-suite-levels.sh
  run 'M5 random seeds'  bash _tools/m5-random-diff-multi.sh
  run 'M5 CoreMark matrix' bash _tools/m5-bench-levels.sh
fi
echo '--- M6: Linux 用户态（20 个差分测试）'
run 'M6 userland' bash _tools/m6-all.sh
echo '--- M7: musl 静态库端到端'
run 'M7 musl static' bash _tools/m7-musl-static.sh
echo '--- M8: TLS lowering'
run 'M8 TLS' bash _tools/m8-tls.sh
echo '--- M9: 动态链接'
run 'M9 dynamic' bash _tools/m9-dynamic.sh
echo '--- M10: 信号投递（rmsim 用户态信号帧）'
run 'M10 signal' bash _tools/m10-signal.sh
echo '--- M11: 多线程（pthread：clone + futex + 调度）'
run 'M11 pthread' bash _tools/m11-pthread.sh
echo '--- M12: 原子操作与聚合 ABI（cas/amo + 结构体传参）'
run 'M12 abi' bash _tools/m12-abi.sh
echo '--- M13: ABI round 3（EM_RM/e_flags、子字原子、fence 顺序）'
run 'M13 abi2' bash _tools/m13-abi2.sh
echo '--- M14: rmsim 收尾（每线程信号掩码、虚拟时钟/futex 超时、clone3、robust）'
run 'M14 rmsim' bash _tools/m14-rmsim.sh

elapsed=$(( $(date +%s) - start_all ))
echo '===================================='
echo "ACCEPTANCE: PASS=$pass FAIL=$fail  elapsed=${elapsed}s"
if [ "$fail" != "0" ]; then echo "FAILED:$failed"; exit 1; fi
echo 'ALL STAGES PASS'
