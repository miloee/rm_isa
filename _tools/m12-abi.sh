#!/bin/bash
# M12: 原子操作与聚合传参 ABI。
#   A) 32/64 位 atomicrmw -> amo*.w/.d；cmpxchg -> cas.w/cas.d；
#      __GCC_HAVE_SYNC_COMPARE_AND_SWAP_4/8（__sync_* 内联成 cmpxchg）；
#      _Atomic int 在 pthread 里做计数。
#   B) 结构体 ABI：<=16B 走 2 个寄存器（返回值 r21/r22），>16B 按引用 + sret；
#      变参里的结构体；libc 的 ldiv_t(16B) 返回值；栈上溢出参数。
set -uo pipefail
source "$(dirname "${BASH_SOURCE[0]}")/rm-env.sh"

if [ ! -x "$RM_BIN/clang" ]; then
  for cand in "$RM_ROOT/build/llvm/bin" /home/milo/rvv-alt/llvm-official/build-official/bin; do
    if [ -x "$cand/clang" ]; then RM_BIN="$cand"; break; fi
  done
fi
MUSL="${MUSL_SRC:-$RM_ROOT/third_party/musl-1.2.5}"
D="$RM_ROOT/_tmp/m12-abi"
rm -rf "$D"; mkdir -p "$D"
fail=0
ok()  { echo "  [PASS] $*"; }
bad() { echo "  [FAIL] $*"; fail=1; }
INC="-nostdinc -ffreestanding -I$MUSL/arch/rm -I$MUSL/arch/generic -I$MUSL/src/include -I$MUSL/src/internal -I$MUSL/obj/include -I$MUSL/include"
OBJDUMP="$RM_BIN/llvm-objdump"
[ -x "$OBJDUMP" ] || OBJDUMP=/home/milo/rvv-alt/llvm-official/build-official/bin/llvm-objdump
NM="$RM_BIN/llvm-nm"
[ -x "$NM" ] || NM=/home/milo/rvv-alt/llvm-official/build-official/bin/llvm-nm
LINK="$MUSL/lib/crt1.o $MUSL/lib/crti.o"
LIBC="$MUSL/lib/libc.so"

echo "==== M12 原子与聚合 ABI ===="
if [ ! -f "$MUSL/lib/libc.a" ]; then echo "  [SKIP] 需要 musl"; exit 1; fi

# ---------- A) 原子 ----------
cat > "$D/atom.c" <<'EOF'
#include <stdio.h>
#include <pthread.h>

/* 每个原子操作放进 noinline 小函数：避免 -O2 把整段序列常量折叠掉，
 * 这样反汇编里能看到对应的 amo*.w/.d、cas.w/.d 指令。 */
#define NI __attribute__((noinline))
static int ai = 10;
static int sbv = 8;
static long al = 100;
static int ac = 5;
static long alc = 50;
static int cnt;

NI int cas32(int *p, int *e, int n) {
  return __atomic_compare_exchange_n(p, e, n, 0, __ATOMIC_SEQ_CST, __ATOMIC_SEQ_CST);
}
NI int cas64(long *p, long *e, long n) {
  return __atomic_compare_exchange_n(p, e, n, 0, __ATOMIC_SEQ_CST, __ATOMIC_SEQ_CST);
}
NI int fadd32(int *p, int v) { return __atomic_fetch_add(p, v, __ATOMIC_SEQ_CST); }
NI long fadd64(long *p, long v) { return __atomic_fetch_add(p, v, __ATOMIC_SEQ_CST); }
NI int xchg32(int *p, int v) { return __atomic_exchange_n(p, v, __ATOMIC_SEQ_CST); }
NI int max32(int *p, int v) { return __atomic_fetch_max(p, v, __ATOMIC_SEQ_CST); }
NI int min32(int *p, int v) { return __atomic_fetch_min(p, v, __ATOMIC_SEQ_CST); }
NI int and32(int *p, int v) { return __atomic_fetch_and(p, v, __ATOMIC_SEQ_CST); }
NI int or32(int *p, int v) { return __atomic_fetch_or(p, v, __ATOMIC_SEQ_CST); }
NI int xor32(int *p, int v) { return __atomic_fetch_xor(p, v, __ATOMIC_SEQ_CST); }
NI int sync_bool(int o, int n) { return __sync_bool_compare_and_swap(&sbv, o, n); }
NI long sync_fadd(long v) { return __sync_fetch_and_add(&alc, v); }

