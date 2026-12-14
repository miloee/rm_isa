#!/bin/bash
# M7: musl 静态库端到端测试。
#   1) 安装 RM 移植到 musl 源码树（幂等）
#   2) 构建 musl（--disable-shared --enable-static），产出 lib/libc.a
#   3) 用 libc.a 链接两个真实程序并在 rmsim 里运行、校验输出
#
#   bash _tools/m7-musl-static.sh            # 复用已有 libc.a
#   bash _tools/m7-musl-static.sh --rebuild  # 强制重新构建 musl
set -uo pipefail
source "$(dirname "${BASH_SOURCE[0]}")/rm-env.sh"

MUSL="${MUSL_SRC:-$RM_ROOT/third_party/musl-1.2.5}"
REBUILD=0
[ "${1:-}" = "--rebuild" ] && REBUILD=1

fail=0
ok()  { echo "  [PASS] $*"; }
bad() { echo "  [FAIL] $*"; fail=1; }

if [ ! -d "$MUSL/src" ]; then
  echo "ERROR: 找不到 musl 源码 $MUSL"
  echo "       先跑: bash _tools/fetch-deps.sh"
  exit 1
fi

# 工具链定位：优先用 RM_BIN；找不到时回退到常见构建位置
if [ ! -x "$RM_BIN/clang" ]; then
  for cand in "$RM_ROOT/build/llvm/bin" /home/milo/rvv-alt/llvm-official/build-official/bin; do
    if [ -x "$cand/clang" ]; then RM_BIN="$cand"; break; fi
  done
fi
if [ ! -x "$RM_BIN/clang" ]; then
  echo "ERROR: 找不到 RM 工具链（试过 RM_BIN=$RM_BIN）"
  echo "       先跑: bash _tools/build-toolchain.sh"
  exit 1
fi

echo "==== M7 musl 静态库端到端 ===="
rm_env_summary
echo "MUSL = $MUSL"

# 1) 安装 RM 移植
python3 "$RM_ROOT/llvm-target/RM-mc/M7/install-musl-rm.py" "$MUSL" > /tmp/m7-install.log 2>&1 \
  && ok "安装 arch/rm 移植" || { bad "安装失败"; tail -5 /tmp/m7-install.log; }

# 2) 构建 musl
if [ "$REBUILD" = 1 ] || [ ! -f "$MUSL/lib/libc.a" ]; then
  echo "  [..] 构建 musl（首次约 5 分钟）"
  ( cd "$MUSL" && make distclean >/dev/null 2>&1; \
    CC="$RM_BIN/clang --target=rm" AR="$RM_BIN/llvm-ar" RANLIB="$RM_BIN/llvm-ar s" \
    CFLAGS="-O2 -fno-strict-aliasing -w" \
    ./configure --target=rm --prefix=/usr --disable-shared --enable-static \
                --disable-debug --disable-warnings --disable-wrapper > /tmp/m7-cfg.log 2>&1 \
    && make -j"$JOBS" > /tmp/m7-make.log 2>&1 ) \
    && ok "musl 构建完成" || { bad "musl 构建失败"; tail -10 /tmp/m7-make.log; }
else
  ok "复用已有 $MUSL/lib/libc.a"
fi
[ -f "$MUSL/lib/libc.a" ] || { echo "==== MUSL: FAIL ===="; exit 1; }
echo "  libc.a = $(stat -c %s "$MUSL/lib/libc.a") bytes"

# 3) 链接并运行真实程序
D="$RM_ROOT/_tmp/m7-musl"
rm -rf "$D"; mkdir -p "$D"
INC="-nostdinc -ffreestanding -I$MUSL/arch/rm -I$MUSL/arch/generic -I$MUSL/src/include -I$MUSL/src/internal -I$MUSL/obj/include -I$MUSL/include"
LINK="$MUSL/lib/crt1.o $MUSL/lib/crti.o"
TAIL="$MUSL/lib/libc.a $MUSL/lib/crtn.o"

build_run() {  # name expected
  local name=$1 expect=$2
  "$RM_BIN/clang" --target=rm -O2 $INC -w -c "$D/$name.c" -o "$D/$name.o" 2>"$D/$name.cc.err" \
    || { bad "$name 编译失败"; head -3 "$D/$name.cc.err"; return; }
  "$RM_BIN/ld.lld" -m elf64rm -static -e _start -o "$D/$name.elf" $LINK "$D/$name.o" $TAIL \
    2>"$D/$name.ld.err" || { bad "$name 链接失败"; head -5 "$D/$name.ld.err"; return; }
  local out
  out=$("$RMSIM" --elf "$D/$name.elf" --syscall 2>&1)
  if [ "$out" = "$expect" ]; then
    ok "$name 运行输出正确"
  else
    bad "$name 输出不符"
    echo "    期望: $expect"
    echo "    实际: $out"
  fi
}

cat > "$D/hello.c" <<'EOF'
#include <unistd.h>
int main(void) { write(1, "hello musl\n", 11); return 0; }
EOF
build_run hello "hello musl"

cat > "$D/stdio.c" <<'EOF'
#include <stdio.h>
#include <stdlib.h>
#include <string.h>
#include <errno.h>
int main(int argc, char **argv) {
  char *p = malloc(128);
  strcpy(p, "malloc ok");
  printf("argc=%d %s len=%d\n", argc, p, (int)strlen(p));
  free(p);
  return 0;
}
EOF
build_run stdio "$(printf 'argc=1 malloc ok len=9')"

cat > "$D/misc.c" <<'EOF'
#include <stdio.h>
#include <stdlib.h>
#include <string.h>
#include <math.h>
static int cmp(const void *a, const void *b) { return *(const int *)a - *(const int *)b; }
int main(void) {
  int a[6] = {5, 2, 8, 1, 9, 3};
  qsort(a, 6, sizeof(int), cmp);
  printf("qsort=%d,%d,%d,%d,%d,%d\n", a[0],a[1],a[2],a[3],a[4],a[5]);
  printf("sqrt=%.3f pow=%.3f\n", sqrt(2.0), pow(2.0, 10.0));
  printf("strtod=%.2f\n", strtod("3.5", 0));
  FILE *f = fopen("/tmp/rm-m7-misc.txt", "w");
  if (!f) return 1;
  fprintf(f, "line=%d\n", 42);
  fclose(f);
  printf("file ok\n");
  return 0;
}
EOF
build_run misc "$(printf 'qsort=1,2,3,5,8,9
sqrt=1.414 pow=1024.000
strtod=3.50
file ok')"

echo
if [ "$fail" = 0 ]; then
  echo "==== MUSL: PASS ===="
  echo "  libc.a 可用：链接 + 运行（write / printf / malloc / argv）"
else
  echo "==== MUSL: FAIL ===="
fi
exit "$fail"
