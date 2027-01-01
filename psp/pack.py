# packs everything the installer needs into data.bin. Run this, then make.
import struct,sys
B='../app/parts/'; R=[l.split() for l in open(B+'recipe-1000.txt')]; M=[l.split() for l in open(B+'moves.txt')]; I=lambda x:int(x,16)
size=int(next(w[1] for w in R if w[0]=='size')); elf=int(next(w[1] for w in R if w[0]=='elf')); W=[w for w in R if w[0]=='word']; S=next(w for w in R if w[0]=='same'); P=[w for w in R if w[0]=='part']
sha=bytes.fromhex('eba6b2b693cc3a0515d382b8f9d0ac807bdda889')      # of the game's unlocked program
r=struct.pack('<2I20s5I',size,elf,sha,I(S[1]),I(S[2]),I(S[3]),len(W),len(P))+b''.join(struct.pack('<2I',I(w[1]),I(w[3])) for w in W)+b''.join(struct.pack('<12s2I',w[1].encode(),I(w[2]),I(w[3])) for w in P)
mv=[w for w in M if w[0]=='move']; st=[w for w in M if w[0]=='street']; one=lambda k:next(w[1:] for w in M if w[0]==k)
R1=r
def rec(f):
    R=[l.split() for l in open(B+f)]; W=[w for w in R if w[0]=='word']; S=next(w for w in R if w[0]=='same'); P=[w for w in R if w[0]=='part']; size=int(next(w[1] for w in R if w[0]=='size'))
    return struct.pack('<2I20s5I',size,elf,sha,I(S[1]),I(S[2]),I(S[3]),len(W),len(P))+b''.join(struct.pack('<2I',I(w[1]),I(w[3])) for w in W)+b''.join(struct.pack('<12s2I',w[1].encode(),I(w[2]),I(w[3])) for w in P)
assert rec('recipe-1000.txt')==R1; r2=rec('recipe-2000.txt')
m=struct.pack('<4I',int(one('keys')[0]),int(one('steps')[0]),len(mv),len(st))+b''.join(struct.pack('<20s5i8x2d',w[2].encode(),int(w[3]),int(w[4]),int(w[5]),int(w[1] in('idle','fight')),int(w[1] in('launch','glide','land','getin_l','getin_r','out_l','out_r')),float(w[6]),float(w[7])) for w in mv)+b''.join(struct.pack('<4i',int(w[1]),int(w[2]),int(w[3]),0) for w in st)+bytes(336*8)+struct.pack('<16i',*map(int,one('up')))
F=[('screen',open('screen.bin','rb').read()),('letters',open('letters.bin','rb').read()),('recipe',r),('moves',m),('recipe2',r2)]+[(w[1],open(B+w[1]+'.bin','rb').read()) for w in P if w[1] not in('hook','huang','far')]
h=b'CTW3'+struct.pack('<I',len(F)); at=(len(h)+20*len(F)+63)&~63; d=b''
for n,c in F: h+=struct.pack('<12s2I',n.encode(),at+len(d),len(c)); d+=c+bytes(-len(c)%64)
open('data.bin','wb').write(h+bytes(((len(h)+63)&~63)-len(h))+d); print('data',len(h)+len(d),[(n,len(c)) for n,c in F])
