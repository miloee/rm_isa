import sys, pathlib

root = pathlib.Path(sys.argv[1] if len(sys.argv) > 1 else ".").resolve()

def edit(rel, old, new, marker):
    p = root / rel
    s = p.read_text(encoding="utf-8")
    if marker in s:
        print("skip (already patched): " + rel)
        return
    if old not in s:
        raise SystemExit("ERROR: anchor not found in " + rel)
    if s.count(old) != 1:
        raise SystemExit("ERROR: anchor not unique in " + rel)
    p.write_text(s.replace(old, new, 1), encoding="utf-8")
    print("patched: " + rel)

# RM 用 BareMetal 工具链：不自动加 crt/libc，参数原样交给链接器。
old1 = "      default:\n        if (toolchains::BareMetal::handlesTarget(Target))"
new1 = ("      default:\n"
        "        if (Target.getArch() == llvm::Triple::rm)\n"
        "          TC = std::make_unique<toolchains::BareMetal>(*this, Target, Args);\n"
        "        else if (toolchains::BareMetal::handlesTarget(Target))")
edit("clang/lib/Driver/Driver.cpp", old1, new1, "Target.getArch() == llvm::Triple::rm")

old2 = '  case llvm::Triple::m68k:\n    return "m68kelf";'
new2 = old2 + '\n  case llvm::Triple::rm:\n    return "elf64rm";'
edit("clang/lib/Driver/ToolChains/CommonArgs.cpp", old2, new2, 'return "elf64rm"')

# BareMetal 链接器默认总是 -Bstatic 且不传 -shared；动态链接（-shared）要放行。
old3 = '  CmdArgs.push_back("-Bstatic");\n  if (IsStaticPIE) {'
new3 = ('  // RM 动态链接：-shared 时不加 -Bstatic，并把 -shared 交给链接器。\n'
        '  // getLastArg 会 claim 这个参数，避免 "argument unused" 警告。\n'
        '  const bool IsShared = Args.getLastArg(options::OPT_shared) != nullptr;\n'
        '  if (IsShared)\n'
        '    CmdArgs.push_back("-shared");\n'
        '  else\n'
        '    CmdArgs.push_back("-Bstatic");\n'
        '  if (IsStaticPIE) {')
edit("clang/lib/Driver/ToolChains/BareMetal.cpp", old3, new3, "const bool IsShared = Args.getLastArg(options::OPT_shared)")

print("== clang RM driver wired in ==")
