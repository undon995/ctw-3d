"""Reads the game's own pictures of people (4 bits per pixel) and its animation table."""
import struct
F=b''; TX={}
def load(sheets,frames):                                 # sheets: {number: bytes}
    global F
    F=frames; TX.clear()
    for t,d in sheets.items():
        lw=d[4]; W=1<<lw; H=1<<d[5]; p=d[16:]; px=bytearray(W*H); rb=W//2; n=0
        for by in range(0,H,8):
            for bx in range(0,rb,16):
                for y in range(8):
                    for x in range(16): b=p[n]; n+=1; q=(by+y)*W+(bx+x)*2; px[q]=b&15; px[q+1]=b>>4
        TX[t]=(W,H,px)
def hdr(f): o=struct.unpack_from('<H',F,f*2+2)[0]*4; return F[o:o+8],o
def layer(f,fr,l):
    h,o=hdr(f); t,a,b,u,v,hw,hh=struct.unpack_from('<H6B',F,o+8+8*(fr*h[7]+l))
    # as in the drawer: position = (a&127)*2-32, u/v high bits, sizes*2 at half-pixel texture steps
    return t,(a&127)*2-32,(b&127)*2-32,u+((a&128)<<1),v+((b&128)<<1),hw,hh
def grid(b,fr,ls=(1,0)):
    G={}
    for f in (b+1,b):
        k=hdr(f)[0][0]
        if not k: continue
        for l in ls:
            t,x0,y0,u,v,w,h=layer(f,min(fr,k-1),l); TW,TH,px=TX[t]
            for j in range(h):
                for i in range(w):
                    c=px[((v+j)%TH)*TW+(u+i)%TW]
                    if c: G[(x0//2+i,y0//2+j)]=c
    return G
