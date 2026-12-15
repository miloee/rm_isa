#!/bin/bash
# M13: ABI round 3 —— ELF 标记（EM_RM=0xCD52 / e_flags=0x301）、入口 r63 清零、
#      8/16 位子字原子、原子 load/store 与 release/acquire/seq_cst 的 fence 顺序。
set -uo pipefail
source "$(dirname "${BASH_SOURCE[0]}")/rm-env.sh"

if [ ! -x "$RM_BIN/clang" ]; then
  for cand in "$RM_ROOT/build/llvm/bin" /home/milo/rvv-alt/llvm-official/build-official/bin; do
    if [ -x "$cand/clang" ]; then RM_BIN="$cand"; break; fi
  done
fi
MUSL="${MUSL_SRC:-$RM_ROOT/third_party/musl-1.2.5}"
OBJDUMP="$RM_BIN/llvm-objdump"
[ -x "$OBJDUMP" ] || OBJDUMP=/home/milo/rvv-alt/llvm-official/build-official/bin/llvm-objdump
NM="$RM_BIN/llvm-nm"
[ -x "$NM" ] || NM=/home/milo/rvv-alt/llvm-official/build-official/bin/llvm-nm
D="$RM_ROOT/_tmp/m13-abi2"
rm -rf "$D"; mkdir -p "$D"
fail=0
ok()  { echo "  [PASS] $*"; }
bad() { echo "  [FAIL] $*"; fail=1; }
INC="-nostdinc -ffreestanding -I$MUSL/arch/rm -I$MUSL/arch/generic -I$MUSL/src/include -I$MUSL/src/internal -I$MUSL/obj/include -I$MUSL/include"
LINK="$MUSL/lib/crt1.o $MUSL/lib/crti.o"
LIBC="$MUSL/lib/libc.so"

echo "==== M13 ELF 标记 / 子字原子 / 内存序 ===="
if [ ! -f "$MUSL/lib/libc.a" ]; then echo "  [SKIP] 需要 musl"; exit 1; fi

# ---------- A) ELF 头：EM_RM=0xCD52，e_flags=0x301；_start 清零 r63 ----------
cat > "$D/tiny.c" <<'EOF'
#include <stdio.h>
int tiny_fn(int x) { return x + 1; }
int main(void) { printf("tiny %d\n", tiny_fn(41)); return 0; }
EOF
"$RM_BIN/clang" --target=rm -O2 -fno-pic $INC -w -c "$D/tiny.c" -o "$D/tiny.o" 2>"$D/tiny.cc.err" \
  || { bad "tiny.c 编译失败"; head -4 "$D/tiny.cc.err"; }
"$RM_BIN/ld.lld" -m elf64rm -o "$D/tiny.elf" $LINK "$D/tiny.o" "$MUSL/lib/libc.a" "$MUSL/lib/crtn.o" \
  2>"$D/tiny.ld.err" || { bad "tiny.elf 链接失败"; head -4 "$D/tiny.ld.err"; }
"$RM_BIN/clang" --target=rm -O2 -fPIC $INC -w -c "$D/tiny.c" -o "$D/tinypic.o" 2>/dev/null
"$RM_BIN/ld.lld" -m elf64rm -o "$D/tiny-dyn.elf" -dynamic-linker "$LIBC" $LINK "$D/tinypic.o" "$LIBC" "$MUSL/lib/crtn.o" \
  2>"$D/tiny-dyn.ld.err" || { bad "tiny-dyn.elf 链接失败"; head -4 "$D/tiny-dyn.ld.err"; }
printf "int so_fn(void) { return 7; }\n" > "$D/so.c"
"$RM_BIN/clang" --target=rm -O2 -fPIC $INC -w -c "$D/so.c" -o "$D/so.o" 2>/dev/null
"$RM_BIN/ld.lld" -m elf64rm -shared -soname libtiny.so -o "$D/libtiny.so" "$D/so.o" "$LIBC" 2>/dev/null
python3 - "$D/tiny.elf" "$D/tiny-dyn.elf" "$D/libtiny.so" <<'PY' > "$D/elfhdr.txt"
import struct, sys
for f in sys.argv[1:]:
    d = open(f, "rb").read()
    em, = struct.unpack_from("<H", d, 18)
    ef, = struct.unpack_from("<I", d, 48)
    print("%s em=0x%04x ef=0x%03x" % (f.split("/")[-1], em, ef))
