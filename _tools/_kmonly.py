import re, subprocess
SRC='/mnt/d/dsh_workspace/_tmp/malardalen-llc/lms-lms.ll'
B='/home/milo/rvv-alt/llvm-official/build-official/bin/llc'
lines=open(SRC).read().splitlines()
def drop(lines, name):
    out=[]; skip=False
    for ln in lines:
        if not skip and re.match(r'^define.*@'+re.escape(name)+r'\(', ln):
            skip=True; continue
        if skip:
            if ln.startswith('}'): skip=False
            continue
        out.append(ln)
    return out
ls=drop(lines,'lms')
ls=drop(ls,'lms_rand')
open('/tmp/kmonly.ll','w').write('\n'.join(ls))
r=subprocess.run([B,'-mtriple=rm','-O2','-filetype=obj','/tmp/kmonly.ll','-o','/dev/null'],capture_output=True)
print('kmonly rc=',r.returncode)