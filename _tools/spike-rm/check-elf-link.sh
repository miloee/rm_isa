#!/bin/bash
# check-elf-link.sh：验收 “llc -filetype=obj → ld.lld → spike-rm 执行” 链路，
# 并与 rmsim（同一镜像的扁平化版本）逐寄存器对比。
#
#   bash _tools/spike-rm/check-elf-link.sh [LLVM_BIN]
#
# A. M4 风格：llvm-mc + llc 目标文件 -> ld.lld -m elf64rm -> ET_EXEC -> spike-rm，
#    程序把 "OK" 写到 _out，并与 rmsim 对照寄存器/退出码/输出；
# B. llc -filetype=obj（llc-add.ll）-> ld.lld -> spike-rm，r21 应为 7。
set -uo pipefail
BIN=${1:-${LLVM_BIN:-/home/milo/rvv-alt/llvm-project/build-rm/bin}}
LLC=$BIN/llc; MC=$BIN/llvm-mc; LD=$BIN/ld.lld; OBJCOPY=$BIN/llvm-objcopy
RMSIM=${RMSIM:-/mnt/d/dsh_workspace/RM-Tools/sim/rmsim}
RSPIKE=${RSPIKE:-/home/milo/rvv-alt/riscv-isa-sim/riscv-isa-sim/build/rm-spike}
WS=$(cd "$(dirname "${BASH_SOURCE[0]}")/../.." && pwd)
WORK=$(mktemp -d /tmp/rm-spike-elf.XXXXXX)
trap 'rm -rf "$WORK"' EXIT
fail=0; bad() { echo "FAIL: $*"; fail=1; }

for t in "$LLC" "$MC" "$LD" "$OBJCOPY" "$RMSIM" "$RSPIKE"; do
  [ -x "$t" ] || { echo "missing tool: $t"; exit 2; }
done

cat > "$WORK/elfinfo.py" <<'PYEOF'
import struct, sys

path = sys.argv[1]
data = open(path, "rb").read()
assert data[:4] == b"\x7fELF", "not ELF"
assert data[4] == 2, "expect ELF64"
e_machine = struct.unpack_from("<H", data, 18)[0]
e_entry = struct.unpack_from("<Q", data, 24)[0]
e_shoff = struct.unpack_from("<Q", data, 40)[0]
e_shentsize, e_shnum, e_shstrndx = struct.unpack_from("<HHH", data, 58)
secs = []
for i in range(e_shnum):
    off = e_shoff + i * e_shentsize
    name, stype = struct.unpack_from("<II", data, off)
    flags, addr, soff, size = struct.unpack_from("<QQQQ", data, off + 8)
    link = struct.unpack_from("<I", data, off + 40)[0]
    ent = struct.unpack_from("<Q", data, off + 56)[0]
    secs.append(dict(name=name, type=stype, flags=flags, addr=addr, off=soff,
                     size=size, link=link, entsize=ent))
shstr = data[secs[e_shstrndx]["off"]:secs[e_shstrndx]["off"] + secs[e_shstrndx]["size"]]
def sname(s):
    end = shstr.find(b"\0", s["name"])
    return shstr[s["name"]:end].decode()