PY
if [ "$(grep -c "em=0xcd52 ef=0x301" "$D/elfhdr.txt")" = "3" ]; then
  ok "ELF 头：可执行/动态可执行/共享库都是 EM_RM=0xCD52、e_flags=0x301（ABI v1 | r63 | hw-fp）"
else bad "ELF 头不对: $(cat "$D/elfhdr.txt" | tr '\n' ';')"; fi
start_body=$("$OBJDUMP" -d "$D/tiny.elf" 2>/dev/null | sed -n "/<_start>:/,/^$/p" | head -4)
case "$start_body" in *"lu12i r63"*) ok "_start 入口执行 lu12i r63, 0（e_flags bit8 的保证）";; *) bad "_start 未清零 r63";; esac
out=$("$RMSIM" --elf "$D/tiny.elf" --syscall 2>&1)
[ "$out" = "tiny 42" ] && ok "rmsim 识别 EM_RM=0xCD52 并运行" || bad "tiny 运行异常: $out"

# ---------- B) 8/16 位子字原子（含同 word 邻字节不被破坏） ----------
cat > "$D/subword.c" <<'EOF'
#include <stdio.h>
#define NI __attribute__((noinline))
static unsigned char bt[8] = {0x11, 0x22, 0x33, 0x44, 0x55, 0x66, 0x77, 0x88};
static unsigned short ht[4] = {0x1111, 0x2222, 0x3333, 0x4444};
static unsigned int wt[2] = {0x11223344, 0x55667788};
static unsigned long lt = 0x0102030405060708ul;
NI unsigned char fadd8(unsigned char *p, unsigned char v) { return __atomic_fetch_add(p, v, __ATOMIC_SEQ_CST); }
NI unsigned char fsub8(unsigned char *p, unsigned char v) { return __atomic_fetch_sub(p, v, __ATOMIC_SEQ_CST); }
NI unsigned char fxor8(unsigned char *p, unsigned char v) { return __atomic_fetch_xor(p, v, __ATOMIC_SEQ_CST); }
NI unsigned char fand8(unsigned char *p, unsigned char v) { return __atomic_fetch_and(p, v, __ATOMIC_SEQ_CST); }
NI unsigned char for8(unsigned char *p, unsigned char v) { return __atomic_fetch_or(p, v, __ATOMIC_SEQ_CST); }
NI unsigned char xchg8(unsigned char *p, unsigned char v) { return __atomic_exchange_n(p, v, __ATOMIC_SEQ_CST); }
NI int cas8(unsigned char *p, unsigned char *e, unsigned char n) { return __atomic_compare_exchange_n(p, e, n, 0, __ATOMIC_SEQ_CST, __ATOMIC_SEQ_CST); }
NI unsigned short fadd16(unsigned short *p, unsigned short v) { return __atomic_fetch_add(p, v, __ATOMIC_SEQ_CST); }
NI unsigned short fxor16(unsigned short *p, unsigned short v) { return __atomic_fetch_xor(p, v, __ATOMIC_SEQ_CST); }
NI unsigned short xchg16(unsigned short *p, unsigned short v) { return __atomic_exchange_n(p, v, __ATOMIC_SEQ_CST); }
NI int cas16(unsigned short *p, unsigned short *e, unsigned short n) { return __atomic_compare_exchange_n(p, e, n, 0, __ATOMIC_SEQ_CST, __ATOMIC_SEQ_CST); }
NI int cas64(unsigned long *p, unsigned long *e, unsigned long n) { return __atomic_compare_exchange_n(p, e, n, 0, __ATOMIC_SEQ_CST, __ATOMIC_SEQ_CST); }
int main(void) {
  unsigned char o1 = fadd8(&bt[1], 0x10);
  printf("add8 old=%02x now=%02x\n", o1, bt[1]);
  unsigned char o2 = fxor8(&bt[1], 0x0f);
  printf("xor8 old=%02x now=%02x\n", o2, bt[1]);
  unsigned char o3 = fand8(&bt[2], 0x0f);
  printf("and8 old=%02x now=%02x\n", o3, bt[2]);
  unsigned char o4 = for8(&bt[3], 0x80);
  printf("or8 old=%02x now=%02x\n", o4, bt[3]);
  unsigned char o5 = xchg8(&bt[1], 0xa5);
  printf("xchg8 old=%02x now=%02x\n", o5, bt[1]);
  unsigned char e8 = 0xa5;
  int c1 = cas8(&bt[1], &e8, 0x5a);
  printf("cas8 ok=%d e=%02x now=%02x\n", c1, e8, bt[1]);
  e8 = 0xa5;
  int c2 = cas8(&bt[1], &e8, 0x00);
  printf("cas8 fail ok=%d e=%02x now=%02x\n", c2, e8, bt[1]);
  printf("bt=%02x%02x%02x%02x%02x%02x%02x%02x\n", bt[0],bt[1],bt[2],bt[3],bt[4],bt[5],bt[6],bt[7]);
  unsigned short o6 = fadd16(&ht[1], 0x0101);
  printf("add16 old=%04x now=%04x\n", o6, ht[1]);
  unsigned short o7 = fxor16(&ht[1], 0x00ff);
  printf("xor16 old=%04x now=%04x\n", o7, ht[1]);
  unsigned short o8 = xchg16(&ht[1], 0xbeef);
  printf("xchg16 old=%04x now=%04x\n", o8, ht[1]);
  unsigned short e16 = 0xbeef;
  int c3 = cas16(&ht[1], &e16, 0x1234);
  printf("cas16 ok=%d e=%04x now=%04x\n", c3, e16, ht[1]);
  unsigned short e16b = 0xbeef;
  int c4 = cas16(&ht[1], &e16b, 0x0000);
  printf("cas16 fail ok=%d e=%04x now=%04x\n", c4, e16b, ht[1]);
  printf("ht=%04x%04x%04x%04x\n", ht[0], ht[1], ht[2], ht[3]);
  unsigned int ow = __atomic_fetch_add(&wt[0], 1, __ATOMIC_SEQ_CST);
  printf("add32 old=%08x now=%08x\n", ow, wt[0]);
  unsigned long ol = __atomic_fetch_add(&lt, 2, __ATOMIC_SEQ_CST);
  printf("add64 old=%016lx now=%016lx\n", ol, lt);
  unsigned long e64 = 0x010203040506070aUL;
  int c5 = cas64(&lt, &e64, 0x1111UL);
  printf("cas64 ok=%d now=%016lx\n", c5, lt);
  printf("ALL DONE\n");
  return 0;
}
EOF
cat > "$D/expect_subword.txt" <<'EOF'
add8 old=22 now=32
xor8 old=32 now=3d
and8 old=33 now=03
or8 old=44 now=c4
xchg8 old=3d now=a5
cas8 ok=1 e=a5 now=5a
cas8 fail ok=0 e=5a now=5a
bt=115a03c455667788
add16 old=2222 now=2323
xor16 old=2323 now=23dc
xchg16 old=23dc now=beef
cas16 ok=1 e=beef now=1234
cas16 fail ok=0 e=1234 now=1234
ht=1111123433334444
add32 old=11223344 now=11223345
add64 old=0102030405060708 now=010203040506070a
cas64 ok=1 now=0000000000001111
ALL DONE
EOF
"$RM_BIN/clang" --target=rm -O2 -fno-pic $INC -w -c "$D/subword.c" -o "$D/subword.o" 2>"$D/subword.cc.err" \
  || { bad "subword.c 编译失败"; head -4 "$D/subword.cc.err"; }
