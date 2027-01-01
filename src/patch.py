import struct,sys
src,hookbin,dst=sys.argv[1:]
b=bytearray(open(src,'rb').read()); h=open(hookbin,'rb').read()
T0,O0=0x08804040,0x1018; SITE=0x088559AC; CODE=0x08DA3C00; ROOM=0x24000
assert struct.unpack_from('<2I',b,SITE-T0+O0)==(0x27BDFE50,0xAFB00194),'different game version'
t,off,va,pa,fs,ms,fl,al=struct.unpack_from('<8I',b,84)
assert (off,va,fs,ms)==(0x385000,0x08BC7FA0,0x110,0x1DBC28) and va+ms<=CODE
new=bytearray(CODE+ROOM-va); new[:fs]=b[off:off+fs]
assert len(h)<=ROOM; new[CODE-va:CODE-va+len(h)]=h
struct.pack_into('<2I',b,SITE-T0+O0,0x08000000|(CODE>>2&0x3FFFFFF),0)
PROC=int(open('process.addr').read(),16)
for vt,fn in ((0x8B74A50,0x88CA5C4),(0x8B749D8,0x88C91C0),(0x8B74AC8,0x88CD17C),(0x8B7E00C,0x89AF35C)):
    o=vt+68-T0+O0; assert struct.unpack_from('<I',b,o)[0]==fn; struct.pack_into('<I',b,o,PROC)
o=0x89B1F8C-T0+O0; assert struct.unpack_from('<I',b,o)[0]==0x0C000000|(0x89B1AFC>>2&0x3FFFFFF)
struct.pack_into('<I',b,o,0x0C000000|(int(open('tilt_site.addr').read(),16)>>2&0x3FFFFFF))
o=0x89B2770-T0+O0; assert struct.unpack_from('<I',b,o)[0]==0x0C000000|(0x89E1824>>2&0x3FFFFFF)
struct.pack_into('<I',b,o,0x0C000000|(int(open('finish.addr').read(),16)>>2&0x3FFFFFF))
o=0x8A617D8-T0+O0; assert struct.unpack_from('<I',b,o)[0]==0x0C000000|(0x89E06E4>>2&0x3FFFFFF)
struct.pack_into('<I',b,o,0x0C000000|(int(open('visible.addr').read(),16)>>2&0x3FFFFFF))
o=0x8A61D50-T0+O0; assert struct.unpack_from('<I',b,o)[0]==0x0C000000|(0x8A616FC>>2&0x3FFFFFF)
struct.pack_into('<I',b,o,0x0C000000|(int(open('cuts.addr').read(),16)>>2&0x3FFFFFF))
o=0x8A61D68-T0+O0; assert struct.unpack_from('<I',b,o)[0]==0x0C000000|(0x89E0720>>2&0x3FFFFFF)
struct.pack_into('<I',b,o,0x0C000000|(int(open('cutter.addr').read(),16)>>2&0x3FFFFFF))
for q in (0x89C62F8,0x89C990C):
    o=q-T0+O0; assert struct.unpack_from('<I',b,o)[0]==0x0C000000|(0x8AE2CD0>>2&0x3FFFFFF)
    struct.pack_into('<I',b,o,0x0C000000|(int(open('let_go.addr').read(),16)>>2&0x3FFFFFF))
o=0x88D2318-T0+O0; assert struct.unpack_from('<I',b,o)[0]==0x0C000000|(0x8A8DF20>>2&0x3FFFFFF)
struct.pack_into('<I',b,o,0x0C000000|(int(open('haze.addr').read(),16)>>2&0x3FFFFFF))
o=0x8921C34-T0+O0; assert struct.unpack_from('<I',b,o)[0]==0x0C000000|(0x8B35374>>2&0x3FFFFFF)
struct.pack_into('<I',b,o,0x0C000000|(int(open('pads.addr').read(),16)>>2&0x3FFFFFF))
for site in (0x8AB7BA4,0x8944D44):                   # vehicles and their lights: motorcycles are drawn smaller
    o=site-T0+O0; assert struct.unpack_from('<I',b,o)[0]==0x0C000000|(0x89450DC>>2&0x3FFFFFF)
    struct.pack_into('<I',b,o,0x0C000000|(int(open('smaller.addr').read(),16)>>2&0x3FFFFFF))
