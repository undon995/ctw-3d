# From the game's own top-down frames, find where head, hands, hips and feet are; write them as 3D targets.
import math,struct
from people import TX,hdr,layer
M=.062; ARM=.54; LEG=.86; HIP=.93; SH=.50; NECK=.55     # metres per picture pixel; limb lengths; hip->shoulder, hip->neck
SK={12,13,14}
def comps(P):
    P=set(P); o=[]
    while P:
        q=[P.pop()]; c=[]
        while q:
            a=q.pop(); c.append(a)
            for dx in(-1,0,1):
                for dy in(-1,0,1):
                    n=(a[0]+dx,a[1]+dy)
                    if n in P: P.remove(n); q.append(n)
        o.append(c)
    return sorted(o,key=lambda c:(-len(c),-max(c)[0],-max(c)[1]))      # same size: the rightmost first, so every run gives the same result
def cen(c): return (sum(a[0] for a in c)/len(c)+.5,sum(a[1] for a in c)/len(c)+.5)
def one(f,fr,l):
    t,x0,y0,u,v,w,h=layer(f,fr,l); TW,TH,px=TX[t]
    return {(x0//2+i,y0//2+j):px[((v+j)%TH)*TW+(u+i)%TW] for j in range(h) for i in range(w) if px[((v+j)%TH)*TW+(u+i)%TW]}
b8=lambda v:max(-127,min(127,round(v*64)))              # 1/64 m
def anim(V,i):
    U0,L0=276*V+i,276*V+(i+1 if i<220 else 1); nu,nl=hdr(U0)[0][0],hdr(L0)[0][0]
    if not nu or not nl: return None
    legs=[];ups=[]
    for fr in range(nl):
        a,b=one(L0,fr,0),one(L0,fr,1); a=a or b
        if not a: return None
        p=cen(list(a)); mask=set(a)|set(b); far=sorted(mask,key=lambda q:(-round(math.dist((q[0]+.5,q[1]+.5),p),6),q)); f1=far[0]
        v1=(f1[0]+.5-p[0],f1[1]+.5-p[1]); d1=math.hypot(*v1); f2=None
        for q in far:
            v=(q[0]+.5-p[0],q[1]+.5-p[1]); d=math.hypot(*v)
            if d<4.5: break
            sep=math.dist(q,f1)
            if (v[0]*v1[0]+v[1]*v1[1])/(d*d1)<.3 or sep>7.5: f2=v; break
        legs.append((p,v1,f2))
    for fr in range(nu):
        h,b=one(U0,fr,0),one(U0,fr,1)
        if not h: return None
        hc=cen(list(h)); face=sum(c in SK for c in h.values())/len(h)
        hands=[cen(c) for c in comps([q for q,c in b.items() if c in SK]) if len(c)>=2][:2]
        shirt=sum(c in(5,6,7) for c in b.values())
        core=[q for q,c in b.items() if c in(1,2) and not any(b.get((q[0]+dx,q[1]+dy),0)>2 or h.get((q[0]+dx,q[1]+dy),0)>2 for dx in(-1,0,1) for dy in(-1,0,1))]
        dark=[q for c in comps(core) if len(c)>=3 for q in c]
        ups.append((hc,face,hands,shirt,dark))
    return legs,ups
def build(V,i):
    A=anim(V,i)
    if not A: return None
    legs,ups=A; nl,nu=len(legs),len(ups); LO=[];UO=[]; gait=i in(2,4)
    for fr,(p,v1,f2) in enumerate(legs):
        hc=ups[min(nu-1,fr*nu//nl)][0]; sp=(hc[0]-p[0],hc[1]-p[1]); lean=math.hypot(*sp)*M/(NECK+.14)
        lying=lean>.62; feet=[]
        for v in (v1,f2):
            if v is None: feet.append(None); continue
            d=math.hypot(*v); e=max(0,d-(1.5 if lying else 4.2))*M*(1 if lying else .75); feet.append((v[0]/d*e*(1 if lying else .35),v[1]/d*e))
        r=max(math.hypot(*f) for f in feet if f); r=min(r,LEG*.99)
        hz=.13 if lying else max(.35,math.sqrt(max(0,LEG**2-min(r,.72)**2))+(HIP-LEG))
        if gait: hz=HIP-(.045 if i==2 else .07)
        rt=(sp[1],-sp[0]) if lying else (-1,0)          # the person's right, in picture coordinates
        n=math.hypot(*rt); rt=(rt[0]/n,rt[1]/n)
        if feet[1] is None: feet[1]=feet[0] if lying else (0,0)
        s=[f[0]*rt[0]+f[1]*rt[1] for f in feet]
        R,L=(feet[0],feet[1]) if s[0]>=s[1] else (feet[1],feet[0])
        LO.append([p[0]*M,p[1]*M,hz]+[p[0]*M+rt[0]*.09+R[0],p[1]*M+rt[1]*.09+R[1],.07]+[p[0]*M-rt[0]*.09+L[0],p[1]*M-rt[1]*.09+L[1],.07])
    for fr,(hc,face,hands,shirt,dark) in enumerate(ups):
        p=legs[min(nl-1,fr*nl//nu)][0]; hz=LO[min(nl-1,fr*nl//nu)][2]; sp=(hc[0]-p[0],hc[1]-p[1]); D=math.hypot(*sp)*M; lying=D/(NECK+.14)>.62
        up=lying and face>.22
        k=min(D/(NECK+.14),.98); s2=(sp[0]*M/D,sp[1]*M/D) if D>1e-6 else (0,1); sz=math.sqrt(1-k*k) if not lying else .12
        if i>=220 and not lying: k=min(.10,k*.35); sz=math.sqrt(1-k*k)       # weapons and riding: keep the back straight
        spine=(s2[0]*k,s2[1]*k,sz)
        rt=((sp[1],-sp[0]) if up else (-sp[1],sp[0])) if lying else (-1,0); n=math.hypot(*rt); rt=(rt[0]/n,rt[1]/n)
        # shoulders (picture coordinates, metres)
        S=[(p[0]*M+spine[0]*SH+q*rt[0]*.2,p[1]*M+spine[1]*SH+q*rt[1]*.2,hz+spine[2]*SH) for q in(1,-1)]
        H=[None,None]; pts=[(h[0]*M,h[1]*M) for h in hands]
        if len(pts)==2:
            H=pts if math.dist(pts[0],S[0][:2])+math.dist(pts[1],S[1][:2])<=math.dist(pts[1],S[0][:2])+math.dist(pts[0],S[1][:2]) else pts[::-1]
        elif pts: H[0 if math.dist(pts[0],S[0][:2])<=math.dist(pts[0],S[1][:2]) else 1]=pts[0]
        out=[]
        for q in(0,1):
            if H[q] is None: out.append((S[q][0]+rt[0]*(1-2*q)*.05,S[q][1]+rt[1]*(1-2*q)*.05+(0 if lying else .02),max(.06,S[q][2]-ARM*.97))); continue
            dx,dy=H[q][0]-S[q][0],H[q][1]-S[q][1]; d=math.hypot(dx,dy); L=ARM*(.80 if i==4 else .97); e=min(d*(.62 if i==4 else .75 if i==2 else 1),L*.99)
            z=S[q][2]-math.sqrt(L*L-e*e); g=e/d if d>1e-6 else 0
            if i>=220 and not lying: e=min(d,.50); g=e/d if d>1e-6 else 0; z=S[q][2]-.10-.32*max(0,1-e/.42)     # hands up at the gun
            out.append((S[q][0]+dx*g,S[q][1]+dy*g,max(.07,z)))
        tip=None                                        # long thin black thing sticking out past a hand = weapon
        for q in(0,1):
            if hands and H[q]:
                hp=(H[q][0]/M,H[q][1]/M); ch=(p[0]+spine[0]*SH/M,p[1]+spine[1]*SH/M)
                for a in sorted(dark):
                    a=(a[0]+.5,a[1]+.5); d=math.dist(a,hp)
                    if (1.9 if i>=220 else 3.4)<d<13 and math.dist(a,ch)>math.dist(hp,ch)+(1 if i>=220 else 1.5) and (tip is None or d>tip[0]+1e-6): tip=(d,q,((a[0]-hp[0])*M,(a[1]-hp[1])*M))
        UO.append([p[0]*M,p[1]*M,hz]+list(spine)+list(out[0])+list(out[1])+[tip[2][0],tip[2][1],tip[1]] if tip else [p[0]*M,p[1]*M,hz]+list(spine)+list(out[0])+list(out[1])+[0,0,0]); UO[-1].append(2 if up else 1 if lying else 0)
    if gait:                                            # walking and running: legs swing opposite to the arms seen in the art
        a=[u[7]-u[10] for u in UO]; n=nu; c=sum(v*math.cos(2*math.pi*j/n) for j,v in enumerate(a)); s=sum(v*math.sin(2*math.pi*j/n) for j,v in enumerate(a)); ph=math.atan2(s,c)
        st,lift,duty=(.26,.10,.60) if i==2 else (.36,.24,.38)
        for j,o in enumerate(LO):
            t=2*math.pi*j/nl-ph; bob=(.018 if i==2 else .04)*math.cos(2*t)
            o[0]=0; o[1]=0; o[2]+=-bob
            for q,sg in((3,1),(6,-1)):
                f=(t/(2*math.pi)+(.5 if sg>0 else 0))%1      # 0 = this foot lands in front
                if f<duty: y=st*(1-2*f/duty); z=.05*max(0,f/duty-.75)*4      # planted, heel comes up at the end
                else: s=(f-duty)/(1-duty); y=-st*math.cos(math.pi*s); z=.05*(1-s)+lift*math.sin(math.pi*s**.75)
                o[q]=-sg*.085; o[q+1]=y; o[q+2]=.07+z
        for j,u in enumerate(UO): u[0]=u[1]=0; u[2]=LO[min(nl-1,j*nl//nu)][2]; u[3:6]=[0,.05 if i==2 else .17,.99]
        for j,u in enumerate(UO):                       # arms swing from the shoulder, opposite to the legs
            t=2*math.pi*j/nu-ph; n=math.hypot(u[4],u[5]); sy,sz=u[4]/n*.455,u[2]+u[5]/n*.455
            for q,sg in((6,1),(9,-1)):
                c=sg*math.cos(t)
                if i==2: a=.40*c+.06; e=a+.22+.12*max(0,c)
                else: a=.70*c-.22; e=a+1.45
                u[q]=-sg*(.235 if i==2 else .20); u[q+1]=sy+.285*math.sin(a)+.275*math.sin(e); u[q+2]=sz-.285*math.cos(a)-.275*math.cos(e)
    if i==0:                                            # standing: the art is seen from above, so give it an even, relaxed stance
        LO=[[0,0,HIP-.01, -.115,.03,.07, .11,-.03,.07]]; UO=[[0,0,HIP-.01, 0,.02,.999, -.235,.05,HIP-.095, .235,.05,HIP-.095, 0,0,0,0]]
    return LO,UO
def water(V,i):
    # floating in the water: the art shows only head, shoulders and arms; the rest hangs below the surface
    HZ=-.30; LO=[];UO=[]; nu=hdr(276*V+i)[0][0]; nl=max(1,hdr(276*V+i+1)[0][0]); keep=[None,None]
    for fr in range(nu):
        h,b=one(276*V+i,fr,0),one(276*V+i,fr,1); hc=cen(list(h)) if h else (0,0); out=[]
        pts=[cen(c) for c in comps([q for q,c in b.items() if c in SK]) if len(c)>=2][:2]
        for q,sg in((0,-1),(1,1)):                      # 0 = right hand, on the left of the picture
            m=[p for p in pts if (p[0]-hc[0])*sg>1]; S=(sg*.2,.06,HZ+.455)
            if m: keep[q]=((m[0][0]-hc[0])*M,(m[0][1]-hc[1])*M)
            t=keep[q] or (sg*.55,.12); dx,dy=t[0]-S[0],t[1]-S[1]; d=math.hypot(dx,dy) or 1; e=min(d,ARM*.9)
            out+=[S[0]+dx/d*e,S[1]+dy/d*e,S[2]-(.05 if m else .16)]
        UO.append([0,0,HZ,0,.13,.99]+out+[0,0,0,0])
    for fr in range(nl):
        t=2*math.pi*fr/nl; LO.append([0,0,HZ,-.13,.20*math.sin(t)-.05,HZ-.70,.13,-.20*math.sin(t)-.05,HZ-.70])
    return LO,UO
def fists(i,n):
    # fighting: seen from above the art hides the fists, so the stance is made by hand: right fist at the cheek, left one in front
    HZ=HIP-.07; mix=lambda a,b,t:[p+(q-p)*t for p,q in zip(a,b)]; UO=[]
    R,L,RP,LP=(-.10,.21,.55),(.09,.37,.49),(-.03,.72,.50),(.03,.72,.50)      # guard and full punch, from the hip
    jab,cross={104:([0]*n,[0]*n),233:([.6,.9,1,1,.7,.35,0],[0]*n),243:([0]*n,[0,.45,1,1,.9,.5,.1])}[i]
    for f in range(n):
        b=.012*math.sin(2*math.pi*f/max(1,n-1)) if i==104 else 0; p=max(jab[f],cross[f]); s=.15+.14*p
        r,l=mix(R,RP,cross[f]),mix(L,LP,jab[f]); UO.append([0,0,HZ+b,0,s,math.sqrt(1-s*s)]+[r[0],r[1],HZ+r[2]+b,l[0],l[1],HZ+l[2]+b]+[0,0,0,0])
    return UO
def stance(n): return [[0,0,HIP-.07+.012*math.sin(2*math.pi*f/max(1,n-1)),-.15,-.20,.07,.12,.22,.07] for f in range(n)]
def leap(i,n,legs):
    # the dodge button: the game slides him along the ground on his belly. Here he jumps (60/61), lands and runs on (58/59)
    out=[]; s=lambda t:t*t*(3-2*t); RL,RU=build(1,4) or build(0,4); mix=lambda a,b,t:[p+(q-p)*t for p,q in zip(a,b)]
    for f in range(n):                                  # one jump over both: 3 frames up, 2 down, land, run on
        up=[0,.72,1][min(f,2)] if i==60 else [.78,.30,0][f] if f<3 else 0; hz=(.72 if i==58 and f>=2 else .84)+.52*up; k=up**.5
        L=[0,0,hz,-.09,-.12-.20*up,.07+.60*up,.09,.12+.20*up,.07+.76*up]
        U=[0,0,hz,0,.14+.10*k,0,-.26-.10*k,.10+.12*k,hz+.10+.38*k,.26+.10*k,.10+.22*k,hz+.10+.38*k]
        if i==58 and f>2:
            q=s(min(1,(f-2)/2)); t=(f-2)/max(1,n-3); a=RL[int(t*1.1*len(RL))%len(RL)]; b=RU[int(t*1.1*len(RU))%len(RU)][:12]; L=mix(L,a,q); U=mix(U,b,q)
        U[5]=math.sqrt(1-min(.9,U[3]**2+U[4]**2)); out.append(L if legs else U+[0,0,0,0])
    return out
def car(i):
    # getting in and out: from above the roof hides most of it, so these are made by hand. The car is on his right (-x), its front ahead (+y).
    # each frame: hip x,y,z; spine x,y; right hand, left hand (from the hip); right foot, left foot (from the ground)
    seat=[0,-.10,.50, 0,-.10, -.14,.40,.34, .14,.40,.34, -.11,.55,.20, .11,.58,.20]
    F={6:[[0,0,.90, -.06,.06, -.42,.30,.10, .25,.05,-.08, -.10,-.05,.07, .11,.10,.07],            # opens the door
          [-.02,.02,.88, -.16,.12, -.52,.20,.06, .26,.04,-.07, -.12,-.04,.07, .11,.14,.07],
          [.03,-.03,.88, -.08,.10, -.46,.12,.08, .26,.06,-.07, -.12,-.04,.07, .14,-.12,.07],
          [.06,-.04,.89, -.02,.06, -.30,.20,.12, .26,.08,-.06, -.08,-.10,.07, .20,-.08,.07],
          [.03,0,.90, 0,.05, -.22,.32,.18, .25,.10,-.04, -.10,.06,.07, .13,-.06,.07]],
       12:[[-.02,0,.88, -.08,.12, -.25,.34,.24, .26,.25,.10, -.14,.14,.10, .12,-.06,.07],          # climbs in; the game shows only the first 2.2 frames
          [-.26,0,.74, -.24,.28, -.24,.40,.28, .30,.30,.22, -.52,.34,.26, .02,.02,.07],
          [-.66,-.05,.53, -.06,.10, -.14,.40,.34, .26,.36,.30, -.76,.50,.20, -.46,.34,.22],
          [-.75,-.08,.50, 0,-.05, -.14,.40,.34, .14,.40,.34, -.86,.55,.20, -.64,.56,.20],
          seat],
       14:[seat,                                                                                 # climbs out and shuts the door
          [0,-.08,.54, .06,.06, -.14,.38,.32, .26,.36,.28, -.11,.52,.20, .26,.30,.18],
          [0,-.02,.64, .14,.26, -.16,.34,.26, .34,.30,.22, -.12,.40,.18, .24,.10,.07],
          [.02,0,.78, .12,.26, -.20,.30,.18, .34,.26,.18, -.14,.20,.16, .20,.10,.07],
          [.03,0,.88, .04,.12, -.24,.22,.04, .30,.18,.06, -.08,.02,.07, .16,.10,.07],
          [.03,0,.90, -.04,.05, -.34,.24,.16, .26,.06,-.05, -.09,-.04,.07, .14,.08,.07],
          [.02,.02,.89, -.12,.14, -.50,.26,.14, .26,.02,-.06, -.10,.10,.07, .12,-.10,.07],
          [0,0,.90, -.03,.05, -.27,.10,-.04, .25,.04,-.08, -.10,.03,.07, .11,-.02,.07]]}[i]
    if i==14:                                           # the game moves him out before the door is open: stay in the seat longer
        for a,o in zip(F,(-.40,-.62,-.78,-.62,-.25)): F[F.index(a)]=[v+(o if k in(0,11,14) else 0) for k,v in enumerate(a)]
    U=[[a[0],a[1],a[2],a[3],a[4],math.sqrt(1-a[3]**2-a[4]**2)]+[a[k]+a[(k-5)%3] for k in range(5,11)]+[0,0,0,0] for a in F]
    return [a[:3]+a[11:17] for a in F],U
def ride(i,n):
    # on a motorcycle: the game draws him at the handlebars and from above he looks flat, so this is made by hand:
    # hips on the seat behind that spot, hands on the bars, feet on the pegs, back leaning forward (lower at speed)
    s=lambda t:t*t*(3-2*t); mix=lambda a,b,t:[p+(q-p)*t for p,q in zip(a,b)]
    def sit(lean): return [0,-.76,.63,-.22,-.72,.02,.22,-.72,.02],[0,-.76,.63,0,lean,math.sqrt(1-lean*lean),-.45,.13,1.08,.45,.13,1.08,0,0,0,0]
    L,U=sit(.46 if i in(164,166) else .45 if i==90 else .58)
    if i!=90: return [L]*n,[U]*n
    l0=[-.45,-.67,.55,-.55,-.70,-.25,-.05,-.70,.30]; u0=[-.45,-.67,.55,.10,.40,.91,-.45,.13,1.08,.40,.13,1.08,0,0,0,0]       # swings the leg over
    return [mix(l0,L,s(f/max(1,n-1))) for f in range(n)],[mix(u0,U,s(f/max(1,n-1))) for f in range(n)]
def make():
    # ids below 220 come in pairs (even = upper body, odd = its legs); from 220 on everything is an upper body, except 275
    data=bytearray(); idx=[(0xFFFF,0)]*276; W=[]
    def keep(k,n,b):                                     # the same poses are stored only once
        o=data.find(b)
        if o<0: o=len(data); data.extend(b)
        idx[k]=(o,n)
    def legs_out(k,L): keep(k,len(L),b''.join(bytes(b8(v)&255 for v in o) for o in L))
    def ups_out(k,U):
        keep(k,len(U),b''.join(bytes([b8(v)&255 for v in u[:3]]+[round(v*127)&255 for v in u[3:6]]+[b8(v)&255 for v in u[6:14]]+[int(u[14])|int(u[15])<<1]) for u in U))
        if any(u[12] or u[13] for u in U): W.append(k)
    for i in list(range(0,220,2))+list(range(220,275)):
        r=None
        for V in(1,0):
            if not r and hdr(276*V+i)[0][0]: r=water(V,i) if i in(144,152,218) else build(V,i)
        if not r: continue
        if i in(6,8,12,14): r=car(6 if i==8 else i)
        if i in(58,60): r=(leap(i,len(r[0]),1),leap(i,len(r[1]),0))
        if i in(90,92,164,166,212): r=ride(i,len(r[1])); r=(r[0][:1]*max(1,hdr(276*V+i+1)[0][0]) if i!=90 else r[0],r[1])
        if i in(104,233,243): r=(stance(len(r[0])),fists(i,len(r[1])))
        if i<220: legs_out(i+1,r[0])
        ups_out(i,r[1])
    def onlylegs(k):                                     # leg frames without a matching upper body: feet from the picture, body upright
        out=[]
        for fr in range(hdr(276+k)[0][0]):
            a,b=one(276+k,fr,0),one(276+k,fr,1); p=cen(list(a or b)); q=[c for c in b if math.dist((c[0]+.5,c[1]+.5),p)>4]
            R=[c for c in q if c[0]+.5<p[0]] or [(p[0]-2,p[1])]; L=[c for c in q if c[0]+.5>=p[0]] or [(p[0]+2,p[1])]; f=[min(s,key=lambda c:(-round(math.dist(c,p),6),c)) for s in(R,L)]
            out.append([0,0,HIP-.03]+[-.13,max(-.28,min(.28,(f[0][1]-p[1])*M*.7)),.07]+[.13,max(-.28,min(.28,(f[1][1]-p[1])*M*.7)),.07])
        return out
    if hdr(276+275)[0][0]: legs_out(275,onlylegs(275))
    return b''.join(struct.pack('<2H',*q) for q in idx),bytes(data)