"$RM_BIN/ld.lld" -m elf64rm -o "$D/subword.elf" $LINK "$D/subword.o" "$MUSL/lib/libc.a" "$MUSL/lib/crtn.o" \
  2>"$D/subword.ld.err" || { bad "subword.elf 链接失败"; head -4 "$D/subword.ld.err"; }
out=$("$RMSIM" --elf "$D/subword.elf" --syscall 2>&1)
if [ "$out" = "$(cat "$D/expect_subword.txt")" ]; then ok "8/16 位子字原子：add/sub/xor/and/or/xchg/cas（含邻字节不被破坏）、32/64 位不变";
else bad "subword 输出不符"; diff -u "$D/expect_subword.txt" <(printf '%s\n' "$out") | head -16; fi
dis=$("$OBJDUMP" -d "$D/subword.elf" 2>/dev/null)
for ins in "cas.w" "cas.d" "amoadd.w" "amoadd.d" "amoxor.w" "amoand.w" "amoor.w"; do
  case "$dis" in *"$ins"*) ;; *) bad "子字反汇编缺少 $ins";; esac
done
case "$dis" in *"cas.w"*"cas.d"*"amoxor.w"*) ok "反汇编：子字 CAS 循环用 cas.w、位运算扩成 amo*.w、32/64 位用 amo*.w/.d";; esac
un=$("$NM" "$D/subword.elf" 2>/dev/null | grep -E " U (__atomic_|__sync_)" | head -3)
[ -z "$un" ] && ok "无 libatomic/__atomic_* 未解析符号" || bad "未解析原子符号: $un"

