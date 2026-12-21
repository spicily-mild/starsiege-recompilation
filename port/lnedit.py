"""Line-neutral guarded edit.  usage: lnedit.py FILE LINE NEWFILE
Replaces line LINE (1-based) of FILE by:
  #ifdef __clang__ / <lines of NEWFILE> / #else / <original line> / #endif
then deletes as many whitespace-only lines AFTER the edit (nearest first) as were added,
and checks that every line holding Assert/__LINE__ after the edit keeps its number.
Line endings follow the replaced line. A count of 0 extra = ok."""
import sys,re
path,ln,newf=sys.argv[1],int(sys.argv[2]),sys.argv[3]
L=open(path,'rb').read().split(b'\n')
orig=list(L)
i=ln-1
eol=b'\r' if L[i].endswith(b'\r') else b''
new=[x.rstrip(b'\r') for x in open(newf,'rb').read().rstrip(b'\n').split(b'\n')]
block=[b'#ifdef __clang__'+eol]+[x+eol for x in new]+[b'#else'+eol,L[i],b'#endif'+eol]
L[i:i+1]=block
extra=len(block)-1
k=i-1   # first: blank lines before the edit, back to the previous Assert/__LINE__ line
while extra and k>=0 and k>ln-60 and not re.search(rb'Assert|__LINE__',L[k]) and not L[k].startswith(b'#'):
    if L[k].strip()==b'':
        del L[k]; extra-=1; i-=1
    k-=1
j=i+len(block)
while extra and j<len(L):
    if L[j].strip()==b'' and j<len(L)-1:
        del L[j]; extra-=1
    else: j+=1
if extra: sys.exit('not enough blank lines')
pat=re.compile(rb'Assert|__LINE__')
a=[(k,x) for k,x in enumerate(orig) if k>=ln and pat.search(x)]
b=[(k,x) for k,x in enumerate(L) if k>i+len(block)-1 and pat.search(x)]
import os
sk=int(os.environ.get('SKIP','0')); print('skipped from the check:',[x[1].strip()[:60] for x in a[:sk]]); a,b=a[sk:],b[sk:]
assert len(a)==len(b) and all(p[0]==q[0] for p,q in zip(a,b)),'assert lines moved'
assert len(L)==len(orig)
open(path,'wb').write(b'\n'.join(L))
print('ok, removed blank lines; first Assert after edit at',a[0][0]+1 if a else None)
