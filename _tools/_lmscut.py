import subprocess
SRC='/mnt/d/dsh_workspace/_tmp/lmsbis/kmonly.ll'
B='/home/milo/rvv-alt/llvm-official/build-official/bin/llc'
OUT='/mnt/d/dsh_workspace/_tmp/lmsbis'
lines=open(SRC).read().splitlines()
ks=[i for i,l in enumerate(lines) if l.startswith('define') and '@kmain(' in l][0]
end=[i for i in range(ks,len(lines)) if lines[i].startswith('}')][0]
body=lines[ks:end+1]
# 找标签行，切成块
def label_of(l):
    s=l.split(';')[0].strip()
    return s if s.endswith(':') and ' ' not in s else None
blocks=[]; cur=[]; curlabel=None
for l in body[1:]:
    lab=label_of(l)
    if lab:
        if cur: blocks.append((curlabel,cur))
        curlabel=lab; cur=[l]
    else:
        cur.append(l)
if cur: blocks.append((curlabel,cur))
print('blocks:',[b[0] for b in blocks])
# 只保留 entry + 第一个循环块（到 br i1 %27 之前），并直接 ret
first_loop_end=None
for i,l in enumerate(body):
    if 'br i1 %27' in l:
        first_loop_end=i; break
print('first loop end line:',first_loop_end, body[first_loop_end] if first_loop_end else None)
body2=body[:first_loop_end+1]
body2=[b.replace('br i1 %27, label %28, label %1','ret i32 0') for b in body2]
out=lines[:ks]+body2+['}']+lines[end+1:]
p=OUT+'/loop1only.ll'
open(p,'w').write('\n'.join(out))
r=subprocess.run([B,'-mtriple=rm','-O0','-filetype=obj',p,'-o','/dev/null'],capture_output=True,text=True)
print('loop1only O0 rc=',r.returncode,'|',(r.stderr or '')[:150].replace(chr(10),' '))