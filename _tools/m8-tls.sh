#!/bin/bash
# M8: TLS lowering（local-exec / initial-exec 静态模型）。
# 验证 __thread 变量的初始值（.tdata 复制）、读写、数组/结构、对齐。
set -uo pipefail
source "$(dirname "${BASH_SOURCE[0]}")/rm-env.sh"

if [ ! -x "$RM_BIN/clang" ]; then
  for cand in "$RM_ROOT/build/llvm/bin" /home/milo/rvv-alt/llvm-official/build-official/bin; do
    if [ -x "$cand/clang" ]; then RM_BIN="$cand"; break; fi
  done
fi
MUSL="${MUSL_SRC:-$RM_ROOT/third_party/musl-1.2.5}"
D="$RM_ROOT/_tmp/m8-tls"
rm -rf "$D"; mkdir -p "$D"

fail=0
ok()  { echo "  [PASS] $*"; }
bad() { echo "  [FAIL] $*"; fail=1; }

echo "==== M8 TLS lowering ===="
if [ ! -f "$MUSL/lib/libc.a" ]; then
  echo "  [SKIP] 需要先构建 musl（bash _tools/m7-musl-static.sh --rebuild）"
  exit 1
fi

INC="-nostdinc -ffreestanding -I$MUSL/arch/rm -I$MUSL/arch/generic -I$MUSL/src/include -I$MUSL/src/internal -I$MUSL/obj/include -I$MUSL/include"
LINK="$MUSL/lib/crt1.o $MUSL/lib/crti.o"
TAIL="$MUSL/lib/libc.a $MUSL/lib/crtn.o"

run_case() {  # name flags expected
  local name=$1 flags=$2 expect=$3
  "$RM_BIN/clang" --target=rm -O2 $flags $INC -w -c "$D/$name.c" -o "$D/$name.o" 2>"$D/$name.cc.err" \
    || { bad "$name 编译失败"; head -3 "$D/$name.cc.err"; return; }
  "$RM_BIN/ld.lld" -m elf64rm -static -e _start -o "$D/$name.elf" $LINK "$D/$name.o" $TAIL \
    2>"$D/$name.ld.err" || { bad "$name 链接失败"; head -5 "$D/$name.ld.err"; return; }
  local out
  out=$("$RMSIM" --elf "$D/$name.elf" --syscall 2>&1)
  if [ "$out" = "$expect" ]; then ok "$name ($flags) 输出正确"
  else bad "$name 输出不符"; echo "    期望: $expect"; echo "    实际: $out"; fi
}

cat > "$D/le.c" <<'EOF'
#include <stdio.h>
#include <string.h>
__thread int a = 11;
__thread int b;
__thread long long big = 0x123456789abcdefLL;
__thread double d = 3.5;
__thread int arr[4] = {1, 2, 3, 4};
__thread char buf[100];
int main(void) {
  b = 22;
  strcpy(buf, "hello-tls");
  printf("a=%d b=%d big=%llx d=%.1f arr=%d,%d,%d,%d buf=%s\n",
         a, b, big, d, arr[0], arr[1], arr[2], arr[3], buf);
  a += 1;
  printf("a=%d\n", a);
  return 0;
}
EOF
run_case le "-fno-pic" "a=11 b=22 big=123456789abcdef d=3.5 arr=1,2,3,4 buf=hello-tls
a=12"

cat > "$D/ie.c" <<'EOF'
#include <stdio.h>
__thread int x = 7;
int main(void) { printf("x=%d\n", x); x = 9; printf("x=%d\n", x); return 0; }
EOF
run_case ie "-fno-pic -ftls-model=initial-exec" "x=7
x=9"

# 动态 TLS（general-dynamic）：调用 __tls_get_addr，GOT 里放 {modid, offset}
# 槽对（R_RM_TLS_DTPMOD64 / R_RM_TLS_DTPREL64）。-fPIC 默认就是 global-dynamic。
cat > "$D/gd.c" <<'EOF'
#include <stdio.h>
__thread int gv = 7;
__thread int gv2;
int main(void) {
  gv2 = 11;
  printf("gv=%d gv2=%d\n", gv, gv2);
  gv = 42;
  printf("after gv=%d\n", gv);
  return 0;
}
EOF
run_case gd "-fPIC" "gv=7 gv2=11
after gv=42"
cp "$D/gd.c" "$D/ld.c"
run_case ld "-fPIC -ftls-model=local-dynamic" "gv=7 gv2=11
after gv=42"

# PIC 下的 initial-exec：GOT 槽放 TP 偏移（静态链接由 lld 写常量）。
cp "$D/gd.c" "$D/ie_pic.c"
run_case ie_pic "-fPIC -ftls-model=initial-exec" "gv=7 gv2=11
after gv=42"

echo
if [ "$fail" = 0 ]; then
  echo "==== TLS: PASS ===="
else
  echo "==== TLS: FAIL ===="
fi
exit "$fail"
