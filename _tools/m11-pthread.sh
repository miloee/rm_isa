#!/bin/bash
# M11: 多线程（pthread）—— rmsim 的 clone + futex + 协作式调度。
# 覆盖：pthread_create/join、mutex 计数、condvar 生产者/消费者、barrier、
#       detached + sched_yield、pthread_once、pthread_self/equal、pthread_exit。
set -uo pipefail
source "$(dirname "${BASH_SOURCE[0]}")/rm-env.sh"

if [ ! -x "$RM_BIN/clang" ]; then
  for cand in "$RM_ROOT/build/llvm/bin" /home/milo/rvv-alt/llvm-official/build-official/bin; do
    if [ -x "$cand/clang" ]; then RM_BIN="$cand"; break; fi
  done
fi
MUSL="${MUSL_SRC:-$RM_ROOT/third_party/musl-1.2.5}"
D="$RM_ROOT/_tmp/m11-pthread"
rm -rf "$D"; mkdir -p "$D"

fail=0
ok()  { echo "  [PASS] $*"; }
bad() { echo "  [FAIL] $*"; fail=1; }

echo "==== M11 多线程（pthread）===="
if [ ! -f "$MUSL/lib/libc.a" ]; then
  echo "  [SKIP] 需要 musl（先跑 bash _tools/m7-musl-static.sh --rebuild）"
  exit 1
fi
LIBC="$MUSL/lib/libc.so"
INC="-nostdinc -ffreestanding -I$MUSL/arch/rm -I$MUSL/arch/generic -I$MUSL/src/include -I$MUSL/src/internal -I$MUSL/obj/include -I$MUSL/include"
LINK="$MUSL/lib/crt0.o $MUSL/lib/crt1.o $MUSL/lib/crti.o"
LINK="$MUSL/lib/crt1.o $MUSL/lib/crti.o"

# ---- A: 两个线程 + mutex 计数 + join 返回值 ----
cat > "$D/th1.c" <<'EOF'
#include <stdio.h>
#include <pthread.h>
#include <unistd.h>

static int counter;
static int results[2];
static int done_count;
static pthread_mutex_t mtx = PTHREAD_MUTEX_INITIALIZER;

static void *worker(void *arg) {
  int id = (int)(long)arg;
  for (int i = 0; i < 200; i++) {
    pthread_mutex_lock(&mtx);
    counter++;
    pthread_mutex_unlock(&mtx);
  }
  results[id] = id * 10;
  done_count++;
  return (void *)(long)(id * 10);
}

int main(void) {
  pthread_t t0, t1;
  printf("create t0=%d\n", pthread_create(&t0, 0, worker, (void *)0));
  printf("create t1=%d\n", pthread_create(&t1, 0, worker, (void *)1));
  void *rv = 0;
  pthread_join(t0, &rv);
  printf("join t0 rv=%ld\n", (long)rv);
  pthread_join(t1, &rv);
  printf("join t1 rv=%ld\n", (long)rv);
  printf("counter=%d done=%d results=%d,%d\n", counter, done_count, results[0], results[1]);
  printf("ALL DONE\n");
  return 0;
}
EOF

cat > "$D/expect1.txt" <<'EOF'
create t0=0
create t1=0
join t0 rv=0
join t1 rv=10
counter=400 done=2 results=0,10
ALL DONE
EOF

"$RM_BIN/clang" --target=rm -O2 -fno-pic $INC -w -c "$D/th1.c" -o "$D/th1.o" 2>"$D/th1.cc.err" \
  || { bad "th1.c 编译失败"; head -3 "$D/th1.cc.err"; }
"$RM_BIN/ld.lld" -m elf64rm -o "$D/th1.elf" $LINK "$D/th1.o" "$MUSL/lib/libc.a" "$MUSL/lib/crtn.o" \
  2>"$D/th1.ld.err" || { bad "th1.elf 链接失败"; head -5 "$D/th1.ld.err"; }
out=$("$RMSIM" --elf "$D/th1.elf" --syscall 2>&1)
if [ "$out" = "$(cat "$D/expect1.txt")" ]; then ok "静态链接：pthread_create/join + mutex 计数（400 次）"
else bad "th1 输出不符"; diff -u "$D/expect1.txt" <(printf '%s\n' "$out") | head -12; fi

"$RM_BIN/clang" --target=rm -O2 -fPIC $INC -w -c "$D/th1.c" -o "$D/th1pic.o" 2>"$D/th1pic.cc.err" \
  || { bad "th1.c(-fPIC) 编译失败"; head -3 "$D/th1pic.cc.err"; }
"$RM_BIN/ld.lld" -m elf64rm -o "$D/th1-dyn.elf" -dynamic-linker "$LIBC" $LINK "$D/th1pic.o" "$LIBC" "$MUSL/lib/crtn.o" \
  2>"$D/th1-dyn.ld.err" || { bad "th1-dyn.elf 链接失败"; head -5 "$D/th1-dyn.ld.err"; }
