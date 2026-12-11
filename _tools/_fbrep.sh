#!/bin/bash
cd /mnt/d/dsh_workspace
B=/home/milo/rvv-alt/llvm-official/build-official/bin
CLANG=/home/milo/rvv-alt/llvm-project/build/bin/clang
mkdir -p _tmp/fbrep
cat > _tmp/fbrep/core.c <<'EOF'
#define N 256
float r[N]; float y[N]; float H[8][32]; float F[8][32];
void core(void) {
  int i,j,k;
  for (i=0;i<N;i++) y[i]=0;
  for (i=0;i<8;i++) {
    float VH[N], VD[32], VU[N], VF[N];
    for (j=0;j<N;j++) { VH[j]=0; for (k=0;((k<32)&((j-k)>=0));k++) VH[j]+=H[i][k]*r[j-k]; }
    for (j=0;j<32;j++) VD[j]=VH[j*8];
    for (j=0;j<N;j++) VU[j]=0;
    for (j=0;j<32;j++) VU[j*8]=VD[j];
    for (j=0;j<N;j++) { VF[j]=0; for (k=0;((k<32)&((j-k)>=0));k++) VF[j]+=F[i][k]*VU[j-k]; }
    for (j=0;j<N;j++) y[j]+=VF[j];
  }
}
int kmain(void) {
  int i,j;
  for(i=0;i<N;i++) r[i]=i+1;
  for(i=0;i<32;i++) for(j=0;j<8;j++){H[j][i]=i*32+j*8+j+i+j+1;F[j][i]=i*j+j*j+j+i;}
  core();
  core();
  return (int)y[0]-9408;
}
EOF
$CLANG --target=riscv64-unknown-elf -march=rv64imafd -mabi=lp64d -fno-builtin -ffreestanding -O2 -S -emit-llvm -o _tmp/fbrep/core.ll _tmp/fbrep/core.c 2>&1|head -2
$B/llc -mtriple=rm -O2 -filetype=obj _tmp/fbrep/core.ll -o _tmp/fbrep/core.o 2>&1|head -2
D=_tmp/tacle-llc
$B/ld.lld -m elf64rm -e _start -o _tmp/fbrep/core.elf $D/start.o $D/sys.o $D/rt.o _tmp/fbrep/core.o $D/filterbank-runner.o 2>&1|head -3
echo -n "repro: "; timeout 60 RM-Tools/sim/rmsim --elf _tmp/fbrep/core.elf --syscall 2>&1|head -3; echo "rc=$?"