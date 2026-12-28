# SPDX-License-Identifier: GPL-3.0-or-later
"""Synthesises all sound effects and the background music (original composition, no recordings).
Needs numpy. Run in the project directory; writes assets/*.8svx (effects, 8 bit mono IFF 8SVX)
and assets/music.mod (four channel ProTracker module)."""
import struct, sys
from pathlib import Path
import numpy as np
PAL=3546895
SFX=PAL/160            # 22168 Hz, short clicks
MUS=PAL/214            # 16574 Hz, bells
rng=np.random.default_rng(1968)
def midi(n): return 440*2**((n-69)/12)
def lowpass(x,fc,r):   # windowed sinc
    n=np.arange(-40,41); h=np.sinc(2*fc/r*n)*np.hamming(81); return np.convolve(x,h/h.sum(),'same')
def save(name,x,r,peak=.97):
    x=x-x.mean(); x=x/abs(x).max()*peak
    q=np.clip(np.round(x*127+rng.uniform(-.5,.5,len(x))*(abs(x)>1e-4)),-127,127).astype(np.int8).tobytes()
    if len(q)&1: q+=b'\0'
    vh=struct.pack('>IIIHBBI',len(q),0,0,round(r),1,0,65536)
    b=b'8SVXVHDR'+struct.pack('>I',20)+vh+b'BODY'+struct.pack('>I',len(q))+q
    Path('assets/%s.8svx'%name).write_bytes(b'FORM'+struct.pack('>I',len(b))+b)
    print('%-9s %6.2f s %8d bytes'%(name,len(q)/r,len(q)))
def modes(n,r,parts):  # struck body: (freq, amplitude, decay time)
    t=np.arange(n)/r; return sum(a*np.sin(2*np.pi*f*t+p)*np.exp(-t/d) for (f,a,d),p in zip(parts,rng.uniform(0,6.28,len(parts))))
def clack(r,scale=1,low=0,n=None):   # one tile knocking on another
    n=n or int(.12*r); t=np.arange(n)/r
    x=modes(n,r,[(2780*scale,1,.011),(3420*scale,.9,.009),(4310*scale,.8,.007),(5200*scale,.4,.005),(1650*scale,.4,.014)])
    x+=rng.normal(0,1.2,n)*np.exp(-t/.0025)
    if low: x+=low*modes(n,r,[(138,1.4,.05),(205,.8,.035),(1180,.7,.018),(1930,.5,.012)])
    return x
def add(buf,x,at,g=1.):
    at=int(at); m=min(len(x),len(buf)-at)
    if m>0: buf[at:at+m]+=x[:m]*g
def bell(f,dur,r,swell=.05):
    t=np.arange(int(dur*r))/r
    x=sum(a*np.sin(2*np.pi*f*k*t)*np.exp(-t/(dur*d)) for k,a,d in ((1,1,.38),(1.003,.5,.36),(2.0,.35,.25),(3.01,.13,.15),(4.2,.1,.1)))
    return x*np.minimum(1,t/swell)
def fade(x,r,ms=8):
    n=int(ms*r/1000); x[-n:]*=np.linspace(1,0,n); return x
def pluck(f,dur,r,bright=.5):        # Karplus-Strong string with fractional tuning
    n=int(dur*r); R=2; rr=r*R; N=n*R; p=rr/f-.5; L=int(p); fr=p-L
    ex=rng.uniform(-1,1,L+1); k=max(1,int((1-bright)*8)); ex=np.convolve(ex,np.ones(k)/k,'same'); ex-=ex.mean()
    pos=int(L*.18); ex=ex-np.roll(ex,pos)*.8
    y=np.zeros(N+L+2); y[:L+1]=ex; g=.5*10**(-3/(f*max(dur*1.3,.8)))
    # process one period at a time
    i=L+2
    while i<len(y):
        m=min(L,len(y)-i); a=y[i-L-2:i-L-2+m+2]
        d=a[2:]*(1-fr)+a[1:-1]*fr; e=a[1:-1]*(1-fr)+a[:-2]*fr
        y[i:i+m]=g*(d+e); i+=m
    y=lowpass(y[L+1:L+1+N],r*.42,rr)[::R]; return fade(y/abs(y).max(),r,30)
