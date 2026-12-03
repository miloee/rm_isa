#!/bin/bash
# Build the RM (RISC-V MILO) LLVM target on an UNMODIFIED official LLVM 23.1.7
# release source tree.  See docs/RM-官方LLVM-23.1.7-补丁.md for the porting notes,
# the exact source provenance and the acceptance results.
#
# Official source (WSL):
#   /home/milo/rvv-alt/llvm-official/llvm-project-23.1.7.src
#   from llvm-project-23.1.7.src.tar.xz  (tag llvmorg-23.1.7, release 23.1.7,
#   sha256 dad1251bcc0b96000c6dc68097b571b7de9794cb77c30c0adbd35d297de6923c)
#
# Usage: bash build-official-23.1.7.sh [LLVM_SRC] [BUILD_DIR]
#   LLVM_SRC   default /home/milo/rvv-alt/llvm-official/llvm-project-23.1.7.src
#   BUILD_DIR  default /home/milo/rvv-alt/llvm-official/build-official
#   JOBS       make parallelism (default: nproc)
set -e
HERE=$(cd "$(dirname "$0")" && pwd)
LLVM_SRC=${1:-/home/milo/rvv-alt/llvm-official/llvm-project-23.1.7.src}
BUILD_DIR=${2:-/home/milo/rvv-alt/llvm-official/build-official}
JOBS=${JOBS:-$(nproc)}
TARGET_DIR="$LLVM_SRC/llvm/lib/Target/RM"

# ---------------------------------------------------------------------------
# 0) sanity: must be the official 23.1.7 release source tree
# ---------------------------------------------------------------------------
test -f "$LLVM_SRC/cmake/Modules/LLVMVersion.cmake" || {
  echo "error: $LLVM_SRC is not an LLVM source tree"; exit 1; }
grep -q 'set(LLVM_VERSION_MAJOR 23)' "$LLVM_SRC/cmake/Modules/LLVMVersion.cmake" &&
grep -q 'set(LLVM_VERSION_MINOR 1)' "$LLVM_SRC/cmake/Modules/LLVMVersion.cmake" &&
grep -q 'set(LLVM_VERSION_PATCH 7)' "$LLVM_SRC/cmake/Modules/LLVMVersion.cmake" || {
  echo "error: $LLVM_SRC is not LLVM 23.1.7"; exit 1; }
echo "== 0) official LLVM 23.1.7 tree: $LLVM_SRC"

# ---------------------------------------------------------------------------
# 1) install the RM target sources (this working tree, minus dev-only payload)
# ---------------------------------------------------------------------------
echo "== 1) install RM target -> $TARGET_DIR"
rm -rf "$TARGET_DIR"
mkdir -p "$TARGET_DIR"
cp -r "$HERE/." "$TARGET_DIR/"
rm -rf "$TARGET_DIR/M4" \
       "$TARGET_DIR/patches" \
       "$TARGET_DIR/README.md" \
       "$TARGET_DIR/build-rm-mc.sh" \
       "$TARGET_DIR/build-rm-lld.sh" \
       "$TARGET_DIR/build-official-23.1.7.sh" \
       "$TARGET_DIR/utils"

# LLVM's CMake generates llvm/Config/AsmPrinters.def by globbing each target's
# ROOT directory for *AsmPrinter.cpp.  RM keeps the implementation in CodeGen/
# and CodeGen/CMakeLists.txt compiles it through ../RMAsmPrinter.cpp, so the
# file has to live in the target root directory.
if grep -q '\.\./RMAsmPrinter.cpp' "$TARGET_DIR/CodeGen/CMakeLists.txt"; then
  mv "$TARGET_DIR/CodeGen/RMAsmPrinter.cpp" "$TARGET_DIR/RMAsmPrinter.cpp"
  mv "$TARGET_DIR/CodeGen/RMAsmPrinter.h" "$TARGET_DIR/RMAsmPrinter.h"
