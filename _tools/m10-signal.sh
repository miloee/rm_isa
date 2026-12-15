#!/bin/bash
# M10: 信号投递（rmsim 的用户态信号帧模拟）。
# 覆盖：signal / sigaction / SA_SIGINFO（siginfo + ucontext）、raise / tkill、
#       kill(getpid())、sigprocmask 屏蔽→pending→解除、嵌套信号、
#       sigsetjmp/siglongjmp 掩码恢复、SIG_IGN。
set -uo pipefail
source "$(dirname "${BASH_SOURCE[0]}")/rm-env.sh"

if [ ! -x "$RM_BIN/clang" ]; then
  for cand in "$RM_ROOT/build/llvm/bin" /home/milo/rvv-alt/llvm-official/build-official/bin; do
    if [ -x "$cand/clang" ]; then RM_BIN="$cand"; break; fi
  done
fi
MUSL="${MUSL_SRC:-$RM_ROOT/third_party/musl-1.2.5}"
D="$RM_ROOT/_tmp/m10-signal"
rm -rf "$D"; mkdir -p "$D"

fail=0
ok()  { echo "  [PASS] $*"; }
bad() { echo "  [FAIL] $*"; fail=1; }

echo "==== M10 信号投递（rmsim 用户态信号帧）===="
if [ ! -f "$MUSL/lib/libc.a" ]; then
  echo "  [SKIP] 需要 musl（先跑 bash _tools/m7-musl-static.sh --rebuild）"
  exit 1
fi
LIBC="$MUSL/lib/libc.so"
INC="-nostdinc -ffreestanding -I$MUSL/arch/rm -I$MUSL/arch/generic -I$MUSL/src/include -I$MUSL/src/internal -I$MUSL/obj/include -I$MUSL/include"
LINK="$MUSL/lib/crt1.o $MUSL/lib/crti.o"

cat > "$D/sig.c" <<'EOF'
#include <stdio.h>
#include <string.h>
#include <signal.h>
#include <setjmp.h>
#include <unistd.h>

static volatile int got1, got2, got3;

static void h_simple(int sig) { got1 = sig; }

static void h_info(int sig, siginfo_t *si, void *uc) {
  ucontext_t *u = (ucontext_t *)uc;
  got2 = sig;
  printf("siginfo: signo=%d code=%d\n", si->si_signo, si->si_code);
  printf("uctx: pc_nonzero=%d sp_gt=%d gregs_ok=%d\n",
         u->uc_mcontext.__pc != 0,
         u->uc_mcontext.__gregs[18] > 0x1000,
         u->uc_mcontext.__gregs[16] != 0);
}

static volatile int depth;
static void h_nested(int sig) {
  depth++;
  printf("nested in %d\n", depth);
  raise(SIGUSR2);
  printf("nested out %d\n", depth);
}

static sigjmp_buf jb;
static void h_jmp(int sig) { siglongjmp(jb, sig); }

