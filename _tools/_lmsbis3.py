import re, subprocess, sys
SRC='/mnt/d/dsh_workspace/_tmp/malardalen-llc/lms-lms.ll'
B='/home/milo/rvv-alt/llvm-official/build-official/bin/llc'
src=open(SRC).read().splitlines()
def remove_fn(lines, name):
    out=[]; i=0; skip=False
    for ln in lines:
        if not skip and re.match(r'^define.*@'+re.escape(name)+r'\(', ln):
            skip=True; continue
        if skip:
            if ln.startswith('}'): skip=False
            continue
        out.append(ln)
    return out
for fn in ['lms','lms_rand','kmain']:
    lines=remove_fn(src, fn)
    p='/tmp/lms_'+fn+'.ll'
    open(p,'w').write('\n'.join(lines))
    r=subprocess.run([B,'-mtriple=rm','-O2','-filetype=obj',p,'-o','/dev/null'],capture_output=True)
    print('without',fn,'rc=',r.returncode)