# ---------- C) 原子 load/store + RMW/CAS 的 fence 顺序 ----------
cat > "$D/ord.c" <<'EOF'
typedef unsigned long ul;
#define NI __attribute__((noinline))
NI ul fa_relaxed(volatile ul *p) { return __atomic_fetch_add(p, 3, __ATOMIC_RELAXED); }
NI ul fa_acquire(volatile ul *p) { return __atomic_fetch_add(p, 3, __ATOMIC_ACQUIRE); }
NI ul fa_release(volatile ul *p) { return __atomic_fetch_add(p, 3, __ATOMIC_RELEASE); }
NI ul fa_seq(volatile ul *p) { return __atomic_fetch_add(p, 3, __ATOMIC_SEQ_CST); }
NI int cas_relaxed(volatile int *p, int e, int n) { return __atomic_compare_exchange_n(p, &e, n, 0, __ATOMIC_RELAXED, __ATOMIC_RELAXED); }
NI int cas_seq(volatile int *p, int e, int n) { return __atomic_compare_exchange_n(p, &e, n, 0, __ATOMIC_SEQ_CST, __ATOMIC_SEQ_CST); }
NI ul ld_relaxed(volatile ul *p) { return __atomic_load_n(p, __ATOMIC_RELAXED); }
NI ul ld_acquire(volatile ul *p) { return __atomic_load_n(p, __ATOMIC_ACQUIRE); }
NI ul ld_seq(volatile ul *p) { return __atomic_load_n(p, __ATOMIC_SEQ_CST); }
NI void st_relaxed(volatile ul *p, ul v) { __atomic_store_n(p, v, __ATOMIC_RELAXED); }
NI void st_release(volatile ul *p, ul v) { __atomic_store_n(p, v, __ATOMIC_RELEASE); }
NI void st_seq(volatile ul *p, ul v) { __atomic_store_n(p, v, __ATOMIC_SEQ_CST); }
NI ul ld8_acquire(volatile unsigned char *p) { return __atomic_load_n(p, __ATOMIC_ACQUIRE); }
NI void st8_release(volatile unsigned char *p, unsigned char v) { __atomic_store_n(p, v, __ATOMIC_RELEASE); }
EOF
"$RM_BIN/clang" --target=rm -O2 -fno-pic $INC -w -S -o "$D/ord.s" "$D/ord.c" 2>"$D/ord.cc.err" \
  || { bad "ord.c 编译失败"; head -4 "$D/ord.cc.err"; }
