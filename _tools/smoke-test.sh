#!/bin/bash
# 端到端冒烟测试：用刚构建的 RM 工具链把一段 C 编译成 ELF 并在模拟器里跑出正确结果。
# 别人 clone 下来跑完 build-toolchain.sh 后，用这一条命令验证"能用"。
#
#   bash _tools/smoke-test.sh
set -uo pipefail
source "$(dirname "${BASH_SOURCE[0]}")/rm-env.sh"

fail=0
say() { printf '%s\n' "$*"; }
ok()  { say "  [PASS] $*"; }
bad() { say "  [FAIL] $*"; fail=1; }

say "==== RM 冒烟测试 ===="
rm_env_summary

for t in clang llc llvm-mc ld.lld; do
  [ -x "$RM_BIN/$t" ] && ok "$t 存在" || bad "$t 缺失（先跑 _tools/build-toolchain.sh）"
done
[ -x "$RMSIM" ] && ok "rmsim 存在" || bad "rmsim 缺失（cd RM-Tools/sim && g++ -O2 -std=c++17 -o rmsim sim.cpp）"
[ "$fail" = 0 ] || { say "==== 环境不全，停止 ===="; exit 1; }

D="$RM_ROOT/_tmp/smoke"
rm -rf "$D"; mkdir -p "$D"

# --- 1) C -> 目标文件，走 clang 的 RM TargetInfo ---
cat > "$D/hello.c" <<'EOF'
extern long rm_write(long, const void *, long);
int main(void) {
    rm_write(1, "hello RM\n", 9);
    return 0;
}
EOF
if "$RM_BIN/clang" --target=rm -O2 -c "$D/hello.c" -o "$D/hello.o" 2>"$D/clang.err"; then
  ok "clang --target=rm 编译"
else
  bad "clang --target=rm 编译失败"; sed -n 1,10p "$D/clang.err"
fi

# --- 2) 启动代码 + write 系统调用（RM ABI：号在 r28、参数 r21-r26、返回 r21）---
cat > "$D/crt.s" <<'EOF'
.text
.globl _start
_start:
  lu12i r63, 0          # 软件零寄存器：没有硬件零，入口必须自己清
  li r18, 0x7ff00       # sp
  jal r16, main
  li r28, 93            # exit
  ecall
.globl rm_write
rm_write:
  li r28, 64            # write
  ecall
  jalr r63, r16, 0
EOF
if "$RM_BIN/llvm-mc" -triple=rm -filetype=obj "$D/crt.s" -o "$D/crt.o" 2>"$D/mc.err"; then
  ok "llvm-mc 汇编启动代码"
else
  bad "llvm-mc 汇编失败"; sed -n 1,10p "$D/mc.err"
fi

# --- 3) 链接 ---
if "$RM_BIN/ld.lld" -m elf64rm -e _start -o "$D/hello.elf" "$D/crt.o" "$D/hello.o" 2>"$D/lld.err"; then
  ok "ld.lld 链接"
else
  bad "ld.lld 链接失败"; sed -n 1,10p "$D/lld.err"
fi

# --- 4) 运行 ---
out=$("$RMSIM" --elf "$D/hello.elf" --syscall 2>&1)
if [ "$out" = "hello RM" ]; then
  ok "rmsim 运行输出正确: $out"
else
  bad "rmsim 输出不符（期望 'hello RM'，实际 '$out'）"
fi

say ""
if [ "$fail" = 0 ]; then
  say "==== SMOKE: PASS ===="
  say "下一步: bash _tools/accept-all.sh        # 全量验收"
else
  say "==== SMOKE: FAIL ===="
fi
exit "$fail"
