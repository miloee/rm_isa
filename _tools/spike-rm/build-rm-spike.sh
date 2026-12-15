#!/bin/bash
# spike-rm 可复现构建脚本（在 WSL 里运行）
#
#   bash _tools/spike-rm/build-rm-spike.sh [SPIKE_SRC] [JOBS]
#
# 做什么：
#   1) 把 _tools/spike-rm/rm/ 下的 RM 模拟器源码同步到 spike 树的 rm/ 目录；
#   2) 幂等地给 fesvr/elfloader.cc 打一个“接受 EM_RM(0xCD52) ELF”的小补丁；
#   3) 用与 spike 构建一致的编译选项编译 rm/*.cc；
#   4) 链接 build/lib*.a 生成 build/rm-spike。
#
# 依赖：spike 树已经 configure+build 过（build/libriscv.a 等存在）。
set -euo pipefail

SPIKE_SRC=${1:-${SPIKE_SRC:-/home/milo/rvv-alt/riscv-isa-sim/riscv-isa-sim}}
HERE=$(cd "$(dirname "${BASH_SOURCE[0]}")" && pwd)
RM_SRC="$HERE/rm"
BUILD_DIR="$SPIKE_SRC/build"
OUT_DIR="$BUILD_DIR/rm"
OUT="$BUILD_DIR/rm-spike"

if [ ! -d "$SPIKE_SRC/riscv" ] || [ ! -d "$BUILD_DIR" ]; then
  echo "错误：找不到 spike 源码/构建目录：$SPIKE_SRC" >&2
  exit 1
fi
for lib in libriscv.a libfesvr.a libsoftfloat.a libfdt.a libdisasm.a; do
  if [ ! -f "$BUILD_DIR/$lib" ]; then
    echo "错误：$BUILD_DIR/$lib 不存在，请先在 spike 树里 configure + make" >&2
    exit 1
  fi
done

echo "== 1) 同步 RM 源码 -> $SPIKE_SRC/rm =="
mkdir -p "$SPIKE_SRC/rm"
cp -f "$RM_SRC"/*.h "$RM_SRC"/*.cc "$SPIKE_SRC/rm/"

echo "== 2) 补丁：fesvr/elfloader.cc 接受 EM_RM(0xCD52) =="
python3 - "$SPIKE_SRC/fesvr/elfloader.cc" <<'PY'
import sys
path = sys.argv[1]
with open(path, 'r', encoding='utf-8') as f:
    src = f.read()
if 'spikerm_em == 0xCD52' in src:
    print('   已打过补丁，跳过')
    sys.exit(0)
if 'spikerm_em == 0x4D52' in src:  # 旧版补丁（EM_RM=0x4D52，第三轮前的 ABI）
    src = src.replace('0x4D52', '0xCD52')
    with open(path, 'w', encoding='utf-8') as f:
        f.write(src)
    print('   已把旧补丁 EM_RM 0x4D52 升级为 0xCD52')
    sys.exit(0)
old = '  assert(IS_ELF_RISCV(*eh64) || IS_ELF_EM_NONE(*eh64));'
new = ('  // spike-rm: 接受 RM ELF（e_machine = EM_RM = 0xCD52）\n'
       '  {\n'
       '    const unsigned char* spikerm_id = (const unsigned char*)buf;\n'
       '    const unsigned spikerm_em = spikerm_id[18] | (spikerm_id[19] << 8);\n'
       '    (void)spikerm_em;\n'
       '    assert(IS_ELF_RISCV(*eh64) || IS_ELF_EM_NONE(*eh64) || spikerm_em == 0xCD52);\n'
       '  }')
if old not in src:
    print('   错误：找不到待替换的 assert（spike 版本不匹配？）', file=sys.stderr)
    sys.exit(1)
src = src.replace(old, new, 1)
with open(path, 'w', encoding='utf-8') as f:
    f.write(src)
print('   已插入 EM_RM(0xCD52) 兼容检查')
PY

echo "== 2b) 重建 libfesvr.a（让 EM_RM 补丁进入 ELF 加载器）=="
make -C "$BUILD_DIR" -j"${JOBS:-$(nproc)}" libfesvr.a >/dev/null

echo "== 3) 编译 rm/*.cc =="
mkdir -p "$OUT_DIR"
CXX=${CXX:-g++}
CXXFLAGS=(
  -DPREFIX=\"/usr/local\"
  -Wall -Wno-unused-parameter
  -g -O2 -fPIC -std=c++2a
  -I"$BUILD_DIR" -I"$SPIKE_SRC" -I"$SPIKE_SRC/riscv"
)
OBJS=()
for src in "$SPIKE_SRC"/rm/*.cc; do
  obj="$OUT_DIR/$(basename "${src%.cc}").o"
  echo "   CC $(basename "$src")"
  "$CXX" "${CXXFLAGS[@]}" -c "$src" -o "$obj"
  OBJS+=("$obj")
done

echo "== 4) 链接 $OUT =="
"$CXX" -o "$OUT" "${OBJS[@]}" \
  "$BUILD_DIR/libriscv.a" "$BUILD_DIR/libdisasm.a" "$BUILD_DIR/libsoftfloat.a" \
  "$BUILD_DIR/libfesvr.a" "$BUILD_DIR/libfdt.a" -lpthread

echo "== 完成：$OUT =="
"$OUT" --version