def effects():
    r=SFX
    x=clack(r); add(x,clack(r,1.12),.006*r,.35); save('pick',fade(x,r),r)
    x=np.zeros(int(.34*r))
    for at,g,s in((0,1,.62),(.048,.6,.55),(.083,.42,.68)): add(x,clack(r,s,1.5,int(.25*r)),at*r,g)
    save('unmatch',fade(x,r,30),r)
    x=np.zeros(int(.2*r))
    for at,n,g in((0,74,.7),(.065,81,1)):
        m=int(.13*r);t=np.arange(m)/r; f=midi(n)
        add(x,(np.sin(2*np.pi*f*t)+.4*np.sin(2*np.pi*f*2.76*t)*np.exp(-t/.012))*np.exp(-t/.032)*np.minimum(1,t/.002),at*r,g)
    save('button',fade(x,r,20),r)
    r=MUS; n=int(1.9*r);x=np.zeros(n)
    for i,(m,g) in enumerate(((62,.35),(69,.6),(74,1),(78,.8),(81,.7),(86,.5))): add(x,bell(midi(m),1.9-.055*i,r,.10),.055*i*r,g)
    for i,f in enumerate((4186,4699,5588,6272)): add(x,bell(f,1.1,r,.004),(.02+.05*i)*r,.06)
    t=np.arange(n)/r; x*=1+.18*np.sin(2*np.pi*3.3*t-1.2); save('match',fade(x,r,250),r)
    r2=MUS;n=int(2.5*r2);x=np.zeros(n)
    for i,m in enumerate((62,64,66,69,71,74,76,78,81,83,86)): add(x,pluck(midi(m),1.6,r2,.7),i*.062*r2,.6+.03*i)
    for i,m in enumerate((62,69,74,78,81,86)): add(x,bell(midi(m),2.2,r2,.02),(.76+.012*i)*r2,.42)
    save('win',fade(x,r2,400),r2)
    x=np.zeros(int(1.0*r)); at=0.
    for i in range(17): add(x,clack(r,rng.uniform(.65,1.1),rng.uniform(.2,.7)),at*r,rng.uniform(.4,.9)); at+=rng.uniform(.03,.075)
    add(x,clack(r,.7,1.2,int(.2*r)),.86*r-.05*r,1); save('shuffle',fade(x,r,40),r)
# ---- music: "Koi Garden", D major pentatonic, 100 bpm; notes are (midi number, beats) ----
D4,E4,Fs4,A4,B4=62,64,66,69,71; D5,E5,Fs5,A5,B5=74,76,78,81,83
A=[(A4,1.5),(B4,.5),(D5,2), (E5,1),(D5,.5),(B4,.5),(A4,2), (Fs4,1),(A4,1),(B4,1.5),(A4,.5), (E4,3),(0,1),
   (A4,1.5),(B4,.5),(D5,1),(E5,1), (Fs5,2),(E5,.5),(D5,.5),(B4,1), (D5,1),(B4,.5),(A4,.5),(Fs4,1),(E4,1), (D4,3),(0,1)]
B=[(Fs5,1.5),(E5,.5),(D5,1),(E5,1), (B4,3),(0,1), (D5,1.5),(B4,.5),(A4,1),(B4,1), (Fs4,3),(0,1),
   (E4,1),(Fs4,1),(A4,1),(B4,1), (D5,1.5),(E5,.5),(Fs5,2), (A5,2),(Fs5,1),(E5,1), (E5,3),(0,1)]
A2=A[:-7]+[(D5,1),(E5,.5),(Fs5,.5),(E5,1),(B4,1),(D5,3),(0,1)]
P=[(0,.5),(D5,.5),(E5,.5),(Fs5,.5),(A5,2), (0,.5),(Fs5,.5),(E5,.5),(D5,.5),(B4,2), (0,.5),(A4,.5),(B4,.5),(D5,.5),(E5,1),(D5,1), (A4,1),(B4,1),(E5,2),
   (0,.5),(D5,.5),(Fs5,.5),(A5,.5),(B5,2), (A5,1),(Fs5,.5),(E5,.5),(D5,2), (E5,.5),(D5,.5),(B4,.5),(A4,.5),(B4,1),(D5,1), (E5,2),(A4,2)]
