#!/bin/bash
# Install the RM target + the M4 ELF/lld support into a WSL LLVM tree, then
# configure/build llvm-mc, llc, llvm-readobj, llvm-objdump, llvm-objcopy and
# ld.lld with the RM target enabled.
#
# Usage: bash build-rm-lld.sh [LLVM_SRC] [BUILD_DIR]
#   LLVM_SRC  default /home/milo/rvv-alt/llvm-project
#   BUILD_DIR default $LLVM_SRC/build-rm  (reused/reconfigured in place)
set -e
# 只安装源码、不 configure/build（供 _tools/build-toolchain.sh 统一编排）
NO_BUILD=0
ARGS=()
for a in "$@"; do
  case "$a" in
    --no-build) NO_BUILD=1 ;;
    *) ARGS+=("$a") ;;
  esac
done
LLVM_SRC=${ARGS[0]:-/home/milo/rvv-alt/llvm-project}
BUILD_DIR=${ARGS[1]:-$LLVM_SRC/build-rm}
# cmake 要启用的 LLVM 子项目；要从 RM 编译 C 源码就设成 "lld;clang"
RM_LLVM_PROJECTS=${RM_LLVM_PROJECTS:-lld}
HERE=$(cd "$(dirname "$0")" && pwd)

echo "== 1) install RM target sources into $LLVM_SRC/llvm/lib/Target/RM =="
if [ -d "$LLVM_SRC/llvm/lib/Target/RM" ]; then
  rm -rf "$LLVM_SRC/../RM-backup-$(date +%Y%m%d-%H%M%S)"
  mv "$LLVM_SRC/llvm/lib/Target/RM" "$LLVM_SRC/../RM-backup-$(date +%Y%m%d-%H%M%S)"
fi
mkdir -p "$LLVM_SRC/llvm/lib/Target/RM"
cp -r "$HERE/." "$LLVM_SRC/llvm/lib/Target/RM/"
# AsmPrinters.def only globs the target root for *AsmPrinter.cpp.
cp "$HERE/CodeGen/RMAsmPrinter.cpp" "$LLVM_SRC/llvm/lib/Target/RM/RMAsmPrinter.cpp"
cp "$HERE/CodeGen/RMAsmPrinter.h" "$LLVM_SRC/llvm/lib/Target/RM/RMAsmPrinter.h"
rm -f "$LLVM_SRC/llvm/lib/Target/RM/CodeGen/RMAsmPrinter.cpp" \
      "$LLVM_SRC/llvm/lib/Target/RM/CodeGen/RMAsmPrinter.h"
# Non-target payload: ELF relocation definitions, lld arch file, patch script.
cp "$HERE/M4/ELFRelocs/RM.def" "$LLVM_SRC/llvm/include/llvm/BinaryFormat/ELFRelocs/RM.def"
mkdir -p "$LLVM_SRC/lld/ELF/Arch"
cp "$HERE/M4/lld/ELF/Arch/RM.cpp" "$LLVM_SRC/lld/ELF/Arch/RM.cpp"
# M5: relocation resolver support for .debug_* sections (dwarfdump/objcopy).
# 这里绝不能用 "|| true"：补丁脚本失败时若继续，构建出的工具链会缺少
# R_RM_PCREL_32 / supportsRM，DWARF 和 -funwind-tables 会出现"编译通过但
# dwarfdump 解析不了"的假成功（历史上就是这样漏掉的）。
python3 "$HERE/M5/apply-dwarf-relocs.py" "$LLVM_SRC"
# M7: 把 RM 登记进 LLVM 的 runtime-libcall 表。不登记的话任何 libcall 展开都会
# 造出空名外部符号（getLibcallImpl 一律 Unsupported），选择器直接崩。
python3 "$HERE/M7/apply-libcalls-rm.py" "$LLVM_SRC"
rm -rf "$LLVM_SRC/llvm/lib/Target/RM/M4" \
       "$LLVM_SRC/llvm/lib/Target/RM/patches" \
       "$LLVM_SRC/llvm/lib/Target/RM/utils/check-encodings.mjs" \
       "$LLVM_SRC/llvm/lib/Target/RM/build-rm-mc.sh" \
       "$LLVM_SRC/llvm/lib/Target/RM/build-rm-lld.sh" \
       "$LLVM_SRC/llvm/lib/Target/RM/README.md"

