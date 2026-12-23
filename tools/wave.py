# Draws the wave loop as palette-indexed frames. Units: a 32x32 grid.
import numpy as np, math, sys
from PIL import Image, ImageDraw
PAL=[(0,0,0),(255,255,255),(150,225,255),(50,165,240),(20,85,205),(8,30,120),(70,70,140),(235,170,90),(110,60,30),(4,14,70)]
WHITE,PALE,CYAN,BLUE,NAVY,FUJI,TAN,WOOD,DEEP=1,2,3,4,5,6,7,8,9
K=16
def cr(P,n):  # smooth curve through points
    P=np.array(P,float); P=np.vstack([2*P[0]-P[1],P,2*P[-1]-P[-2]]); out=[]
    m=len(P)-3
    for q in np.linspace(0,m,n):
        i=min(int(q),m-1); t=q-i; a,b,c,d=P[i:i+4]
        out.append(.5*(2*b+(c-a)*t+(2*a-5*b+4*c-d)*t*t+(3*b-a-3*c+d)*t**3))
    return np.array(out)
def mix(a,b,u): return [(p[0]+(q[0]-p[0])*u,p[1]+(q[1]-p[1])*u) for p,q in zip(a,b)]
def ss(v): v=min(1,max(0,v)); return v*v*(3-2*v)
def frame(ph):
    im=Image.new('P',(32*K,32*K),0); d=ImageDraw.Draw(im)
    poly=lambda P,c:d.polygon([(float(x)*K,float(y)*K) for x,y in P],fill=c)
    disc=lambda x,y,r,c:d.ellipse([(x-r)*K,(y-r)*K,(x+r)*K,(y+r)*K],fill=c)
    w=2*math.pi*ph
    u=.5-.5*math.cos(w); u2=.5-.5*math.cos(w-.5)   # the tip lags the crest
    # mountain
    poly([(18.5,22),(23.5,16.2),(28.5,22)],FUJI); poly([(21.9,18.1),(23.5,16.2),(25.1,18.1),(24.2,17.8),(23.5,18.8),(22.7,17.8)],WHITE)
    # sea behind
    def sea(y0,amp,k,sp,cols,step):
        for j,c in enumerate(cols):
            top=[(x,y0+j*step+amp*math.sin(k*x-w*sp+j*.5)) for x in np.linspace(-1,33,60)]
            poly(top+[(33,33),(-1,33)],c)
    sea(21.6,.5,.35,1,[PALE,BLUE,NAVY],1.0)
    # the great wave
    lo_o=[(-8,20),(-2,14.5),(2,10.5),(6,8.2),(10,8.0),(13,10),(14,13)]
    hi_o=[(-8,18),(-2,11.5),(3,6.2),(8,2.8),(14,3.2),(19,7),(20.5,12)]
    lo_i=[(19,34),(13.5,27),(9.5,22),(8,17.5),(8.6,14),(10.8,12.4),(13,13)]
    hi_i=[(21,34),(16,27),(11.8,21),(10.3,15.5),(11.8,10.8),(15.5,9),(18.6,11.6)]
    n=70; s=np.linspace(0,1,n)[:,None]
    uu=u*(1-s)+u2*s
    O=cr(lo_o,n)*(1-uu)+cr(hi_o,n)*uu; I=cr(lo_i,n)*(1-uu)+cr(hi_i,n)*uu
    poly(list(O)+list(I[::-1])+[(-8,34)],NAVY)
    L=lambda f:O+(I-O)*f
    # stripes following the curve
    for a,b,c in [(.0,.24,PALE),(.24,.36,CYAN),(.36,.46,NAVY),(.46,.58,CYAN),(.58,.68,BLUE),(.68,.77,NAVY),(.77,.88,CYAN),(.88,1,DEEP)]:
        wob=.022*np.sin(np.linspace(0,9,n)-w*2)[:,None]
        A=L(a+wob if a>0 else 0*wob); B=L(b+wob if b<1 else 0*wob+1)
        poly(list(A)+list(B[::-1]),c)
    # thick foam on the crest, thickest at the hook
    e=int(n*.22); th=np.interp(np.linspace(0,1,n),[0,.25,.6,1],[0,.10,.30,.55])[:,None]
    poly(list(O[e:])+list((O+(I-O)*np.minimum(1,th*1.45))[e:][::-1]),PALE)
    poly(list(O[e:])+list((O+(I-O)*th)[e:][::-1]),WHITE)
    for j,q in enumerate(np.linspace(.26,.99,13)):
        x,y=O[int(q*(n-1))]; disc(x,y,.75+.35*math.sin(w*2+j*2.1),WHITE)
    # claws hanging from the hook
    for j,q in enumerate([.60,.72,.86,1.0]):
        i=int(q*(n-1)); x,y=I[i]*.55+O[i]*.45
        ln=(2.0+1.6*u2)*(1 if j%2 else .8); a=math.radians(62+j*8-22*u2)
        for f in np.linspace(0,1,8):
            X=x+ln*f*math.cos(a)*(.8 if j>1 else .25); Y=y+ln*f*math.sin(a)+.5*f*f
            disc(X,Y,.75*(1-.45*f),WHITE)
    # spray thrown off the hook
    for j in range(9):
        t=(ph*1+j/9*.45+.30)%1; t=(t-.75)/.25*1.0
        if 0<t<1:
            tx,ty=O[-1]; h=(j*37%17)/17
            disc(tx+.5+5.5*t*(.4+h),ty-3*t*(1-h)+7*t*t-1+j%3,.55,WHITE)
    # the smaller wave in front, rising as the big one draws back
    v=.5-.5*math.cos(w+2.2); px=8+3*math.sin(w-.6)*.6; py=22.3-2.2*v
    fr=cr([(-6,27),(-1,26),(px-4,py+2.6),(px,py),(px+3.6,py+2.6),(px+8,27.2),(25,28.2),(30,25.5),(36,20)],80)
    bump=np.array([0,1.])
    for dy,c in [(0,WHITE),(1.3,PALE),(2.3,CYAN),(3.4,NAVY),(5.4,BLUE),(7.0,NAVY)]:
        poly([(x,y+dy*(1+.08*math.sin(x*.8-w*2))) for x,y in fr]+[(36,40),(-6,40)],c)
    # boat riding the trough behind the front swell
    bx=22+1.2*math.sin(w); i=int(np.argmin(abs(fr[:,0]-bx))); by=fr[i,1]-.3; sl=.18*math.sin(w+1)-.05
    R=lambda x,y:(bx+x-y*sl,by+y+x*sl)
    poly([R(-4.6,-1.5),R(-3,-.4),R(3,-.4),R(4.6,-1.5),R(3.2,.9),R(-3.2,.9)],TAN)
    poly([R(-3,.2),R(3,.2),R(2.8,.9),R(-2.8,.9)],WOOD)
    for k in(-1.7,0,1.7): x,y=R(k,-.9); disc(x,y,.6,WHITE)
    return np.array(im)