static void *worker(void *arg) {
  for (int i = 0; i < 200; i++) __atomic_fetch_add(&cnt, 1, __ATOMIC_SEQ_CST);
  return 0;
}

int main(void) {
  int e = 10;
  int ok1 = cas32(&ai, &e, 20);
  printf("cas32 ok=%d ai=%d\n", ok1, ai);
  e = 10;
  int ok2 = cas32(&ai, &e, 30);
  printf("cas32 fail ok=%d e=%d ai=%d\n", ok2, e, ai);
  long el = 100;
  int ok3 = cas64(&al, &el, 200);
  printf("cas64 ok=%d al=%ld\n", ok3, al);
  long el2 = 200;
  int ok4 = cas64(&al, &el2, 300);
  printf("cas64b ok=%d al=%ld\n", ok4, al);
  int old32 = fadd32(&ai, 5);
  long old64 = fadd64(&al, 7);
  printf("fadd32 old=%d now=%d; fadd64 old=%ld now=%ld\n", old32, ai, old64, al);
  int oldx = xchg32(&ai, 1);
  int oldm = max32(&ai, 9);
  printf("xchg old=%d; max old=%d now=%d\n", oldx, oldm, ai);
  int oldand = and32(&ai, 5);
  printf("and old=%d now=%d\n", oldand, ai);
  int o = __atomic_fetch_add(&ac, 3, __ATOMIC_SEQ_CST);
  long lo = sync_fadd(4);
  int sb = sync_bool(8, 40);
  printf("atomic old=%d now=%d; sync old=%ld now=%ld; sync_bool=%d now=%d\n",
         o, (int)ac, lo, (long)alc, sb, sbv);
  int v = 0x0f;
  or32(&v, 0x30);
  xor32(&v, 0x03);
  min32(&v, 0x35);
  printf("bits=%x\n", v);
  pthread_t t0, t1;
  pthread_create(&t0, 0, worker, 0);
  pthread_create(&t1, 0, worker, 0);
  pthread_join(t0, 0);
  pthread_join(t1, 0);
  printf("pthread atomic cnt=%d\n", (int)cnt);
  printf("ALL DONE\n");
  return 0;
}
EOF
cat > "$D/expect_atom.txt" <<'EOF'
cas32 ok=1 ai=20
cas32 fail ok=0 e=20 ai=20
cas64 ok=1 al=200
cas64b ok=1 al=300
fadd32 old=20 now=25; fadd64 old=300 now=307
xchg old=25; max old=1 now=9
and old=9 now=1
atomic old=5 now=8; sync old=50 now=54; sync_bool=1 now=40
bits=35
pthread atomic cnt=400
ALL DONE
EOF
"$RM_BIN/clang" --target=rm -O2 -fno-pic $INC -w -c "$D/atom.c" -o "$D/atom.o" 2>"$D/atom.cc.err" \
  || { bad "atom.c 编译失败"; head -4 "$D/atom.cc.err"; }
"$RM_BIN/ld.lld" -m elf64rm -o "$D/atom.elf" $LINK "$D/atom.o" "$MUSL/lib/libc.a" "$MUSL/lib/crtn.o" \
  2>"$D/atom.ld.err" || { bad "atom.elf 链接失败"; head -5 "$D/atom.ld.err"; }
out=$("$RMSIM" --elf "$D/atom.elf" --syscall 2>&1)
if [ "$out" = "$(cat "$D/expect_atom.txt")" ]; then ok "原子操作：cas32/64、atomicrmw 32/64、__sync_*、pthread 原子计数";
else bad "atom 输出不符"; diff -u "$D/expect_atom.txt" <(printf '%s\n' "$out") | head -14; fi

# 反汇编检查：必须真的出现 AMO/CAS 指令（而不是 load/store 展开）
dis=$("$OBJDUMP" -d "$D/atom.elf" 2>/dev/null)
for ins in "cas.w" "cas.d" "amoadd.w" "amoadd.d" "amomax.w" "amoswap.w" "amoand.w" "amoor.w" "amoxor.w" "amomin.w"; do
  case "$dis" in *"$ins"*) ;; *) bad "反汇编缺少 $ins";; esac
done
case "$dis" in *"cas.w"*"cas.d"*"amoadd.w"*"amoadd.d"*) ok "反汇编：CAS/AMO 指令已下沉（cas.w/cas.d/amo*.w/.d）";; esac
un=$("$NM" "$D/atom.elf" 2>/dev/null | grep -E " U (__atomic_|__sync_|__aarch64)" | head -3)
if [ -z "$un" ]; then ok "无 libatomic/__atomic_* 未定义符号"; else bad "存在未解析的原子辅助符号: $un"; fi

