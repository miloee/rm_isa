import re, subprocess
SRC='/mnt/d/dsh_workspace/_tmp/malardalen-llc/lms-lms.ll'
B='/home/milo/rvv-alt/llvm-official/build-official/bin/llc'
src=open(SRC).read()
# 只保留 kmain 的第一个循环（截断到 %28 标签之前），保留元数据尾部
lines=src.splitlines()
start=None; end=None
for i,l in enumerate(lines):
    if l.startswith('define') and '@kmain(' in l: start=i
    if start is not None and l.strip()=='28:': end=i; break
print('kmain at',start,'second loop at',end)
# 用 ret 0 替换第二个循环开始后的内容直到函数结束
out=lines[:end]
out.append('  %r = phi i32 [ 0, %23 ]')
out.append('  ret i32 %r')
out.append('}')
# 找到原 kmain 结束位置，保留其后所有内容
j=end
while j < len(lines) and lines[j].startswith('}') is False: j+=1
out += lines[j+1:]
p='/tmp/lms_firstloop.ll'
open(p,'w').write('\n'.join(out))
r=subprocess.run([B,'-mtriple=rm','-O2','-filetype=obj',p,'-o','/dev/null'],capture_output=True)
print('first-loop-only rc=',r.returncode)
print((r.stderr or b'')[:300])