def down(a,N):
    b=32*K//N; a=a.reshape(N,b,N,b).swapaxes(1,2).reshape(N,N,-1)
    cnt=np.stack([(a==c).sum(-1)*(1.15 if c==WHITE else 1) for c in range(len(PAL))],-1); return cnt.argmax(-1)
def show(ix):
    N=len(ix); out=np.zeros((N,N,3),np.uint8); P=np.array(PAL)
    for y in range(N):
        t=(y+.5)/N; A,B,C=np.array((6,12,60)),np.array((24,60,150)),np.array((235,140,110))
        s=A+(B-A)*min(1,t/.42) if t<.42 else B+(C-B)*min(1,(t-.42)/.26); out[y]=s
    m=ix>0; out[m]=P[ix[m]]; return Image.fromarray(out)
if __name__=='__main__':
    sh=Image.new('RGB',(4*330,2*330+170))
    for i in range(8):
        a=frame(i/8); sh.paste(show(down(a,32)).resize((320,320),0),((i%4)*330,(i//4)*330))
        sh.paste(show(down(a,16)).resize((160,160),0),(i*165,660))
    sh.save('sheet.png')

    F=64; q=open('wavedata.h','w'); q.write("// The Great Wave's frames, made by tools/wave.py: 4 bits a pixel, 0 = sky.\n")
    q.write("#define WAVE_FRAMES %d\nstatic const uint32_t WAVE_PAL[%d] = {%s};\n"%(F,len(PAL),", ".join("0x%02X%02X%02X"%c for c in PAL)))
    fr=[frame(i/F) for i in range(F)]
    for N in(32,16):
        q.write("static const uint8_t WAVE%d[WAVE_FRAMES][%d] PROGMEM = {\n"%(N,N*N//2))
        for a in fr:
            z=down(a,N).ravel(); q.write("{"+",".join(str(int(z[i]|z[i+1]<<4)) for i in range(0,N*N,2))+"},\n")
        q.write("};\n")
    q.close()
