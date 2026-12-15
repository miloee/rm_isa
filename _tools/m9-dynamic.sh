#!/bin/bash
# M9: 动态链接（.so / PT_INTERP / ldso / GOT / PLT）。
#   1) 动态可执行文件：链接 musl 的 libc.so（由 ld-musl 的 _dlstart 加载）
#   2) 自定义 .so：libfoo.so + 可执行文件，跨 DSO 调函数（PLT）和访问变量（GOT）
#
# 需要 lib/libc.so（m7-musl-static.sh 构建时会生成）。
set -uo pipefail
source "$(dirname "${BASH_SOURCE[0]}")/rm-env.sh"

if [ ! -x "$RM_BIN/clang" ]; then
  for cand in "$RM_ROOT/build/llvm/bin" /home/milo/rvv-alt/llvm-official/build-official/bin; do
    if [ -x "$cand/clang" ]; then RM_BIN="$cand"; break; fi
  done
fi
MUSL="${MUSL_SRC:-$RM_ROOT/third_party/musl-1.2.5}"
D="$RM_ROOT/_tmp/m9-dynamic"
rm -rf "$D"; mkdir -p "$D"

fail=0
ok()  { echo "  [PASS] $*"; }
bad() { echo "  [FAIL] $*"; fail=1; }

echo "==== M9 动态链接 ===="
if [ ! -f "$MUSL/lib/libc.so" ]; then
  echo "  [SKIP] 需要 libc.so（先跑 bash _tools/m7-musl-static.sh --rebuild）"
  exit 1
fi
LIBC="$MUSL/lib/libc.so"
LINK="$MUSL/lib/crt1.o $MUSL/lib/crti.o"
TAIL="$MUSL/lib/libc.so $MUSL/lib/crtn.o"
INC="-nostdinc -ffreestanding -I$MUSL/arch/rm -I$MUSL/arch/generic -I$MUSL/src/include -I$MUSL/src/internal -I$MUSL/obj/include -I$MUSL/include"

# 动态可执行：printf/malloc 走 PLT
cat > "$D/dyn.c" <<'EOF'
#include <stdio.h>
#include <stdlib.h>
int main(void) {
  char *p = malloc(32);
  printf("dynamic printf/malloc: %s\n", p ? "ok" : "bad");
  free(p);
  return 0;
}
EOF
"$RM_BIN/clang" --target=rm -O2 -fno-pic $INC -w -c "$D/dyn.c" -o "$D/dyn.o" 2>"$D/dyn.cc.err" \
  || { bad "dyn.c 编译失败"; head -3 "$D/dyn.cc.err"; }
"$RM_BIN/ld.lld" -m elf64rm -o "$D/dyn.elf" -dynamic-linker "$LIBC" $LINK "$D/dyn.o" $TAIL \
  2>"$D/dyn.ld.err" || { bad "动态可执行链接失败"; head -5 "$D/dyn.ld.err"; }
out=$("$RMSIM" --elf "$D/dyn.elf" --syscall 2>&1)
[ "$out" = "dynamic printf/malloc: ok" ] && ok "动态可执行（libc.so + PLT）" \
  || { bad "动态可执行输出不符"; echo "    实际: $out"; }

# 自定义 .so + 跨 DSO 访问
cat > "$D/libfoo.c" <<'EOF'
int foo_val = 42;
int foo(int x) { return x + foo_val; }
EOF
cat > "$D/use.c" <<'EOF'
#include <stdio.h>
extern int foo(int);
extern int foo_val;
int main(void) {
  printf("foo(1)=%d foo_val=%d\n", foo(1), foo_val);
  foo_val = 100;
  printf("foo(2)=%d\n", foo(2));
  return 0;
}
EOF
"$RM_BIN/clang" --target=rm -O2 -fPIC $INC -w -c "$D/libfoo.c" -o "$D/libfoo.o" 2>"$D/libfoo.cc.err" \
  || { bad "libfoo.c 编译失败"; head -3 "$D/libfoo.cc.err"; }
"$RM_BIN/ld.lld" -m elf64rm -shared -o "$D/libfoo.so" "$D/libfoo.o" 2>"$D/libfoo.ld.err" \
  || { bad "libfoo.so 链接失败"; head -5 "$D/libfoo.ld.err"; }
"$RM_BIN/clang" --target=rm -O2 -fPIC $INC -w -c "$D/use.c" -o "$D/use.o" 2>"$D/use.cc.err" \
  || { bad "use.c 编译失败"; head -3 "$D/use.cc.err"; }
"$RM_BIN/ld.lld" -m elf64rm -o "$D/use.elf" -dynamic-linker "$LIBC" $LINK "$D/use.o" "$D/libfoo.so" $TAIL \
  2>"$D/use.ld.err" || { bad "use.elf 链接失败"; head -5 "$D/use.ld.err"; }
out=$("$RMSIM" --elf "$D/use.elf" --syscall 2>&1)
expect="$(printf 'foo(1)=43 foo_val=42\nfoo(2)=102')"
[ "$out" = "$expect" ] && ok "自定义 .so（PLT 调用 + GOT 变量）" \
  || { bad "自定义 .so 输出不符"; echo "    期望: $expect"; echo "    实际: $out"; }