assert all(sum(d for _,d in m)==32 for m in (A,B,A2,P))
CH={'D':(38,'M',62,(50,57,62,66,69)),'Bm':(35,'m',59,(47,54,59,62,66)),'G':(43,'M',55,(43,50,55,59,62)),'Em':(40,'m',64,(52,55,59,64,67)),'A':(45,'M',57,(45,52,57,59,64))}
HA='D Bm G A D G Em D'.split(); HP='D Bm G A Bm D G A'.split(); HB='Bm G D Bm Em G D A'.split()
PER=[856,808,762,720,678,640,604,570,538,508,480,453]; PER+=[v//2 for v in PER]+[214,202,190,180,170,160,151,143,135,127,120,113]
C2=PAL/428
def q8(x,peak=.94):
    x=x/abs(x).max()*peak; q=np.clip(np.round(x*127),-127,127).astype(np.int8); q[:2]=0
    return q[:len(q)//2*2].tobytes()
def looped(parts,L,att,r):     # attack plus loop; every partial has whole cycles in the loop
    t=np.arange(int(att*r)//2*2+L); x=np.zeros(len(t))
    for f,a,ph in parts: x+=a*np.sin(2*np.pi*round(f*L/r)*t/L+ph)
    return x,len(t)-L
def instruments():
    r=C2; out=[]
    f=midi(62); L=904; k=round(f*L/r); x,s0=looped([(k*r/L*h,a,p) for h,a,p in((1,1,0),(2,.36,.4),(3,.17,1),(4,.05,2))],L,.26,r)
    t=np.arange(len(x))/r; b=rng.normal(0,1,len(x)); b-=lowpass(b,700,r)
    x*=np.minimum(1,t/.10)*(1+.16*np.exp(-((t-.13)/.05)**2)); x+=b*(.16*np.exp(-t/.05)+.02*np.clip(1-t/.24,0,1))
    out.append(('flute',x,s0,L,62-12))
    out.append(('zheng lead',pluck(midi(74),1.5,MUS,.8),0,0,50))
    out.append(('zheng',pluck(midi(60),1.1,MUS,.55),0,0,36))
    for nm,iv in(('pad major',(0,7,12,16,19)),('pad minor',(0,7,12,15,19))):
        P=[(midi(62+i)/1.0+d,g,ph) for i,g in zip(iv,(.9,.8,.7,.6,.4)) for d,ph in((-.9,rng.uniform(0,6)),(.9,rng.uniform(0,6)))]
        P+=[(2*f,.18*g,ph+1) for f,g,ph in P]
        x,s0=looped(P,8288,.45,r); x*=np.minimum(1,np.arange(len(x))/r/.42)**1.5; out.append((nm,x,s0,8288,50))
    n=int(1.0*r);t=np.arange(n)/r;f=midi(38)
    x=sum(a*np.sin(2*np.pi*f*h*t)*np.exp(-t/d) for h,a,d in((1,1,.42),(2,.6,.3),(3,.3,.18),(4,.15,.1)))*np.minimum(1,t/.006); out.append(('bass',fade(x,r,60),0,0,26))
    n=int(.1*MUS); out.append(('temple block',fade(modes(n,MUS,[(1050,1,.017),(1590,.45,.01),(2700,.2,.004)]),MUS,20),0,0,0))
    return out
def module():
    ins=instruments(); FL,ZL,ZH,PM,Pm,BS,TB=range(1,8)
    song=[[[0,0,0,0] for _ in range(4)] for _ in range(64*10)]      # period, sample, effect, parameter
    def put(row,ch,note,smp,vol):
        per=PER[note-ins[smp-1][4]] if smp!=TB else PER[note]
        assert per>=124; song[row][ch]=[per,smp,0xC,int(vol)]; return per
    for s,(mel,how) in enumerate(((A,'f'),(P,'p'),(B,'f'),(A2,'f'))):
        row=s*128
        for i,(n,d) in enumerate(mel):
            ln=int(d*4)
            if n:
                acc=(row%16==0)*4
                if how=='f':
                    per=put(row,0,n,FL,34+acc)
                    for k in range(2,ln): song[row+k][0][2:]=[4,0x92 if per>240 else 0x91] if k>2 or ln>4 else [0,0]
                    if i+1<len(mel) and mel[i+1][0]==0 or i+1==len(mel):   # last note of a phrase fades
                        for k in range(ln-4,ln): song[row+k][0][2:]=[0xA,1]
                        for k in range(4): song[row+ln+k if row+ln+k<len(song) else 0][0][2:]=[0xA,3]
                        if row+ln+3<len(song): song[row+ln+3][0][2:]=[0xC,0]
                else: put(row,0,n,ZL,42+acc)
            row+=ln
    for bar,c in enumerate(HA+HP+HB+HA+HP):
        root,kind,pad,ch=CH[c]; row=bar*16; quiet=bar>=32
        for i,k in enumerate((0,2,3,4,3,2,1,2)):
            put(row+i*2,1,ch[k],ZH,(52,34,40,37,45,34,38,31)[i]+rng.integers(0,3)+(4 if quiet else 0))
        put(row,2,pad,PM if kind=='M' else Pm,34 if quiet else 31)
        put(row,3,root,BS,36); put(row+10,3,root if bar%2 else root+(7 if root+7<=45 else 0),BS,24)
        if not quiet or bar%2:
            put(row+4,3,24,TB,13); put(row+12,3,24,TB,14)
            if bar%4==3: put(row+14,3,28,TB,9)
    for bar,n in((33,81),(35,76),(37,83),(39,81)):                 # interlude: single answers over the accompaniment
        put(bar*16+4,0,n,ZL,34); put(bar*16+7,0,n,ZL,16); put(bar*16+10,0,n,ZL,8)
    song[128*4][0]=[0,0,0xC,0]
    assert song[0][2][2]==0xC
    song[1][2][2:]=[0xF,100]; song[2][2][2:]=[0xF,6]
    out=b'koi garden'.ljust(20,b'\0'); data=b''
    for i in range(31):
        if i<len(ins):
            nm,x,s0,L,_=ins[i]; q=q8(x); data+=q
            out+=nm.encode().ljust(22,b'\0')+struct.pack('>HBBHH',len(q)//2,0,64,s0//2,L//2 if L else 1)
        else: out+=bytes(22)+struct.pack('>HBBHH',0,0,0,0,1)
    out+=bytes([10,127])+bytes(range(10)).ljust(128,b'\0')+b'M.K.'
    for row in song:
        for per,smp,e,p in row: out+=bytes([(smp&0xf0)|per>>8,per&255,(smp&15)<<4|e,p])
    out+=data; Path('assets/music.mod').write_bytes(out); print('music.mod',len(out),'bytes, samples',len(data))
if __name__=='__main__': effects(); module()
