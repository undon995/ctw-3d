import struct,sys,os,shutil,hashlib
src,eb,dst=sys.argv[1:]
new=open(eb,'rb').read(); assert new[:4]==b'\x7fELF'
shutil.copyfile(src,dst); f=open(dst,'r+b')
def rec(lba,size,name):
    f.seek(lba*2048); d=f.read(size); p=0
    while p<len(d):
        n=d[p]
        if n==0: p=(p//2048+1)*2048; continue
        if d[p+33:p+33+d[p+32]].split(b';')[0]==name: return lba*2048+p,struct.unpack_from('<I',d,p+2)[0],struct.unpack_from('<I',d,p+10)[0]
        p+=n
    raise SystemExit('missing '+name.decode())
f.seek(0x8000); v=f.read(2048); l,s=struct.unpack_from('<I',v,158)[0],struct.unpack_from('<I',v,166)[0]
for n in (b'PSP_GAME',b'SYSDIR'): _,l,s=rec(l,s,n)
pos,ol,os_=rec(l,s,b'EBOOT.BIN'); print('old EBOOT lba',ol,'size',os_)
f.seek(0,2); end=f.tell(); assert end%2048==0; P=os.path.join(os.path.dirname(os.path.abspath(__file__)),'../model/GAME2.PAK')
if os.path.exists(P): g2=open(P,'rb'); shutil.copyfileobj(g2,f,1<<22); g2.close(); f.write(bytes(-f.tell()%2048)); end=f.tell()
lba=end//2048
f.write(new+bytes(-len(new)%2048)); tot=f.tell()//2048
f.seek(pos+2); f.write(struct.pack('<I',lba)+struct.pack('>I',lba)+struct.pack('<I',len(new))+struct.pack('>I',len(new)))
# PSP-2000/3000: ask for their extra memory (a PSP-1000 ignores this)
f.seek(0x8000); v2=f.read(2048); _,gl,gs=rec(struct.unpack_from('<I',v2,158)[0],struct.unpack_from('<I',v2,166)[0],b'PSP_GAME'); sp,sl,ss=rec(gl,gs,b'PARAM.SFO'); f.seek(sl*2048); d=f.read(ss)
if b'MEMSIZE' not in d:
    ko,do,cnt=struct.unpack_from('<3I',d,8); E=[]
    for i in range(cnt):
        k,fm,ln,mx,o=struct.unpack_from('<HHIII',d,20+16*i); E.append((d[ko+k:].split(b'\0')[0],fm,ln,d[do+o:do+o+mx]))
    E.append((b'MEMSIZE',0x404,4,struct.pack('<I',1))); E.sort(); K=D=T=b''
    for k,fm,ln,x in E: T+=struct.pack('<HHIII',len(K),fm,ln,len(x),len(D)); K+=k+b'\0'; D+=x
    K+=bytes(-len(K)%4); d=d[:8]+struct.pack('<3I',20+len(T),20+len(T)+len(K),len(E))+T+K+D; assert len(d)<=2048
    f.seek(sl*2048); f.write(d+bytes(2048-len(d))); f.seek(sp+10); f.write(struct.pack('<I',len(d))+struct.pack('>I',len(d)))
f.seek(0x8000+80); f.write(struct.pack('<I',tot)+struct.pack('>I',tot)); f.close()
# verify by reading back
f=open(dst,'rb'); p,l2,s2=rec(l,s,b'EBOOT.BIN'); f.seek(l2*2048); assert f.read(s2)==new
g=open(src,'rb'); diff=0; off=0
while a:=g.read(1<<22):
    f.seek(off); c=f.read(len(a))
    if a!=c: diff+=sum(x!=y for x,y in zip(a,c))
    off+=len(a)
print('new lba',l2,'size',s2,'readback ok; other bytes changed in original area:',diff)