# dlopen / dlsym：运行时加载 .so 并查符号
cat > "$D/dl.c" <<'EOF'
#include <stdio.h>
#include <dlfcn.h>
typedef int (*fn)(int);
int main(void) {
  void *h = dlopen("__LIBFOO__", RTLD_NOW);
  if (!h) { printf("dlopen failed: %s\n", dlerror()); return 1; }
  fn f = (fn)dlsym(h, "foo");
  printf("dlsym: %s -> %d\n", f ? "ok" : "null", f ? f(5) : -1);
  return 0;
}
EOF
sed -i "s|__LIBFOO__|$D/libfoo.so|" "$D/dl.c"
"$RM_BIN/clang" --target=rm -O2 -fno-pic $INC -w -c "$D/dl.c" -o "$D/dl.o" 2>"$D/dl.cc.err" \
  || { bad "dl.c 编译失败"; head -3 "$D/dl.cc.err"; }
"$RM_BIN/ld.lld" -m elf64rm -o "$D/dl.elf" -dynamic-linker "$LIBC" $LINK "$D/dl.o" $TAIL \
  2>"$D/dl.ld.err" || { bad "dl.elf 链接失败"; head -5 "$D/dl.ld.err"; }
out=$("$RMSIM" --elf "$D/dl.elf" --syscall 2>&1)
[ "$out" = "dlsym: ok -> 47" ] && ok "dlopen / dlsym（运行时加载 + 符号查找）" \
  || { bad "dlopen/dlsym 输出不符"; echo "    实际: $out"; }

# 动态 TLS（general-dynamic）：ldso 处理 R_RM_TLS_DTPMOD64 / DTPREL64 动态重定位，
# __tls_get_addr 经 PLT 解析（musl 的 ldso 自带实现）。
cat > "$D/libgd.c" <<'EOF'
__thread int tlsv = 5;
__thread int tlsz;
int get_tlsv(void) { return tlsv; }
void set_tlsv(int v) { tlsv = v; tlsz = v + 1; }
int get_tlsz(void) { return tlsz; }
EOF
cat > "$D/usegd.c" <<'EOF'
#include <stdio.h>
extern int get_tlsv(void); extern void set_tlsv(int); extern int get_tlsz(void);
int main(void) {
  printf("tlsv=%d\n", get_tlsv());
  set_tlsv(20);
  printf("tlsv=%d tlsz=%d\n", get_tlsv(), get_tlsz());
  return 0;
}
EOF
"$RM_BIN/clang" --target=rm -O2 -fPIC $INC -w -c "$D/libgd.c" -o "$D/libgd.o" 2>"$D/libgd.cc.err" \
  || { bad "libgd.c 编译失败"; head -3 "$D/libgd.cc.err"; }
"$RM_BIN/ld.lld" -m elf64rm -shared -o "$D/libgd.so" "$D/libgd.o" 2>"$D/libgd.ld.err" \
  || { bad "libgd.so 链接失败"; head -5 "$D/libgd.ld.err"; }
"$RM_BIN/clang" --target=rm -O2 -fPIC $INC -w -c "$D/usegd.c" -o "$D/usegd.o" 2>"$D/usegd.cc.err" \
  || { bad "usegd.c 编译失败"; head -3 "$D/usegd.cc.err"; }
"$RM_BIN/ld.lld" -m elf64rm -o "$D/usegd.elf" -dynamic-linker "$LIBC" $LINK "$D/usegd.o" "$D/libgd.so" $TAIL \
  2>"$D/usegd.ld.err" || { bad "usegd.elf 链接失败"; head -5 "$D/usegd.ld.err"; }
out=$("$RMSIM" --elf "$D/usegd.elf" --syscall 2>&1)
[ "$out" = "$(printf 'tlsv=5\ntlsv=20 tlsz=21')" ] && ok "共享库里的动态 TLS（GD + __tls_get_addr）" \
  || { bad "共享库 GD TLS 输出不符"; echo "    实际: $out"; }

# 共享库里的 initial-exec：GOT 槽 = TP 偏移，由 ldso 的 REL_TPOFF 填。
"$RM_BIN/clang" --target=rm -O2 -fPIC -ftls-model=initial-exec $INC -w -c "$D/libgd.c" -o "$D/libgd_ie.o" 2>"$D/libgd_ie.cc.err" \
  || { bad "libgd.c(IE) 编译失败"; head -3 "$D/libgd_ie.cc.err"; }
"$RM_BIN/ld.lld" -m elf64rm -shared -o "$D/libgd_ie.so" "$D/libgd_ie.o" 2>"$D/libgd_ie.ld.err" \
  || { bad "libgd_ie.so 链接失败"; head -5 "$D/libgd_ie.ld.err"; }
"$RM_BIN/ld.lld" -m elf64rm -o "$D/usegd_ie.elf" -dynamic-linker "$LIBC" $LINK "$D/usegd.o" "$D/libgd_ie.so" $TAIL \
  2>"$D/usegd_ie.ld.err" || { bad "usegd_ie.elf 链接失败"; head -5 "$D/usegd_ie.ld.err"; }
out=$("$RMSIM" --elf "$D/usegd_ie.elf" --syscall 2>&1)
[ "$out" = "$(printf 'tlsv=5\ntlsv=20 tlsz=21')" ] && ok "共享库里的 initial-exec（GOT TP 偏移 + REL_TPOFF）" \
  || { bad "共享库 IE TLS 输出不符"; echo "    实际: $out"; }

echo
if [ "$fail" = 0 ]; then
  echo "==== DYNAMIC: PASS ===="
else
  echo "==== DYNAMIC: FAIL ===="
fi
exit "$fail"
