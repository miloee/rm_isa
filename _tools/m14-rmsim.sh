#!/bin/bash
# M14: rmsim 用户态收尾 —— 每线程信号掩码、虚拟时钟与 futex 超时、clone3、robust mutex。
set -uo pipefail
source "$(dirname "${BASH_SOURCE[0]}")/rm-env.sh"

if [ ! -x "$RM_BIN/clang" ]; then
  for cand in "$RM_ROOT/build/llvm/bin" /home/milo/rvv-alt/llvm-official/build-official/bin; do
    if [ -x "$cand/clang" ]; then RM_BIN="$cand"; break; fi
  done
fi
MUSL="${MUSL_SRC:-$RM_ROOT/third_party/musl-1.2.5}"
D="$RM_ROOT/_tmp/m14-rmsim"
rm -rf "$D"; mkdir -p "$D"
fail=0
ok()  { echo "  [PASS] $*"; }
bad() { echo "  [FAIL] $*"; fail=1; }
INC="-nostdinc -ffreestanding -I$MUSL/arch/rm -I$MUSL/arch/generic -I$MUSL/src/include -I$MUSL/src/internal -I$MUSL/obj/include -I$MUSL/include"
LINK="$MUSL/lib/crt1.o $MUSL/lib/crti.o"
echo "==== M14 rmsim 线程/信号/时钟/robust ===="
if [ ! -f "$MUSL/lib/libc.a" ]; then echo "  [SKIP] 需要 musl"; exit 1; fi
build_run() {  # name, extra .s files..., expect file
  local n=$1; shift
  local extra=""
  while [ $# -gt 1 ]; do extra="$extra $1"; shift; done
  local exp=$1
  "$RM_BIN/clang" --target=rm -O2 -fno-pic $INC -w -c "$D/$n.c" -o "$D/$n.o" 2>"$D/$n.cc.err" \
    || { bad "$n.c 编译失败"; head -4 "$D/$n.cc.err"; return 1; }
  for s in $extra; do
    "$RM_BIN/clang" --target=rm -O2 -fno-pic -c "$D/$s.s" -o "$D/$s.o" 2>"$D/$s.as.err" \
      || { bad "$s.s 汇编失败"; head -4 "$D/$s.as.err"; return 1; }
  done
  "$RM_BIN/ld.lld" -m elf64rm -o "$D/$n.elf" $LINK "$D/$n.o" $(for s in $extra; do echo "$D/$s.o"; done) "$MUSL/lib/libc.a" "$MUSL/lib/crtn.o" \
    2>"$D/$n.ld.err" || { bad "$n.elf 链接失败"; head -4 "$D/$n.ld.err"; return 1; }
  local out; out=$(timeout 30 "$RMSIM" --elf "$D/$n.elf" --syscall 2>&1)
  if [ "$out" = "$(cat "$exp")" ]; then ok "$n: 输出符合预期";
  else bad "$n 输出不符"; diff -u "$exp" <(printf '%s\n' "$out") | head -14; fi
}

# ---------- A) 每线程信号掩码 ----------
cat > "$D/threadmask.c" <<'EOF'
#include <stdio.h>
#include <signal.h>
#include <pthread.h>
#include <sched.h>
static volatile int hits;
static volatile int go, started;
static sigset_t usr1;
static void h(int sig) { (void)sig; hits++; }
static void *worker(void *arg) {
  (void)arg;
  pthread_sigmask(SIG_UNBLOCK, &usr1, 0);  /* 只解阻塞本线程 */
  raise(SIGUSR1);                          /* 在本线程投递 */
  return 0;
}
static void *worker2(void *arg) {
  (void)arg;
  pthread_sigmask(SIG_BLOCK, &usr1, 0);
  started = 1;
  while (!go) sched_yield();
  pthread_sigmask(SIG_UNBLOCK, &usr1, 0);  /* 解阻塞 → 投递 pending */
  return 0;
}
int main(void) {
  struct sigaction sa;
  sa.sa_handler = h; sa.sa_flags = 0; sigemptyset(&sa.sa_mask);
  sigaction(SIGUSR1, &sa, 0);
  sigemptyset(&usr1); sigaddset(&usr1, SIGUSR1);
  pthread_sigmask(SIG_BLOCK, &usr1, 0);
  raise(SIGUSR1);
  printf("main blocked hits=%d\n", hits);
  pthread_t t;
  pthread_create(&t, 0, worker, 0);
  pthread_join(t, 0);
  printf("after worker hits=%d\n", hits);
  pthread_sigmask(SIG_UNBLOCK, &usr1, 0);
  printf("after unblock hits=%d\n", hits);
  hits = 0;
  pthread_t t2;
  pthread_create(&t2, 0, worker2, 0);
  while (!started) sched_yield();
  pthread_kill(t2, SIGUSR1);               /* 发给阻塞它的线程 → 该线程 pending */
  sched_yield();
  printf("tkill pending hits=%d\n", hits);
  go = 1;
  pthread_join(t2, 0);
  printf("tkill after hits=%d\n", hits);
  return 0;
}
EOF
cat > "$D/expect_threadmask.txt" <<'EOF'
main blocked hits=0
after worker hits=1
after unblock hits=2
tkill pending hits=0
tkill after hits=1
EOF
build_run threadmask "$D/expect_threadmask.txt"

# ---------- B) 虚拟时钟 + futex 超时 ----------
cat > "$D/clock.c" <<'EOF'
#include <stdio.h>
#include <time.h>
#include <errno.h>
#include <pthread.h>
static pthread_mutex_t m = PTHREAD_MUTEX_INITIALIZER;
static pthread_cond_t cv = PTHREAD_COND_INITIALIZER;
static int woken;
static long ns_diff(struct timespec a, struct timespec b) {
  return (b.tv_sec - a.tv_sec) * 1000000000L + (b.tv_nsec - a.tv_nsec);
}
static void *signaler(void *arg) {
  (void)arg;
  struct timespec s = {0, 1000000};
  nanosleep(&s, 0);
  pthread_mutex_lock(&m);
  woken = 1;
  pthread_cond_signal(&cv);
  pthread_mutex_unlock(&m);
  return 0;
}
int main(void) {
  struct timespec t0, t1, sl = {0, 50000000};
  clock_gettime(CLOCK_MONOTONIC, &t0);
  nanosleep(&sl, 0);
  clock_gettime(CLOCK_MONOTONIC, &t1);
  printf("nsleep>=50ms %d\n", ns_diff(t0, t1) >= 50000000L ? 1 : 0);
  /* 无 signaler：cond_timedwait 应超时（ETIMEDOUT），虚拟时钟推进 */
  pthread_mutex_lock(&m);
  clock_gettime(CLOCK_REALTIME, &t0);
  struct timespec ts = t0;
  ts.tv_nsec += 30000000L;
  if (ts.tv_nsec >= 1000000000L) { ts.tv_sec++; ts.tv_nsec -= 1000000000L; }
  int r = pthread_cond_timedwait(&cv, &m, &ts);
  clock_gettime(CLOCK_REALTIME, &t1);
  pthread_mutex_unlock(&m);
  printf("timedwait timeout r=%d advance>=30ms %d\n", r,
         ns_diff(t0, t1) >= 30000000L ? 1 : 0);
  /* 有 signaler：被唤醒返回 0 */
  pthread_t t;
  pthread_mutex_lock(&m);
  pthread_create(&t, 0, signaler, 0);
  clock_gettime(CLOCK_REALTIME, &t0);
  ts = t0;
  ts.tv_nsec += 100000000L;
  if (ts.tv_nsec >= 1000000000L) { ts.tv_sec++; ts.tv_nsec -= 1000000000L; }
  int r2 = pthread_cond_timedwait(&cv, &m, &ts);
  pthread_mutex_unlock(&m);
  pthread_join(t, 0);
  printf("timedwait signaled r=%d woken=%d\n", r2, woken);
  return 0;
}
EOF
cat > "$D/expect_clock.txt" <<'EOF'
nsleep>=50ms 1
timedwait timeout r=110 advance>=30ms 1
timedwait signaled r=0 woken=1
EOF
build_run clock "$D/expect_clock.txt"

# ---------- C) clone3 ----------
cat > "$D/clone3_test.s" <<'EOF'
.text
.global clone3_test
.type clone3_test, %function
clone3_test:
  li r28, 435
  ecall
  bnez r21, 1f
  jal r16, child_fn
  li r28, 93
  li r21, 0
  ecall
1:
  jalr r0, r16, 0
EOF
cat > "$D/clone3.c" <<'EOF'
#include <stdio.h>
#include <sched.h>
struct clone_args {
  unsigned long long flags, pidfd, child_tid, parent_tid, exit_signal;
  unsigned long long stack, stack_size, tls, set_tid, set_tid_size, cgroup;
};
extern long clone3_test(void *args, long size);
static volatile int child_ran;
static volatile int ctid;
static unsigned char cstack[65536] __attribute__((aligned(16)));
void child_fn(void) { child_ran = 1; }
int main(void) {
  struct clone_args ca;
  unsigned char *p = (unsigned char *)&ca;
  for (unsigned long i = 0; i < sizeof ca; i++) p[i] = 0;
  ca.flags = 0x100UL | 0x10000UL | 0x200000UL;  /* CLONE_VM|CLONE_THREAD|CLONE_CHILD_CLEARTID */
  ca.child_tid = (unsigned long long)&ctid;
  ca.stack = (unsigned long long)cstack;
  ca.stack_size = sizeof cstack;
  long r = clone3_test(&ca, sizeof ca);
  while (!child_ran) sched_yield();
  while (ctid != 0) sched_yield();
  printf("clone3 tid_ok=%d ran=%d ctid=%d\n", r > 0 ? 1 : 0, child_ran, ctid);
  printf("clone3 badsize=%ld\n", clone3_test(&ca, 32));
  ca.stack = 0;
  printf("clone3 nostack=%ld\n", clone3_test(&ca, sizeof ca));
  return 0;
}
EOF
cat > "$D/expect_clone3.txt" <<'EOF'
clone3 tid_ok=1 ran=1 ctid=0
clone3 badsize=-22
clone3 nostack=-22
EOF
build_run clone3 clone3_test "$D/expect_clone3.txt"

# ---------- D) robust mutex（set_robust_list / get_robust_list + 所有者退出） ----------
cat > "$D/robust.c" <<'EOF'
#include <stdio.h>
#include <errno.h>
#include <pthread.h>
static pthread_mutex_t rm;
static void *owner(void *arg) {
  (void)arg;
  pthread_mutex_lock(&rm);
  return 0;  /* 持锁退出，不解锁 */
}
int main(void) {
  pthread_mutexattr_t a;
  pthread_mutexattr_init(&a);
  int sr = pthread_mutexattr_setrobust(&a, PTHREAD_MUTEX_ROBUST);
  pthread_mutex_init(&rm, &a);
  printf("setrobust=%d\n", sr);
  pthread_t t;
  pthread_create(&t, 0, owner, 0);
  pthread_join(t, 0);
  int r = pthread_mutex_lock(&rm);
  printf("lock=%d ownerdead=%d\n", r, r == EOWNERDEAD ? 1 : 0);
  int c = pthread_mutex_consistent(&rm);
  int u = pthread_mutex_unlock(&rm);
  printf("consistent=%d unlock=%d\n", c, u);
  return 0;
}
EOF
cat > "$D/expect_robust.txt" <<'EOF'
setrobust=0
lock=130 ownerdead=1
consistent=0 unlock=0
EOF
build_run robust "$D/expect_robust.txt"

echo
if [ "$fail" = 0 ]; then echo "==== RMSIM2: PASS ===="; else echo "==== RMSIM2: FAIL ===="; fi
exit "$fail"