out=$("$RMSIM" --elf "$D/th1-dyn.elf" --syscall 2>&1)
if [ "$out" = "$(cat "$D/expect1.txt")" ]; then ok "动态链接：同一组 pthread 用例（libc.so + ldso）"
else bad "th1-dyn 输出不符"; diff -u "$D/expect1.txt" <(printf '%s\n' "$out") | head -12; fi

# ---- B: condvar / barrier / detached / once / self / pthread_exit ----
cat > "$D/th2.c" <<'EOF'
#include <stdio.h>
#include <pthread.h>
#include <sched.h>
#include <unistd.h>

static pthread_mutex_t m = PTHREAD_MUTEX_INITIALIZER;
static pthread_cond_t cv = PTHREAD_COND_INITIALIZER;
static int ready, consumed;

static void *consumer(void *arg) {
  pthread_mutex_lock(&m);
  while (!ready) pthread_cond_wait(&cv, &m);
  int v = consumed;
  pthread_mutex_unlock(&m);
  printf("condvar got %d\n", v);
  return (void *)0;
}
static void *producer(void *arg) {
  pthread_mutex_lock(&m);
  consumed = 42;
  ready = 1;
  pthread_cond_signal(&cv);
  pthread_mutex_unlock(&m);
  return (void *)0;
}

static pthread_barrier_t bar;
static volatile int bar_arrived;
static void *bar_fn(void *arg) {
  pthread_barrier_wait(&bar);
  bar_arrived++;
  return 0;
}

static volatile int det_done;
static void *detached_fn(void *arg) { det_done = 1; return 0; }

static pthread_once_t once = PTHREAD_ONCE_INIT;
static int once_count;
static void once_fn(void) { once_count++; }
static void *once_thread(void *arg) { pthread_once(&once, once_fn); return 0; }

static pthread_t selfs[3];
static void *self_fn(void *arg) {
  selfs[(long)arg] = pthread_self();
  return 0;
}

static void *exit_fn(void *arg) { pthread_exit((void *)77); }

int main(void) {
  pthread_t c, p, d, b[3], o[3], s[3], e;
  printf("condvar setup\n");
  pthread_create(&c, 0, consumer, 0);
  pthread_create(&p, 0, producer, 0);
  pthread_join(c, 0);
  pthread_join(p, 0);

  pthread_barrier_init(&bar, 0, 3);
  for (long i = 0; i < 3; i++) pthread_create(&b[i], 0, bar_fn, (void *)i);
  for (long i = 0; i < 3; i++) pthread_join(b[i], 0);
  printf("barrier arrived=%d\n", bar_arrived);

  pthread_create(&d, 0, detached_fn, 0);
  pthread_detach(d);
  while (!det_done) sched_yield();
  printf("detached done=%d\n", det_done);

  for (long i = 0; i < 3; i++) pthread_create(&o[i], 0, once_thread, 0);
  for (long i = 0; i < 3; i++) pthread_join(o[i], 0);
  printf("once_count=%d\n", once_count);

  for (long i = 0; i < 3; i++) pthread_create(&s[i], 0, self_fn, (void *)i);
  for (long i = 0; i < 3; i++) pthread_join(s[i], 0);
  printf("self distinct=%d\n", !pthread_equal(selfs[0], selfs[1]) && !pthread_equal(selfs[1], selfs[2]) && !pthread_equal(selfs[0], selfs[2]));

  pthread_create(&e, 0, exit_fn, 0);
  void *rv = 0;
  pthread_join(e, &rv);
  printf("pthread_exit rv=%ld\n", (long)rv);
  printf("ALL DONE\n");
  return 0;
}
EOF

cat > "$D/expect2.txt" <<'EOF'
condvar setup
condvar got 42
barrier arrived=3
detached done=1
once_count=1
self distinct=1
pthread_exit rv=77
ALL DONE
EOF

"$RM_BIN/clang" --target=rm -O2 -fno-pic $INC -w -c "$D/th2.c" -o "$D/th2.o" 2>"$D/th2.cc.err" \
  || { bad "th2.c 编译失败"; head -3 "$D/th2.cc.err"; }
"$RM_BIN/ld.lld" -m elf64rm -o "$D/th2.elf" $LINK "$D/th2.o" "$MUSL/lib/libc.a" "$MUSL/lib/crtn.o" \
  2>"$D/th2.ld.err" || { bad "th2.elf 链接失败"; head -5 "$D/th2.ld.err"; }
out=$("$RMSIM" --elf "$D/th2.elf" --syscall 2>&1)
if [ "$out" = "$(cat "$D/expect2.txt")" ]; then ok "condvar / barrier / detached+sched_yield / pthread_once / pthread_self / pthread_exit"
else bad "th2 输出不符"; diff -u "$D/expect2.txt" <(printf '%s\n' "$out") | head -14; fi

echo
if [ "$fail" = 0 ]; then echo "==== PTHREAD: PASS ===="; else echo "==== PTHREAD: FAIL ===="; fi
exit "$fail"