# ---------- B) 结构体 ABI ----------
cat > "$D/struct.c" <<'EOF'
#include <stdio.h>
#include <stdarg.h>
#include <stdlib.h>

struct S8 { long a; };
struct S12 { int a, b, c; };
struct S16 { long a, b; };
struct S24 { long a, b, c; };
struct SD { double x, y; };
struct SMix { int a; char b; };

#define NI __attribute__((noinline))
NI struct S8 mk8(long a) { struct S8 s = { a }; return s; }
NI struct S16 mk16(long a, long b) { struct S16 s = { a, b }; return s; }
NI struct S24 mk24(long a, long b, long c) { struct S24 s = { a, b, c }; return s; }
NI struct SD mkd(double x, double y) { struct SD s = { x, y }; return s; }
NI struct SMix mkm(int a, char b) { struct SMix s = { a, b }; return s; }
NI struct S12 mk12(int a, int b, int c) { struct S12 s = { a, b, c }; return s; }

NI long sum8(struct S8 s, long k) { return s.a + k; }
NI long sum12(struct S12 s, long k) { return s.a + s.b + s.c + k; }
NI long sum16(struct S16 s, long k) { return s.a * 10 + s.b + k; }
NI long sum24(struct S24 s, long k) { return s.a + s.b * 2 + s.c * 3 + k; }
NI double sumd(struct SD s, double k) { return s.x + s.y * 2 + k; }
NI long summ(struct SMix s, long k) { return s.a + s.b + k; }
NI long add16ret(struct S16 x, struct S16 y) { struct S16 r; r.a = x.a + y.a; r.b = x.b + y.b; return r.a * 100 + r.b; }
NI long stackargs(long a, long b, long c, long d, long e, long f, long g, long h, struct S16 s, long k) {
  return a+b+c+d+e+f+g+h + s.a*100 + s.b*10 + k;
}
NI long stack24(long a, long b, long c, long d, long e, long f, long g, long h, struct S24 s) {
  return a+b+c+d+e+f+g+h + s.a*100 + s.b*10 + s.c;
}
NI long vsum16(int n, ...) {
  va_list ap; va_start(ap, n);
  long t = 0;
  for (int i = 0; i < n; i++) { struct S16 s = va_arg(ap, struct S16); t += s.a * 10 + s.b; }
  va_end(ap);
  return t;
}
NI long vsum24(int n, ...) {
  va_list ap; va_start(ap, n);
  long t = 0;
  for (int i = 0; i < n; i++) { struct S24 s = va_arg(ap, struct S24); t += s.a + s.b * 2 + s.c * 3; }
  va_end(ap);
  return t;
}

int main(void) {
  struct S8 s8 = mk8(7);
  struct S16 s16 = mk16(3, 4);
  struct S24 s24 = mk24(1, 2, 3);
  struct SD sd = mkd(1.5, 2.25);
  struct SMix sm = mkm(100, 7);
  struct S12 s12 = mk12(1, 2, 3);
  printf("s8=%ld\n", sum8(s8, 5));
  printf("s12=%ld\n", sum12(s12, 1000));
  printf("s16=%ld\n", sum16(s16, 100));
  printf("s24=%ld\n", sum24(s24, 1000));
  printf("sd=%.2f\n", sumd(sd, 10.0));
  printf("sm=%ld\n", summ(sm, 1000));
  printf("add16ret=%ld\n", add16ret(s16, mk16(10, 20)));
  printf("stack=%ld\n", stackargs(1,2,3,4,5,6,7,8, mk16(9, 10), 11));
  printf("stack24=%ld\n", stack24(1,2,3,4,5,6,7,8, mk24(9, 10, 11)));
  printf("vsum16=%ld\n", vsum16(2, s16, mk16(10, 20)));
  printf("vsum24=%ld\n", vsum24(2, s24, mk24(4, 5, 6)));
  ldiv_t q = ldiv(100, 7);
  printf("ldiv=%ld,%ld\n", q.quot, q.rem);
  long (*fp)(struct S16, long) = sum16;
  printf("fp=%ld\n", fp(s16, 1));
  printf("ALL DONE\n");
  return 0;
}
EOF
cat > "$D/expect_struct.txt" <<'EOF'
s8=12
s12=1006
s16=134
s24=1014
sd=16.00
sm=1107
add16ret=1324
stack=1047
stack24=1047
vsum16=154
vsum24=46
ldiv=14,2
fp=35
ALL DONE
EOF
"$RM_BIN/clang" --target=rm -O2 -fno-pic $INC -w -c "$D/struct.c" -o "$D/struct.o" 2>"$D/struct.cc.err" \
  || { bad "struct.c 编译失败"; head -4 "$D/struct.cc.err"; }