else
  # Older layout: RMAsmPrinter.cpp is compiled by CodeGen/CMakeLists.txt
  # directly; keep a root-level copy only so the AsmPrinters.def glob matches.
  cp "$TARGET_DIR/CodeGen/RMAsmPrinter.cpp" "$TARGET_DIR/RMAsmPrinter.cpp"
  cp "$TARGET_DIR/CodeGen/RMAsmPrinter.h" "$TARGET_DIR/RMAsmPrinter.h"
fi

# RM ELF relocation types live in the core header tree.
cp "$HERE/M4/ELFRelocs/RM.def" \
   "$LLVM_SRC/llvm/include/llvm/BinaryFormat/ELFRelocs/RM.def"

# ---------------------------------------------------------------------------
# 2) core-tree patches: Triple "rm" arch, data layout, experimental target
#    wiring, EM_RM, R_RM_* relocation enum names, ELF arch/format mapping
# ---------------------------------------------------------------------------
if grep -q 'RM (RISC-V MILO)' "$LLVM_SRC/llvm/include/llvm/TargetParser/Triple.h"; then
  echo "== 2) core patch already applied"
else
  echo "== 2) applying patches/llvm-official-23.1.7.patch"
  patch -p1 -d "$LLVM_SRC" -N < "$HERE/patches/llvm-official-23.1.7.patch"
fi

# ---------------------------------------------------------------------------
# 3) release-tree port fixes (23.0.0git -> 23.1.7 API/header drift)
# ---------------------------------------------------------------------------
# 3a) LLVM 23.1.7 MCObjectWriter.h only forward-declares Twine, so
#     RMELFObjectWriter.cpp has to include llvm/ADT/Twine.h itself.
F="$TARGET_DIR/MCTargetDesc/RMELFObjectWriter.cpp"
grep -q 'ADT/Twine.h' "$F" || sed -i \
  's|#include "llvm/MC/MCValue.h"|#include "llvm/ADT/Twine.h"\n#include "llvm/MC/MCValue.h"|' "$F"

# 3b) TableGen 23.1.7 gates the calling-convention implementation behind
#     GET_CALLING_CONV_IMPL (23.0.0git emitted it unconditionally).  Define
#     both macros so the RM source builds on either tree.
F="$TARGET_DIR/CodeGen/RMISelLowering.cpp"
grep -q 'GET_CALLING_CONV_IMPL' "$F" || sed -i \
  's|#define GET_CALLING_CONV|#define GET_CALLING_CONV\n#define GET_CALLING_CONV_IMPL|' "$F"

# ---------------------------------------------------------------------------
# 4) configure: X86 + experimental RM, no other projects, Release, no asserts
# ---------------------------------------------------------------------------
echo "== 4) configure -> $BUILD_DIR"
cmake -S "$LLVM_SRC/llvm" -B "$BUILD_DIR" -G "Unix Makefiles" \
  -DCMAKE_BUILD_TYPE=Release \
  -DLLVM_TARGETS_TO_BUILD='X86;RM' \
  -DLLVM_EXPERIMENTAL_TARGETS_TO_BUILD=RM \
  -DLLVM_ENABLE_PROJECTS='' \
  -DLLVM_ENABLE_ASSERTIONS=OFF \
  -DLLVM_INCLUDE_TESTS=OFF -DLLVM_INCLUDE_EXAMPLES=OFF \
  -DLLVM_INCLUDE_BENCHMARKS=OFF -DLLVM_INCLUDE_DOCS=OFF \
  -DLLVM_ENABLE_LIBXML2=OFF -DLLVM_ENABLE_ZLIB=OFF -DLLVM_ENABLE_ZSTD=OFF \
  -DLLVM_BUILD_UTILS=OFF -DLLVM_BUILD_TOOLS=ON

# ---------------------------------------------------------------------------
# 5) build the MC layer, the code generator, and the ELF inspectors
# ---------------------------------------------------------------------------
echo "== 5) build (make -j$JOBS)"
make -C "$BUILD_DIR" -j"$JOBS" llvm-mc llc llvm-readobj llvm-objdump

echo "== done =="
"$BUILD_DIR/bin/llc" --version | head -5
"$BUILD_DIR/bin/llvm-mc" --version | head -3
