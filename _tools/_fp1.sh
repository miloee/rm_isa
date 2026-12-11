#!/bin/bash
cd /mnt/d/dsh_workspace
D=_tmp/tacle-llc
B=/home/milo/rvv-alt/llvm-official/build-official/bin
mkdir -p _tmp/fpbug
cat > _tmp/fpbug/t.ll <<'EOF'
@arr = global [6 x float] [float 1.5, float 2.25, float 3.125, float -0.5, float 100.0, float 0.25]
define i32 @main() {
entry:
  br label %loop
loop:
  %i = phi i32 [ 0, %entry ], [ %i2, %loop ]
  %s = phi double [ 0.0, %entry ], [ %s2, %loop ]
  %idx = zext i32 %i to i64
  %p = getelementptr [6 x float], ptr @arr, i64 0, i64 %idx
  %v = load float, ptr %p, align 4
  %d = fpext float %v to double
  %s2 = fadd double %s, %d
  %i2 = add nuw nsw i32 %i, 1
  %done = icmp eq i32 %i2, 6
  br i1 %done, label %exit, label %loop
exit:
  %r = fptosi double %s2 to i32
  ret i32 %r
}
EOF
# 期望 sum = 1.5+2.25+3.125-0.5+100+0.25 = 106.625 -> 106
$B/llc -mtriple=rm -O2 -filetype=obj _tmp/fpbug/t.ll -o _tmp/fpbug/t.o 2>&1|head -2
$B/llc -mtriple=rm -O2 _tmp/fpbug/t.ll -o _tmp/fpbug/t.s 2>&1|head -2
echo "=== RM asm:"; head -30 _tmp/fpbug/t.s
# 用 rmsim 跑：需要 start
$B/ld.lld -m elf64rm -e main -o _tmp/fpbug/t.elf $D/start.o $D/sys.o $D/rt.o _tmp/fpbug/t.o 2>&1|head -3
echo -n "=== rmsim: "; timeout 30 RM-Tools/sim/rmsim --elf _tmp/fpbug/t.elf --syscall 2>/dev/null; echo " rc=$?"