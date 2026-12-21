"""guard.py FILE START END NEWFILE [--ifndef]: replace lines START..END (1-based, inclusive) by
#ifdef __clang__ / NEWFILE lines / #else / original lines / #endif ; blank lines right after the block absorb
the added lines, the rest is compensated by '#line N' after #endif. Line count of the rest of the file kept;
EOL of the original lines and latin-1 bytes kept.
START and END are physical lines. The '#line N' it writes is the EFFECTIVE number (any earlier '#line' in the
file counted), so a second block in a file that already holds one stays right. Check with port/linecheck.py.
Gate: re-making both gamma blocks of gOGLFn.cpp in either order, gives the fixed
file byte for byte; the earlier guard.py gave the wrong #line 283 and #line 2334 (should be 278, 2317)."""
import sys
path,s,e,newf=sys.argv[1],int(sys.argv[2]),int(sys.argv[3]),sys.argv[4]
L=open(path,'rb').read().split(b'\n')
eol=b'\r' if L[s-1].endswith(b'\r') else b''
new=[x.rstrip(b'\r')+eol for x in open(newf,'rb').read().rstrip(b'\n').split(b'\n')]
orig=L[s-1:e]
def eff(phys):  # effective __LINE__ of 1-based physical line phys, honouring earlier '#line N'
    cur=1
    for x in L[:phys-1]:
        cur=int(x.split()[1]) if x.startswith(b'#line ') else cur+1
    return cur
after=eff(e+1)  # effective number of the line after the block, before the edit
block=[b'#ifdef __clang__'+eol]+new+[b'#else'+eol]+orig+[b'#endif'+eol]
extra=len(block)-len(orig)
j=e  # index of the line after the block
while extra and j<len(L)-1 and L[j].strip()==b'':
    del L[j]; extra-=1
nextno=after+(len(block)-len(orig)-extra)  # original number of the line now after the block
if extra: block.append(b'#line %d'%nextno+eol); 
L[s-1:e]=block
open(path,'wb').write(b'\n'.join(L))
print(path,'blank lines used',len(block)-len(orig)-(1 if extra else 0)-extra if not extra else len(new)+3-extra, '#line' if extra else 'no #line')