for site in (0x885F63C,0x8865BCC,0x88C2E40,0x8A7BE80,0x8AD5A90):      # shadows of vehicles
    o=site-T0+O0; assert struct.unpack_from('<I',b,o)[0]==0x0C000000|(0x8AB7BB8>>2&0x3FFFFFF)
    struct.pack_into('<I',b,o,0x0C000000|(int(open('shadow.addr').read(),16)>>2&0x3FFFFFF))
o=0x8A61C40-T0+O0; assert struct.unpack_from('<2I',b,o)==(0x12C00005,0)
struct.pack_into('<I',b,o,0x12C00035)                 # see-through pieces: go where the others are cut
# black floor and black things near the docks: this depth was shifted with its sign (sra), it has to be without (srl)
o=0x8855C6C-T0+O0; assert struct.unpack_from('<I',b,o)[0]==0x00052AC3; struct.pack_into('<I',b,o,0x00052AC2)
# the glow around bright things at night: the game adds it at full strength and then doubles it, which at street level burns out the lit signs
for site,old,now in ((0x890FE24,0x3C09E100,0x3C09E028),(0x890FE34,0x2529FFFF,0x35292828),(0x890FE5C,0x3C09C901,0x3C09C900)):
    o=site-T0+O0; assert struct.unpack_from('<I',b,o)[0]==old,hex(site); struct.pack_into('<I',b,o,now)
no=(len(b)+0xFFF)&~0xFFF; b+=bytes(no-len(b)); b+=new
struct.pack_into('<8I',b,84,t,no,va,pa,len(new),len(new),fl,al)
import os
if os.path.exists('npc.dat') and os.path.exists('npc_at.addr') and open('npc_at.addr').read().strip():
    for i_,n_ in enumerate(('npc.dat','npc1.dat')):      # the people in the street
        b+=bytes(-len(b)%2048); struct.pack_into('<I',b,no+int(open('npc_at.addr').read(),16)+4*i_-va,len(b)); b+=open(n_,'rb').read()
if os.path.exists('guns.dat') and os.path.exists('guns_at.addr') and open('guns_at.addr').read().strip():
    for i_,n_ in enumerate(('guns.dat','guns1.dat')):
        b+=bytes(-len(b)%2048); struct.pack_into('<I',b,no+int(open('guns_at.addr').read(),16)+4*i_-va,len(b)); b+=open(n_,'rb').read()
if os.path.exists('huang.dat') and os.path.exists('blob_at.addr') and open('blob_at.addr').read().strip():
    b+=bytes(-len(b)%2048); struct.pack_into('<I',b,no+int(open('blob_at.addr').read(),16)-va,len(b)); b+=open('huang.dat','rb').read()      # the player's model, read in while the game runs
# PSP-2000/3000 only: the game's store of memory keeps its usual size, the rest is ours; and its main loop goes through turns()
o=0x89399f8-T0+O0
while struct.unpack_from('<I',b,o)[0]!=(0x0C000000|(0x8B3516C>>2&0x3FFFFFF)): o+=4; assert o<0x8939A20-T0+O0
struct.pack_into('<I',b,o,0x0C000000|(int(open('memory_left.addr').read(),16)>>2&0x3FFFFFF))
o=0x8932BA0-T0+O0; assert struct.unpack_from('<I',b,o)[0]==0x0C000000|(0x88CFBF0>>2&0x3FFFFFF); struct.pack_into('<I',b,o,0x0C000000|(int(open('turns.addr').read(),16)>>2&0x3FFFFFF))
o=0x88D27B4-T0+O0; assert struct.unpack_from('<I',b,o)[0]==0x0C000000|(0x887A1C4>>2&0x3FFFFFF); struct.pack_into('<I',b,o,0x0C000000|(int(open('move_on.addr').read(),16)>>2&0x3FFFFFF))
o=0x88D27D4-T0+O0; assert struct.unpack_from('<I',b,o)[0]==0x00A0F809; struct.pack_into('<I',b,o,0x0C000000|(int(open('move_rest.addr').read(),16)>>2&0x3FFFFFF))     # what to call is in $a1 already
A=lambda n:int(open(n+'.addr').read(),16)
def call(site,old,new_):
    o=site-T0+O0; assert struct.unpack_from('<I',b,o)[0]==0x0C000000|(old>>2&0x3FFFFFF),hex(site); struct.pack_into('<I',b,o,0x0C000000|(A(new_)>>2&0x3FFFFFF))