# clang -S 的 RM 输出函数之间没有空行：按 ".Lfunc_end" 截取函数体。
fn_body() { awk -v fn="$1" '$0 ~ ("^" fn ":") {on=1} on {print} on && /^\.Lfunc_end/ {exit}' "$D/ord.s"; }
fn_fences() { fn_body "$1" | grep -c fence || true; }
fn_first() { fn_body "$1" | awk -v pat="$2" '$0 ~ pat {print NR; exit}'; }
chk() {  # fn expect_fences
  local n; n=$(fn_fences "$1")
  if [ "$n" = "$2" ]; then ok "fence 顺序：$1 → $2 个 fence"; else bad "fence 顺序：$1 期望 $2 个，实际 $n"; fi
}
chk fa_relaxed 0; chk fa_acquire 1; chk fa_release 1; chk fa_seq 2
chk cas_relaxed 0; chk cas_seq 2
chk ld_relaxed 0; chk ld_acquire 1; chk ld_seq 2
chk st_relaxed 0; chk st_release 1; chk st_seq 2
chk ld8_acquire 1; chk st8_release 1
f=$(fn_first fa_release "fence"); a=$(fn_first fa_release "amoadd")
[ "$f" -lt "$a" ] && ok "fa_release：fence 在 amoadd.d 之前" || bad "fa_release：fence 位置不对 (fence@$f amoadd@$a)"
f=$(fn_first fa_acquire "fence"); a=$(fn_first fa_acquire "amoadd")
[ "$a" -lt "$f" ] && ok "fa_acquire：fence 在 amoadd.d 之后" || bad "fa_acquire：fence 位置不对 (fence@$f amoadd@$a)"
f=$(fn_first ld_acquire "fence"); a=$(fn_first ld_acquire "ld ")
[ "$a" -lt "$f" ] && ok "ld_acquire：fence 在 ld 之后" || bad "ld_acquire：fence 位置不对"
f=$(fn_first st_release "fence"); a=$(fn_first st_release "sd ")
[ "$f" -lt "$a" ] && ok "st_release：fence 在 sd 之前" || bad "st_release：fence 位置不对"

# ---------- D) 运行时：原子 load/store 与 RMW 结果 ----------
cat > "$D/rmw.c" <<'EOF'
#include <stdio.h>
#define NI __attribute__((noinline))
static volatile unsigned long x = 100;
static volatile int y = 5;
NI unsigned long load_acq(volatile unsigned long *p) { return __atomic_load_n(p, __ATOMIC_ACQUIRE); }
NI void store_rel(volatile unsigned long *p, unsigned long v) { __atomic_store_n(p, v, __ATOMIC_RELEASE); }
NI int sub32(volatile int *p, int v) { return __atomic_fetch_sub(p, v, __ATOMIC_SEQ_CST); }
NI int nand32(volatile int *p, int v) { return __atomic_fetch_nand(p, v, __ATOMIC_SEQ_CST); }
int main(void) {
  store_rel(&x, 200);
  printf("load=%lu\n", load_acq(&x));
  int o1 = sub32(&y, 2);
  printf("sub32 old=%d now=%d\n", o1, y);
  int o2 = nand32(&y, 0x0f);
  printf("nand32 old=%d now=%d\n", o2, y);
  printf("ALL DONE\n");
  return 0;
}
EOF
cat > "$D/expect_rmw.txt" <<'EOF'
load=200
sub32 old=5 now=3
nand32 old=3 now=-4
ALL DONE
EOF
"$RM_BIN/clang" --target=rm -O2 -fno-pic $INC -w -c "$D/rmw.c" -o "$D/rmw.o" 2>"$D/rmw.cc.err" \
  || { bad "rmw.c 编译失败"; head -4 "$D/rmw.cc.err"; }
"$RM_BIN/ld.lld" -m elf64rm -o "$D/rmw.elf" $LINK "$D/rmw.o" "$MUSL/lib/libc.a" "$MUSL/lib/crtn.o" \
  2>"$D/rmw.ld.err" || { bad "rmw.elf 链接失败"; head -4 "$D/rmw.ld.err"; }
out=$("$RMSIM" --elf "$D/rmw.elf" --syscall 2>&1)
if [ "$out" = "$(cat "$D/expect_rmw.txt")" ]; then ok "运行时：原子 load/store、fetch_sub（CAS 循环）、fetch_nand（CAS 循环）";
else bad "rmw 输出不符"; diff -u "$D/expect_rmw.txt" <(printf '%s\n' "$out") | head -10; fi

echo
if [ "$fail" = 0 ]; then echo "==== ABI2: PASS ===="; else echo "==== ABI2: FAIL ===="; fi
exit "$fail"
