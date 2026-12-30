"""Cuts the two 64x64 skins for the 3D people out of the game's own pictures."""
from people import grid
W=H=64
def art(t,fr,rows,c0,c1):                                # rows: list of printed rows (0 = top of the frame); returns the trimmed rows
    G=grid(t,fr); x0=min(x for x,y in G); y1=max(y for x,y in G); out=[]
    for r in rows:
        l=[G.get((x0+c,y1-r),0) for c in range(c0,c1+1)]; k=[n for n,c in enumerate(l) if c>1]
        if k:                                            # leftover outline inside the cut takes the nearest original colour
            l=l[k[0]:k[-1]+1]; g=[n for n,c in enumerate(l) if c>1]; out.append([c if c>1 else l[min(g,key=lambda q:abs(q-n))] for n,c in enumerate(l)])
    return out
def turn(t,fr,rows,cols):                                # a head lying on its side, turned upright (hair, on the right, goes to the top)
    G=grid(t,fr); x0=min(x for x,y in G); y1=max(y for x,y in G); out=[]
    for c in reversed(cols):
        l=[G.get((x0+c,y1-r),0) for r in rows]; k=[n for n,q in enumerate(l) if q>1]
        if k: out.append([q or 1 for q in l[k[0]:k[-1]+1]])
    return out
def fit(rows,w,h,mirror=False):
    o=[]
    for j in range(h):
        r=rows[int((j+.5)*len(rows)/h)]; r=[r[int((q+.5)*len(r)/w)] for q in range(w)]; o.append(r[::-1] if mirror else r)
    return o
def paste(T,x,y,rows):
    for j,r in enumerate(rows):
        for q,c in enumerate(r): T[y+len(rows)-1-j][x+q]=c
def around(front,back,w,h):                              # wrap: back centre at u 0, front centre in the middle
    f=fit(front,w//2,h,True); b=fit(back,w//2,h,True); q=w//4
    return [B[q:]+F+B[:q] for F,B in zip(f,b)]
def skin(woman):
    T=[[1]*W for _ in range(H)]; sleeve=lambda rows: [r for r in rows if not set(r)-{3,4}] or rows; R=lambda a,b: list(range(a,b+1)) if a<=b else list(range(a,b-1,-1))
    if woman:
        front=art(88,99,R(25,14),6,14); back=art(90,99,BACKW[0],*BACKW[1]); face=turn(26,99,R(1,4),R(21,26)); hair=art(90,99,HAIRW[0],*HAIRW[1])
        arm=art(26,99,R(11,16),21,26); fore=art(26,99,R(14,17),21,26); hand=art(26,99,R(18,20),21,26); leg=art(88,99,R(16,3),2,8); neck=art(88,99,R(26,27),10,14)
    else:
        front=art(276+88,99,R(26,15),7,20); back=art(276+84,0,R(8,18),4,15); face=turn(276+26,99,R(1,5),R(23,28)); hair=art(276+84,0,R(2,8),7,11)
        arm=art(276+26,99,R(13,16),21,28); fore=art(276+26,99,R(14,17),21,28); hand=art(276+26,99,R(18,20),21,28); leg=art(276+88,99,R(12,3),1,9); neck=art(276+88,99,R(26,27),12,15)
    arm=sleeve(arm); fore=sleeve(fore) if not woman else fore
    hand=[[c if c>11 else min((q for q in r if q>11),default=13) for c in r] for r in hand if any(c>11 for c in r)]
    dbl=lambda rows,w,h: [a+a[::-1] for a in fit(rows,w//2,h)]
    cloth=lambda rows: [r for r in rows if sum(c in(10,11) for c in r)*2<len(r)] or rows      # the jacket hangs over the trousers
    front=cloth(front); back=cloth(back)
    paste(T,0,0,around(front,back,32,14)); paste(T,32,0,around(face,hair,20,9)); paste(T,52,0,dbl(neck,8,4)); paste(T,52,4,dbl(hand,8,4))
    paste(T,0,22,dbl(arm,8,8)); paste(T,0,16,dbl(fore,8,6)); paste(T,8,16,dbl(leg,12,16))
    return T                                             # shoes and guns: the solid outline black the game draws them in
BACKW=(range(14,23),(5,10)); HAIRW=(range(8,14),(6,10))
def swz(T):
    row=[bytes((T[y][x]|T[y][x+1]<<4) for x in range(0,W,2)) for y in range(H)]; o=b''
    for by in range(0,H,8):
        for bx in range(0,W//2,16):
            for y in range(8): o+=row[by+y][bx:bx+16]
    return o
def make():
    return b''.join(bytes((4,0,0,0,6,6,0,1))+bytes(8)+swz(skin(w)) for w in (1,0))