for site,old,new_ in ((0x890D68C,0x8B35364,'idle'),(0x890D2F4,0x8B35364,'idle'),(0x890D2E4,0x8B3526C,'idle_us'),(0x890D200,0x8B3526C,'idle_us'),(0x890D77C,0x8B353A4,'sent'),(0x890E470,0x8B353A4,'sent'),
    (0x890D614,0x8B352EC,'list_done'),(0x890E154,0x8A75558,'unlock'),(0x890D3B8,0x890E178,'pick'),(0x8A75370,0x8A77650,'copied_a'),(0x8A9B41C,0x8A9C884,'copied_b'),(0x8A7540C,0x890D87C,'copy_screen'),(0x88D2420,0x89F04D4,'scene'),(0x8A8163C,0x89100C0,'beam'),(0x89ABC6C,0x899A874,'last_look'),(0x89BF8AC,0x89F72CC,'drop_site'),(0x8967004,0x8967130,'flash'),(0x8A63C44,0x8AA3D24,'strolling'),(0x89A49E4,0x8AA3D24,'strolling'),(0x89F4968,0x8B1A750,'ahead_x'),(0x89F498C,0x8B1A750,'ahead_y'),(0x88D0B6C,0x89F68B4,'street_room'),(0x89F30B4,0x89385BC,'cell_room'),(0x89F19B0,0x89F1AEC,'cell_part'),(0x89F2C38,0x89F7360,'cell_ask'),(0x8857C54,0x8B350E4,'opens'),(0x8857D00,0x8B350E4,'opens'),(0x88BCE08,0x8B350E4,'opens'),(0x88BE2E0,0x8B350E4,'opens'),(0x8A893BC,0x8B350E4,'opens'),(0x8A893D0,0x8B350E4,'opens')): call(site,old,new_)
if not (os.path.exists('probes.addr') and open('probes.addr').read().strip()): call(0x88D2864,0x890D87C,'copy_screen')
o=0x890CF84-T0+O0; assert struct.unpack_from('<I',b,o)[0]==0x3C040891 and struct.unpack_from('<I',b,o+8)[0]==0x2484E4F8,[hex(x) for x in struct.unpack_from('<4I',b,o)]
d=A('drawn'); struct.pack_into('<I',b,o,0x3C040000|((d+0x8000)>>16)); struct.pack_into('<I',b,o+8,0x24840000|(d&0xFFFF))
if os.path.exists('probes.addr') and open('probes.addr').read().strip():      # test builds: measure what a picture costs
    o=0x890CF78-T0+O0; assert struct.unpack_from('<I',b,o)[0]==0x3C040891 and struct.unpack_from('<I',b,o+4)[0]==0x2484E4A8,[hex(x) for x in struct.unpack_from('<2I',b,o)]
    d=A('signalled'); struct.pack_into('<I',b,o,0x3C040000|((d+0x8000)>>16)); struct.pack_into('<I',b,o+4,0x24840000|(d&0xFFFF))
    for i,l in enumerate(open('sites.txt')):
        site,to=(int(x,16) for x in l.split()); o=site-T0+O0; assert struct.unpack_from('<I',b,o)[0]==0x0C000000|(to>>2&0x3FFFFFF),hex(site); struct.pack_into('<I',b,o,0x0C000000|((A('probes')+8*i)>>2&0x3FFFFFF))
    k=0
    for a in range(0x8AE4648,0x8AE4790,4):                 # the drawing of one thing, whatever it is
        o=a-T0+O0
        if struct.unpack_from('<I',b,o)[0]==0x00C0F809 and struct.unpack_from('<I',b,o-12)[0]==0x24A40040: struct.pack_into('<I',b,o,0x0C000000|(A('each')>>2&0x3FFFFFF)); k+=1
    print('drawing calls',k)
B=bytearray(open('big.bin','rb').read()); b+=bytes(-len(b)%2048); D=open('far.dat','rb').read() if os.path.exists('far.dat') else b''
struct.pack_into('<2I',B,int(open('big_info.h').read().split()[-1],16)-0x0A400000+56,len(b)+(len(B)+2047&~2047),len(D))      # where the simpler shapes are
for nm,v in (('big_at',len(b)),('big_size',len(B))): struct.pack_into('<I',b,no+int(open(nm+'.addr').read(),16)-va,v)
b+=B; b+=bytes(-len(b)%2048); b+=D; print('extra part',len(B))
open(dst,'wb').write(b); print('hook bytes',len(h),'EBOOT.BIN size',len(b))