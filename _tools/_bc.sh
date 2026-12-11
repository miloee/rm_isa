#!/bin/bash
cd /mnt/d/dsh_workspace
B=/home/milo/rvv-alt/llvm-official/build-official/bin
D=/tmp/sqrtmin; mkdir -p $D
cat > $D/bc.ll <<'EOF'
define float @bc(i64 %x) {
entry:
  %b = bitcast i64 %x to float
  ret float %b
}
EOF
$B/llc -mtriple=rm -O1 -filetype=obj $D/bc.ll -o /dev/null 2>&1 | head -6
echo "rc=$?"