echo "== 2) apply LLVM/lld patches (Triple/DataLayout + EM_RM + lld wiring) =="
cd "$LLVM_SRC"
if ! grep -q 'RM (RISC-V MILO)' llvm/include/llvm/TargetParser/Triple.h; then
  git apply "$HERE/patches/llvm-rm-arch.patch"
fi
python3 "$HERE/M4/apply-llvm-m4.py" "$LLVM_SRC"

echo "== 2b) verify patches actually landed =="
# 补丁装错树 / 脚本半途失败是这类工程最常见的事故，安装后立刻断言。
grep -q 'R_RM_PCREL_32' "$LLVM_SRC/llvm/include/llvm/BinaryFormat/ELFRelocs/RM.def" || {
  echo "ERROR: RM.def 缺少 R_RM_PCREL_32" >&2; exit 1; }
grep -q 'supportsRM' "$LLVM_SRC/llvm/lib/Object/RelocationResolver.cpp" || {
  echo "ERROR: RelocationResolver.cpp 缺少 supportsRM（DWARF 重定位解析不可用）" >&2; exit 1; }
grep -q 'PCREL_32' "$LLVM_SRC/lld/ELF/Arch/RM.cpp" || {
  echo "ERROR: lld/ELF/Arch/RM.cpp 缺少 PCREL_32 处理" >&2; exit 1; }
grep -q 'PCREL_32' "$LLVM_SRC/llvm/lib/Target/RM/MCTargetDesc/RMELFObjectWriter.cpp" || {
  echo "ERROR: RMELFObjectWriter 缺少 PCREL_32" >&2; exit 1; }
echo "   patches OK (PCREL_32 + DWARF resolver)"

if [ "$NO_BUILD" = 1 ]; then
  echo "== 3) configure/build skipped (--no-build) =="
  exit 0
fi

echo "== 3) configure (RM experimental target + $RM_LLVM_PROJECTS project) =="
cmake -S llvm -B "$BUILD_DIR" \
  -DCMAKE_BUILD_TYPE=Release \
  -DLLVM_TARGETS_TO_BUILD=RISCV \
  -DLLVM_EXPERIMENTAL_TARGETS_TO_BUILD=RM \
  -DLLVM_ENABLE_PROJECTS="$RM_LLVM_PROJECTS" \
  -DLLVM_INCLUDE_TESTS=OFF -DLLVM_INCLUDE_EXAMPLES=OFF \
  -DLLVM_INCLUDE_BENCHMARKS=OFF -DLLVM_INCLUDE_DOCS=OFF \
  -DLLVM_ENABLE_TERMINFO=OFF -DLLVM_ENABLE_LIBXML2=OFF \
  -DLLVM_ENABLE_ZLIB=OFF -DLLVM_ENABLE_ZSTD=OFF \
  -DLLVM_BUILD_UTILS=OFF -DLLVM_BUILD_TOOLS=ON

echo "== 4) build llvm-mc, llc, llvm-readobj, llvm-objdump, llvm-objcopy, ld.lld =="
# The lld target also creates the bin/ld.lld symlink.
cmake --build "$BUILD_DIR" -j"${JOBS:-$(nproc)}" --target \
  llvm-mc llc llvm-readobj llvm-objdump llvm-objcopy llvm-ar llvm-nm llvm-size \
  llvm-strings lld $([ "$RM_LLVM_PROJECTS" != "${RM_LLVM_PROJECTS%;clang}" ] && echo clang)
echo "== done: $BUILD_DIR/bin/{llvm-mc,llc,llvm-readobj,llvm-objdump,llvm-objcopy,llvm-ar,llvm-nm,llvm-size,llvm-strings,ld.lld} =="