"$RM_BIN/ld.lld" -m elf64rm -o "$D/struct.elf" $LINK "$D/struct.o" "$MUSL/lib/libc.a" "$MUSL/lib/crtn.o" \
  2>"$D/struct.ld.err" || { bad "struct.elf 链接失败"; head -5 "$D/struct.ld.err"; }
out=$("$RMSIM" --elf "$D/struct.elf" --syscall 2>&1)
if [ "$out" = "$(cat "$D/expect_struct.txt")" ]; then ok "结构体 ABI：<=16B 寄存器传参/返回、>16B 按引用+sret、变参结构体、栈溢出、ldiv_t";
else bad "struct 输出不符"; diff -u "$D/expect_struct.txt" <(printf '%s\n' "$out") | head -18; fi

# 动态链接：同一组结构体用例（libc.so 的 ldiv 必须与新 ABI 一致）
"$RM_BIN/clang" --target=rm -O2 -fPIC $INC -w -c "$D/struct.c" -o "$D/structpic.o" 2>"$D/structpic.cc.err" \
  || { bad "struct.c(-fPIC) 编译失败"; head -4 "$D/structpic.cc.err"; }
"$RM_BIN/ld.lld" -m elf64rm -o "$D/struct-dyn.elf" -dynamic-linker "$LIBC" $LINK "$D/structpic.o" "$LIBC" "$MUSL/lib/crtn.o" \
  2>"$D/struct-dyn.ld.err" || { bad "struct-dyn.elf 链接失败"; head -5 "$D/struct-dyn.ld.err"; }
out=$("$RMSIM" --elf "$D/struct-dyn.elf" --syscall 2>&1)
if [ "$out" = "$(cat "$D/expect_struct.txt")" ]; then ok "动态链接：同一组结构体用例（含 libc.so 的 16B 结构体返回值 ldiv_t）";
else bad "struct-dyn 输出不符"; diff -u "$D/expect_struct.txt" <(printf '%s\n' "$out") | head -18; fi

# IR 检查：<=16B 聚合不进 byval/sret；>16B 才走 byval/sret
"$RM_BIN/clang" --target=rm -O2 -fno-pic $INC -w -S -emit-llvm -o "$D/struct.ll" "$D/struct.c" 2>/dev/null
if grep -q "define.*@sum16(i64 %s.coerce0, i64 %s.coerce1\|define.*@sum16(\[2 x i64\]" "$D/struct.ll" || grep -qE "define[^@]*@sum16\((i64|\[2 x i64\])" "$D/struct.ll"; then
  ok "IR：sum16(struct S16, long) 以 2 个寄存器值传参（无 byval）"
else bad "IR：sum16 未按寄存器传参"; grep -n "define.*@sum16" "$D/struct.ll" | head -2; fi
if grep -qE "define[^@]*@sum24\(ptr[^)]*byval" "$D/struct.ll" || grep -qE "define[^@]*@sum24\(ptr noundef byval" "$D/struct.ll"; then
  ok "IR：sum24(struct S24, long) 以 byval 指针传参"
else bad "IR：sum24 未按引用传参"; grep -n "define.*@sum24" "$D/struct.ll" | head -2; fi
if grep -qE "define[^@]*@mk16\(\[2 x i64\]|define[^@]*@mk16\(i64" "$D/struct.ll"; then
  ok "IR：mk16 返回 16B 聚合走寄存器（无 sret）"
else bad "IR：mk16 仍走 sret"; grep -n "define.*@mk16" "$D/struct.ll" | head -2; fi
if grep -qE "define[^@]*@mk24\(ptr[^)]*sret" "$D/struct.ll"; then
  ok "IR：mk24 返回 24B 聚合走 sret 隐藏指针"
else bad "IR：mk24 未走 sret"; grep -n "define.*@mk24" "$D/struct.ll" | head -2; fi

echo
if [ "$fail" = 0 ]; then echo "==== ABI/ATOMIC: PASS ===="; else echo "==== ABI/ATOMIC: FAIL ===="; fi
exit "$fail"
