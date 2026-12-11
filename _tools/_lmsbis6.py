import subprocess
SRC='/mnt/d/dsh_workspace/_tmp/malardalen-llc/lms-lms.ll'
B='/home/milo/rvv-alt/llvm-official/build-official/bin/llc'
src=open(SRC).read()
# 只删掉 kmain 的一个循环块：从 '28:' 到 '50:' 之前，把 23->28 改为 23->ret
lines=src.splitlines()
# 找 kmain 起点
ks=[i for i,l in enumerate(lines) if l.startswith('define') and '@kmain(' in l][0]
# 找第一个 '28:'
i28=[i for i in range(ks,len(lines)) if lines[i].strip().startswith('28:')][0]
i50=[i for i in range(i28,len(lines)) if lines[i].strip().startswith('50:')][0]
# 找 kmain 结束 '}'
iend=[i for i in range(i50,len(lines)) if lines[i].startswith('}')][0]
# 新函数：kmain 到 23 块结束（把 br i1 %27 ... 改成返回）
body=lines[ks:i28]
body=[b.replace('br i1 %27, label %28, label %1','ret i32 0') for b in body]
out=lines[:ks]+body+['}']+lines[iend+1:]
open('/tmp/lms_loop1.ll','w').write('\n'.join(out))
r=subprocess.run([B,'-mtriple=rm','-O2','-filetype=obj','/tmp/lms_loop1.ll','-o','/dev/null'],capture_output=True)
print('loop1-only rc=',r.returncode)
# 另一个变体：只保留第二个循环（28..）
body2=['define dso_local noundef signext i32 @kmain() local_unnamed_addr #1 {','  br label %28']+lines[i28:iend]+['}']
out2=lines[:ks]+body2+lines[iend+1:]
open('/tmp/lms_loop2.ll','w').write('\n'.join(out2))
r=subprocess.run([B,'-mtriple=rm','-O2','-filetype=obj','/tmp/lms_loop2.ll','-o','/dev/null'],capture_output=True)
print('loop2-only rc=',r.returncode)