syms = {}
for s in secs:
    if s["type"] != 2 or not s["entsize"]:  # SHT_SYMTAB
        continue
    strtab = secs[s["link"]]
    strs = data[strtab["off"]:strtab["off"] + strtab["size"]]
    for k in range(s["size"] // s["entsize"]):
        off = s["off"] + k * s["entsize"]
        st_name, st_info, st_other, st_shndx, st_value = struct.unpack_from("<IBBHQ", data, off)
        end = strs.find(b"\0", st_name)
        nm = strs[st_name:end].decode() if end >= 0 else ""
        if nm:
            syms[nm] = st_value
alloc = [s["addr"] for s in secs if s["size"] and (s["flags"] & 2)]  # SHF_ALLOC
print("machine=" + str(e_machine))
print("entry=" + str(e_entry))
print("out=" + str(syms.get("_out", 0)))
print("lowest=" + str(min(alloc) if alloc else 0))
PYEOF

# elfinfo <elf> <key>：machine / entry / out / lowest
elfinfo() { python3 "$WORK/elfinfo.py" "$1" | sed -n "s/^$2=//p"; }

# 把 ELF 还原成 rmsim 的平面镜像：zeros(lowest) + objcopy -O binary
elf_to_flat() {  # elf flatimg
  local elf=$1 img=$2 lowest
  "$OBJCOPY" -O binary "$elf" "$img.body" || return 1
  lowest=$(elfinfo "$elf" lowest)
  dd if=/dev/zero bs=1 count="$lowest" status=none > "$img"
  cat "$img.body" >> "$img"
}

# 对比同一程序的 spike-rm(ELF) 与 rmsim(扁平镜像) 的寄存器/退出码/标准输出
compare_runs() {  # elf flatimg label
  local elf=$1 flat=$2 label=$3
  local entry outaddr rc_s rc_r out_s out_r dump_s dump_r
  # rmsim 的 --entry/--out-addr 按 16 进制解析，统一传 0x 前缀字符串。
  entry=$(printf '0x%x' "$(elfinfo "$elf" entry)")
  outaddr=$(printf '0x%x' "$(elfinfo "$elf" out)")
  "$RSPIKE" "$elf" --max-steps 100000 --out-addr "$outaddr" --dump-regs \
      >"$WORK/spike.out" 2>"$WORK/spike.err"; rc_s=$?
  "$RMSIM" --image "$flat" --entry "$entry" --max-steps 100000 --out-addr "$outaddr" --dump-regs \
      >"$WORK/rmsim.out" 2>"$WORK/rmsim.err"; rc_r=$?
  out_s=$(cat "$WORK/spike.out"); out_r=$(cat "$WORK/rmsim.out")
  dump_s=$(tr ' ' '\n' <"$WORK/spike.err" | grep -E '^(r[0-9]+=0x[0-9a-f]+|pc=0x[0-9a-f]+)$' | sort)
  dump_r=$(tr ' ' '\n' <"$WORK/rmsim.err" | grep -E '^(r[0-9]+=0x[0-9a-f]+|pc=0x[0-9a-f]+)$' | sort)
  [ "$rc_s" = "$rc_r" ] || bad "$label: 退出码 spike=$rc_s rmsim=$rc_r"
  [ "$out_s" = "$out_r" ] || bad "$label: 输出 spike=[$out_s] rmsim=[$out_r]"
  [ "$out_s" = "KO" ] || bad "$label: 程序输出应为 KO（helper 返回 42 -> 'K'，_value=7 -> 'O'），实际 [$out_s]"
  if [ "$dump_s" != "$dump_r" ]; then
    bad "$label: 寄存器不一致"
    diff <(echo "$dump_r") <(echo "$dump_s") | head -20
  fi
  echo "   $label: spike-rm(ELF) exit=$rc_s out=[$out_s]；与 rmsim 寄存器一致（$(echo "$dump_s" | wc -l) 项）"
}

# ---------------- A. llvm-mc + llc -> ld.lld -m elf64rm -> spike-rm ----------------
echo "== A. llvm-mc + llc 目标文件 -> ld.lld -m elf64rm -> spike-rm =="
cat > "$WORK/main.s" <<'EOF'
    .section .data
    .globl _out
_out:      .zero 8
    .globl _value
_value:    .long 7
    .globl _stack_top
_stack_top:.zero 16
    .text
    .globl _start
_start:
    la sp, _stack_top
    call helper
    la r5, _out
    addi r6, r21, 33
    sb r6, 0(r5)
    la r7, _value
    lw r8, 0(r7)
    addi r6, r8, 72
    sb r6, 1(r5)
    li r21, 0
    ecall
EOF
cat > "$WORK/helper.s" <<'EOF'
    .section .data
    .globl value
value:     .long 41
    .text
    .globl helper
helper:
    la r1, value
    lwu r1, 0(r1)
    addi r21, r1, 1
    ret
EOF
"$MC" -triple=rm -filetype=obj -o "$WORK/main.o" "$WORK/main.s" || bad "llvm-mc 失败 (main)"
"$MC" -triple=rm -filetype=obj -o "$WORK/helper.o" "$WORK/helper.s" || bad "llvm-mc 失败 (helper)"
"$LD" -m elf64rm -o "$WORK/a.elf" "$WORK/main.o" "$WORK/helper.o" || bad "ld.lld 失败"
[ "$fail" -eq 0 ] || exit 1
machine=$(elfinfo "$WORK/a.elf" machine)
[ "$machine" = "52562" ] || bad "e_machine=$machine 不是 EM_RM(52562=0xCD52)"
echo "   e_machine=$machine(0x$(printf %x "$machine")) entry=$(elfinfo "$WORK/a.elf" entry) lowest=$(elfinfo "$WORK/a.elf" lowest)"
elf_to_flat "$WORK/a.elf" "$WORK/a.flat"
compare_runs "$WORK/a.elf" "$WORK/a.flat" "A"

# ---------------- B. llc -filetype=obj(llc-add.ll) -> ld.lld -> spike-rm ----------------
echo "== B. llc -filetype=obj(llc-add.ll) -> ld.lld -> spike-rm =="
cat > "$WORK/drv.s" <<'EOF'
    .globl _start
_start:
    li r21, 3
    li r22, 4
    call f
    ecall
EOF
"$MC" -triple=rm -filetype=obj -o "$WORK/drv.o" "$WORK/drv.s" || bad "llvm-mc 失败 (drv)"
"$LLC" -mtriple=rm -filetype=obj -O0 -o "$WORK/add.o" "$WS/RM-Compiler/tests/llc-add.ll" >/dev/null || bad "llc 失败 (llc-add.ll)"
"$LD" -m elf64rm -o "$WORK/b.elf" "$WORK/drv.o" "$WORK/add.o" || bad "ld.lld 失败 (B)"
[ "$fail" -eq 0 ] || exit 1
echo "   entry=$(elfinfo "$WORK/b.elf" entry)"
"$RSPIKE" "$WORK/b.elf" --max-steps 100000 --dump-regs >/dev/null 2>"$WORK/b.err"
rc=$?
r21=$(tr ' ' '\n' <"$WORK/b.err" | grep '^r21=0x' || true)
echo "   spike-rm 执行: exit=$rc $r21"
[ "$rc" = "7" ] || bad "B: 退出码 $rc != 7（llc 的 f(3,4) 应为 7）"

echo
if [ "$fail" -ne 0 ]; then echo "ELF/LINK 链路验收失败"; exit 1; fi
echo "ELF/LINK 链路验收全部通过：llc/llvm-mc -> ld.lld(EM_RM) -> spike-rm"