int main(void) {
  struct sigaction sa;
  /* 1) simple handler via sigaction + raise */
  memset(&sa, 0, sizeof sa);
  sa.sa_handler = h_simple;
  sigemptyset(&sa.sa_mask);
  if (sigaction(SIGUSR1, &sa, 0) != 0) { printf("sigaction1 fail\n"); return 1; }
  raise(SIGUSR1);
  printf("simple got=%d\n", got1);

  /* 2) SA_SIGINFO + kill(getpid()) */
  memset(&sa, 0, sizeof sa);
  sa.sa_sigaction = h_info;
  sa.sa_flags = SA_SIGINFO;
  sigemptyset(&sa.sa_mask);
  sigaction(SIGUSR2, &sa, 0);
  if (kill(getpid(), SIGUSR2) != 0) { printf("kill fail\n"); return 1; }
  printf("info got=%d\n", got2);

  /* 3) block -> pending -> unblock */
  sigset_t set, old;
  sigemptyset(&set); sigaddset(&set, SIGUSR1);
  sigprocmask(SIG_BLOCK, &set, &old);
  got1 = 0;
  raise(SIGUSR1);
  printf("blocked got=%d\n", got1);
  sigprocmask(SIG_UNBLOCK, &set, 0);
  printf("unblocked got=%d\n", got1);
  sigprocmask(SIG_SETMASK, &old, 0);

  /* 4) nested: h_nested(SIGUSR1) raises SIGUSR2 (h_simple) */
  memset(&sa, 0, sizeof sa);
  sa.sa_handler = h_nested;
  sigemptyset(&sa.sa_mask);
  sigaction(SIGUSR1, &sa, 0);
  memset(&sa, 0, sizeof sa);
  sa.sa_handler = h_simple;
  sigemptyset(&sa.sa_mask);
  sigaction(SIGUSR2, &sa, 0);
  raise(SIGUSR1);
  printf("nested done depth=%d got2=%d\n", depth, got2);

  /* 5) sigsetjmp/siglongjmp escape + mask restore */
  memset(&sa, 0, sizeof sa);
  sa.sa_handler = h_jmp;
  sigemptyset(&sa.sa_mask);
  sigaction(SIGUSR1, &sa, 0);
  int v = sigsetjmp(jb, 1);
  if (v == 0) {
    printf("before longjmp\n");
    raise(SIGUSR1);
    printf("not reached\n");
  } else {
    printf("longjmp back=%d\n", v);
  }
  sigset_t cur;
  sigemptyset(&cur);
  sigprocmask(SIG_BLOCK, &set, &cur);
  printf("sigusr1_blocked_after_jmp=%d\n", sigismember(&cur, SIGUSR1));
  sigprocmask(SIG_SETMASK, &cur, 0);
  memset(&sa, 0, sizeof sa);
  sa.sa_handler = h_simple;
  sigemptyset(&sa.sa_mask);
  sigaction(SIGUSR1, &sa, 0);
  got1 = 0;
  raise(SIGUSR1);
  printf("after jmp got=%d\n", got1);

  /* 6) SIG_IGN */
  signal(SIGUSR2, SIG_IGN);
  got2 = 0;
  raise(SIGUSR2);
  printf("ign got2=%d\n", got2);

  printf("ALL DONE\n");
  return 0;
}
EOF

cat > "$D/expect.txt" <<'EOF'
simple got=10
siginfo: signo=12 code=0
uctx: pc_nonzero=1 sp_gt=1 gregs_ok=1
info got=12
blocked got=0
unblocked got=10
nested in 1
nested out 1
nested done depth=1 got2=12
before longjmp
longjmp back=10
sigusr1_blocked_after_jmp=0
after jmp got=10
ign got2=0
ALL DONE
EOF

# 1) 静态链接（libc.a）
"$RM_BIN/clang" --target=rm -O2 -fno-pic $INC -w -c "$D/sig.c" -o "$D/sig.o" 2>"$D/sig.cc.err" \
  || { bad "sig.c 编译失败"; head -3 "$D/sig.cc.err"; }
"$RM_BIN/ld.lld" -m elf64rm -o "$D/sig.elf" $LINK "$D/sig.o" "$MUSL/lib/libc.a" "$MUSL/lib/crtn.o" \
  2>"$D/sig.ld.err" || { bad "sig.elf 链接失败"; head -5 "$D/sig.ld.err"; }
out=$("$RMSIM" --elf "$D/sig.elf" --syscall 2>&1)
if [ "$out" = "$(cat "$D/expect.txt")" ]; then ok "静态链接：signal/sigaction/SA_SIGINFO/raise/sigprocmask/sigsetjmp"
else bad "静态链接信号测试输出不符"; diff -u "$D/expect.txt" <(printf '%s\n' "$out") | head -12; fi

# 2) 动态链接（libc.so + ldso）
"$RM_BIN/clang" --target=rm -O2 -fPIC $INC -w -c "$D/sig.c" -o "$D/sigpic.o" 2>"$D/sigpic.cc.err" \
  || { bad "sig.c(-fPIC) 编译失败"; head -3 "$D/sigpic.cc.err"; }
"$RM_BIN/ld.lld" -m elf64rm -o "$D/sig-dyn.elf" -dynamic-linker "$LIBC" $LINK "$D/sigpic.o" "$LIBC" "$MUSL/lib/crtn.o" \
  2>"$D/sig-dyn.ld.err" || { bad "sig-dyn.elf 链接失败"; head -5 "$D/sig-dyn.ld.err"; }
out=$("$RMSIM" --elf "$D/sig-dyn.elf" --syscall 2>&1)
if [ "$out" = "$(cat "$D/expect.txt")" ]; then ok "动态链接：同一组信号用例（musl libc.so + ldso）"
else bad "动态链接信号测试输出不符"; diff -u "$D/expect.txt" <(printf '%s\n' "$out") | head -12; fi

echo
if [ "$fail" = 0 ]; then echo "==== SIGNAL: PASS ===="; else echo "==== SIGNAL: FAIL ===="; fi
exit "$fail"
