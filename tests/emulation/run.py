"""Mini RTG Amiga: vamos (68030 core) + fake intuition/graphics/cybergraphics."""
import sys,struct,zlib,time
import numpy as np
from amitools.vamos.libcore import LibImpl
from amitools.vamos.lib.ExecLibrary import ExecLibrary
from amitools.vamos.lib.LibList import vamos_libs
from amitools.vamos import main as vm
import os
WBW,WBH,WBD=map(int,os.environ.get('WB','1024x768x24').split('x'))
NORTG='NORTG' in os.environ   # no graphics card: AGA desktop, no cybergraphics.library
AGA=(0x29004,0x8004)
if NORTG: WBD=int(os.environ.get('NORTG') or 3)
class St: pass
st=St(); st.wins=[]; st.pens=[]; st.rects=[]; st.warn=set(); st.script=None; st.quit=False; st.hud=0; st.writes=0; st.keep={}; st.path=[]
class Scr: pass
def mkscr(ctx,W,H,D):
    o=Scr(); o.W,o.H,o.D=W,H,D; o.fb=bytearray(W*H*3); o.pens=0; o.pal=None
    o.addr=alloc(ctx,400,'Screen'); ctx.mem.w16(o.addr+12,W); ctx.mem.w16(o.addr+14,H); o.cm=alloc(ctx,64,'CM'); ctx.mem.w32(o.addr+48,o.cm)
    o.planes=None
    o.bm=alloc(ctx,64,'BM'); ctx.mem.w32(o.addr+84+4,o.bm); st.scrs[o.addr]=o; return o
st.scrs={}; st.wb=None; st.choice=None; st.avail=set() if NORTG else {0x50011000,0x50021000}
if 'NOAGA' not in os.environ: st.avail|=set(AGA)
def cur(): return st.wins[-1]['s']
# PROF=1: cycles of the emulated CPU for every event (memory and disk are not modelled), CurrentTime follows them.
# PROF=file with 'nm -n' output: also the functions that used them.
PROF=os.environ.get('PROF'); CLK=50e6; pf=dict(cyc=0,wcp=0,cgx=0,ev='start',last=(0,0,0),fn={},all={})
if PROF:
    from amitools.vamos.machine.machine import Machine
    import bisect
    syms=[(int(l.split()[0],16),l.split()[2]) for l in open(PROF) if l.split()[1] in 'tT'] if os.path.exists(PROF) else []
    adr=[a for a,_ in syms]; org=Machine.execute
    def execute(self,n=1000):
        if syms and not getattr(st,'base',0):
            code=open([a for a in sys.argv if a.endswith('.exe')][0],'rb').read(); i=code.index(b'\0\0\x03\xe9')+8
            m=bytes(self.mem.r_block(0,0x20000)).find(code[i+0x1c:i+0x24]); st.base=m-0x1c if m>0 else 0; print('base',hex(st.base))
        er=org(self,min(n,20000)); pf['cyc']+=er.cycles; k=(self.cpu.r_pc(),); pf['fn'][k[0]]=pf['fn'].get(k[0],0)+er.cycles; return er
    Machine.execute=execute
def prof(ev):
    a,b,c=pf['last']; d=(pf['cyc']-a,pf['wcp']-b,pf['cgx']-c)
    if d[0]>200000: print('PROF %-24s %7.0f ms  chunky %7d px  rgb %7d px'%(pf['ev'],d[0]/CLK*1e3,d[1],d[2]))
    if syms and d[0]>200000:
        f={}
        for pc,n in pf['fn'].items():
            i=bisect.bisect_right(adr,pc-st.base)-1; k=syms[i][1] if 0<=i and pc-st.base<adr[-1]+4000 else 'rom'; f[k]=f.get(k,0)+n
        print('     '+'  '.join('%s %.0f'%(k,n/CLK*1e3) for k,n in sorted(f.items(),key=lambda x:-x[1])[:9]))
    pf['fn']={}; pf['ev']=ev; pf['last']=(pf['cyc'],pf['wcp'],pf['cgx'])
OUT=sys.argv[1]
def planar(ctx,o):
    """a real 8 plane bitmap: the game may write it without the operating system"""
    o.bpr=o.W//8; o.planes=[alloc(ctx,o.bpr*o.H,'plane') for _ in range(8)]; o.mem=ctx.mem
    ctx.mem.w16(o.bm,o.bpr); ctx.mem.w16(o.bm+2,o.H); ctx.mem.w8(o.bm+5,8)
    for i,p in enumerate(o.planes): ctx.mem.w32(o.bm+8+4*i,p)
def sync(o):
    if not o.planes: return
    d=np.stack([np.unpackbits(np.frombuffer(bytes(o.mem.r_block(p,o.bpr*o.H)),np.uint8)) for p in o.planes]).astype(np.uint8)
    out=sum(d[k]<<k for k in range(8)); o.fb[:]=np.frombuffer(b''.join(o.pal),np.uint8).reshape(256,3)[out].tobytes()
def pset(o,x,y,pens):
    """write rows of pens (h x w) into the planes"""
    h,w=pens.shape
    if x<0 or y<0 or x+w>o.W or y+h>o.H: warn('outside AGA screen')
    for k,p in enumerate(o.planes):
        m=o.mem.r_block(p+y*o.bpr,h*o.bpr); a=np.unpackbits(np.frombuffer(bytes(m),np.uint8)).reshape(h,o.W)
        a[:,x:x+w]=pens>>k&1; o.mem.w_block(p+y*o.bpr,np.packbits(a).tobytes())
def shot(name):
    o=cur(); sync(o); fb,SW,SH=o.fb,o.W,o.H
    raw=b''.join(b'\0'+bytes(fb[y*SW*3:(y+1)*SW*3]) for y in range(SH))
    def ch(t,d): return struct.pack('>I',len(d))+t+d+struct.pack('>I',zlib.crc32(t+d))
    open(f'{OUT}/{name}.png','wb').write(b'\x89PNG\r\n\x1a\n'+ch(b'IHDR',struct.pack('>IIBBBBB',SW,SH,8,2,0,0,0))+ch(b'IDAT',zlib.compress(raw,3))+ch(b'IEND',b''))
def warn(s):
    if s not in st.warn: st.warn.add(s); print('WARN',s)
def s16(v): v&=0xffff; return v-65536 if v&0x8000 else v
def alloc(ctx,n,l):
    m=ctx.alloc.alloc_memory(n,label=l); ctx.mem.w_block(m.addr,bytes(n)); st.keep[m.addr]=m; return m.addr
def rp_win(rp):
    for w in st.wins:
        if w['rp']==rp: return w
    warn('draw to closed/unknown RastPort %x'%rp); return None
def hspan(w,x,y,data):
    # layer clipping
    fb,SW,SH=w['s'].fb,w['s'].W,w['s'].H
    X=w['x']+x; Y=w['y']+y; n=len(data)//3
    if x<0 or y<0 or x+n>w['w'] or y>=w['h']: warn('outside window x=%d y=%d n=%d win %dx%d'%(x,y,n,w['w'],w['h']))
    if not 0<=Y<SH or Y>=w['y']+w['h']: return
    a=max(X,w['x'],0); b=min(X+n,w['x']+w['w'],SW)
    if a<b: fb[(Y*SW+a)*3:(Y*SW+b)*3]=data[(a-X)*3:(b-X)*3]
def colour(o,p):
    if o.pal: return o.pal[p&255]
    return bytes(st.pens[p]) if p<len(st.pens) else b'\0\0\0'
def fill(w,a,b,c,d,p):
    if c<a or d<b: warn('RectFill inverted %d %d %d %d'%(a,b,c,d)); return
    if w['s'].planes:
        pset(w['s'],a,b,np.full((d-b+1,c-a+1),p&255,np.uint8))
        return
    row=colour(w['s'],p)*(c-a+1)
    for y in range(b,d+1): hspan(w,a,y,row)
class Gfx(LibImpl):
    def InitRastPort(self,ctx,rp): warn('InitRastPort')
    def GetBitMapAttr(self,ctx,bm,a):
        o=[o for o in st.scrs.values() if o.bm==bm]
        if not o: warn('GetBitMapAttr on dead bitmap'); return 0
        return {0:o[0].H,8:o[0].W,4:o[0].D,12:8 if o[0].planes and 'NODIRECT' not in os.environ else 0}.get(a,0)
    def ModeNotAvailable(self,ctx,m): return 0 if m in st.avail else 1
    def GetDisplayInfoData(self,ctx,h,buf,size,tag,mid):
        if tag!=0x80001000 or mid not in st.avail: return 0
        ctx.mem.w16(buf+16,st.mdepth); return 88
    def GetVPModeID(self,ctx,vp): return 0x50011000
    def ObtainBestPenA(self,ctx,cm,r,g,b,tags):
        st.pens.append((r>>24,g>>24,b>>24)); st.open=getattr(st,'open',0)+1
        o=[o for o in st.scrs.values() if o.cm==cm][0]; o.pens+=1
        c=(r>>24,g>>24,b>>24); st.pens.pop()
        if c not in st.pens: st.pens.append(c)
        return st.pens.index(c)
    def ReleasePen(self,ctx,cm,n):
        st.open-=1; o=[o for o in st.scrs.values() if o.cm==cm]
        if o: o[0].pens-=1
        else: warn('ReleasePen on closed screen')
    def SetAPen(self,ctx,rp,p): ctx.mem.w8(rp+25,p&255)
    def SetDrMd(self,ctx,rp,m): ctx.mem.w8(rp+28,m&255)
    def SetFont(self,ctx,rp,f): pass
    def WaitBlit(self,ctx): st.blit=False
    def LoadRGB32(self,ctx,vp,t):
        o=st.scrs[vp-44]; n,first=ctx.mem.r16(t),ctx.mem.r16(t+2)
        if (n,first)!=(256,0) or ctx.mem.r32(t+4+256*12): warn('LoadRGB32 table')
        if any(any(o.mem.r_block(p,o.bpr*o.H)) for p in o.planes): warn('palette changed under a visible picture')
        o.pal=[bytes(ctx.mem.r32(t+4+i*12+c*4)>>24 for c in range(3)) for i in range(256)]
    def RectFill(self,ctx,rp,a,b,c,d):
        w=rp_win(rp); st.blit=True      # the blitter may still run when this returns
        if w: fill(w,s16(a),s16(b),s16(c),s16(d),ctx.mem.r8(rp+25))
    def Move(self,ctx,rp,x,y):
        ctx.mem.w16(rp+36,x&0xffff); ctx.mem.w16(rp+38,y&0xffff); st.path=[(s16(x),s16(y))]
    def Draw(self,ctx,rp,x,y):
        st.blit=True; w=rp_win(rp); x=s16(x);y=s16(y); x0=s16(ctx.mem.r16(rp+36)); y0=s16(ctx.mem.r16(rp+38))
        ctx.mem.w16(rp+36,x&0xffff); ctx.mem.w16(rp+38,y&0xffff); st.path.append((x,y))
        p=ctx.mem.r8(rp+25)
        if len(st.path)==5 and st.path[0]==st.path[4] and (sum(abs(a-b) for a,b in zip(w['s'].pal[p],(255,205,80)))<70 if w and w['s'].pal else p==55): st.rects.append((st.path[0],st.path[2]))
        if w and (x==x0 or y==y0): fill(w,min(x,x0),min(y,y0),max(x,x0),max(y,y0),p)
        elif w: warn('diagonal')
    def DrawEllipse(self,ctx,rp,x,y,a,b): warn('ellipse')
    def WriteChunkyPixels(self,ctx,rp,xs,ys,xe,ye,arr,bpr):
        if getattr(st,'blit',False): warn('WriteChunkyPixels while the blitter may still fill')
        w=rp_win(rp); st.wcp=getattr(st,'wcp',0)+1
        pf['wcp']+=(xe-xs+1)*(ye-ys+1)
        if w['s'].planes:
            pset(w['s'],xs,ys,np.frombuffer(bytes(ctx.mem.r_block(arr,(ye-ys+1)*bpr)),np.uint8).reshape(-1,bpr)[:,:xe-xs+1])
            return
        for y in range(ys,ye+1):
            hspan(w,xs,y,b''.join(colour(w['s'],p) for p in ctx.mem.r_block(arr+(y-ys)*bpr,xe-xs+1)))
class Cgx(LibImpl):
    def get_version(self): return 0 if NORTG else 41
    def WritePixelArray(self,ctx,src,sx,sy,mod,rp,x,y,w,h,fmt):
        win=rp_win(rp); mod&=0xffff; x=s16(x);y=s16(y);w&=0xffff;h&=0xffff;fmt&=0xff; st.writes+=1; pf['cgx']+=w*h
        if sx&0xffff or sy&0xffff: warn('src offset')
        if fmt not in(0,1): warn('fmt %d'%fmt); return 0
        bpp=3+fmt; d=bytes(ctx.mem.r_block(src,mod*(h-1)+w*bpp))
        if not win: return 0
        for j in range(h):
            r=d[j*mod:j*mod+w*bpp]
            if fmt:
                o=bytearray(w*3); o[0::3]=r[0::4];o[1::3]=r[1::4];o[2::3]=r[2::4]; r=bytes(o)
            hspan(win,x,y+j,r)
        return w*h
class Intui(LibImpl):
    def CurrentTime(self,ctx,s,m):
        t=(pf['cyc']/CLK+1e9 if PROF else time.time())+getattr(st,'skew',0); ctx.mem.w32(s,int(t)); ctx.mem.w32(m,int(t%1*1e6))
    def OpenWindowTagList(self,ctx,nw,tags):
        t={}
        while True:
            k=ctx.mem.r32(tags)
            if k==0: break
            t[k-0x80000000]=ctx.mem.r32(tags+4); tags+=8
        g=lambda i,d=0:t.get(i,d)
        w=dict(x=s16(g(0x64)),y=s16(g(0x65)),w=g(0x66),h=g(0x67))
        o=st.scrs.get(g(0x70) or g(0x79)) if (g(0x70) or g(0x79)) else st.wb
        if o is None and st.wb is None: o=st.wb=mkscr(ctx,WBW,WBH,WBD)
        if o is None: warn('window on dead screen'); return 0
        print('OpenWindow',w,'on',o.W,o.H,o.D)
        if w['x']+w['w']>o.W or w['y']+w['h']>o.H: return 0
        w['s']=o
        a=w['addr']=alloc(ctx,200,'Win'); rp=w['rp']=alloc(ctx,128,'RP'); po=w['port']=alloc(ctx,40,'Port')
        ctx.mem.w32(rp,0x1000);ctx.mem.w32(rp+4,o.bm); ctx.mem.w8(po+15,20)
        for O,k in((4,'x'),(6,'y'),(8,'w'),(10,'h')): ctx.mem.w16(a+O,w[k])
        full=w['w']==o.W and w['h']==o.H
        for O,v in((54,4),(55,18),(56,4),(57,14)): ctx.mem.w8(a+O,0 if full else v)
        ctx.mem.w32(a+46,o.addr);ctx.mem.w32(a+50,rp);ctx.mem.w32(a+86,po)
        st.wins.append(w); fill(w,0,0,w['w']-1,w['h']-1,999); return a
    def CloseWindow(self,ctx,a):
        n=len(st.wins); st.wins=[w for w in st.wins if w['addr']!=a]
        if len(st.wins)==n: warn('CloseWindow bad')
    def OpenScreenTagList(self,ctx,ns,tags):
        t={}
        while ctx.mem.r32(tags): t[ctx.mem.r32(tags)-0x80000020]=ctx.mem.r32(tags+4); tags+=8
        print('OpenScreen',{hex(k):v for k,v in t.items() if k in(3,4,5,0x12)})
        if t.get(0x12) not in st.avail: return 0
        if t.get(0x12) in AGA:
            if (t[3],t[4],t[5])!=(640,512,8): warn('AGA screen size')
        elif t[5]!=st.mdepth: warn('SCREEN DEPTH %d BUT MODE IS %d'%(t[5],st.mdepth))
        o=mkscr(ctx,t[3],t[4],t[5])
        if t[0x12] in AGA: o.pal=[b'\0\0\0']*256; planar(ctx,o)
        return o.addr
    def CloseScreen(self,ctx,a):
        o=st.scrs.get(a)
        if any(w['s'] is o for w in st.wins): warn('CloseScreen with open window'); return 0
        if o.pens: warn('CloseScreen with %d pens held'%o.pens)
        del st.scrs[a]; print('CloseScreen',o.W,o.H); return 1
    def LockPubScreen(self,ctx,n):
        if st.wb is None: st.wb=mkscr(ctx,WBW,WBH,WBD)
        st.lock=getattr(st,'lock',0)+1; return st.wb.addr
    def UnlockPubScreen(self,ctx,n,a): st.lock-=1
    def ScreenToFront(self,ctx,a): pass
    def DisplayBeep(self,ctx,a): print('BEEP')
    def WindowToFront(self,ctx,a): pass
    def ActivateWindow(self,ctx,a): pass
    def BeginRefresh(self,ctx,a): pass
    def EndRefresh(self,ctx,a,c): pass
class Asl(LibImpl):
    def get_version(self): return 39
    def AllocAslRequest(self,ctx,typ,tags):
        t={}
        while ctx.mem.r32(tags): t[ctx.mem.r32(tags)-0x80080000]=ctx.mem.r32(tags+4); tags+=8
        print('AllocAsl type',typ,{k:hex(v) for k,v in t.items()}); st.hook=t.get(122); return alloc(ctx,80,'SMR')
    def AslRequest(self,ctx,r,tags):
        print('AslRequest ->',st.choice)
        if not st.choice: return 0
        m,w,h,d=st.choice; ctx.mem.w32(r,m);ctx.mem.w32(r+4,w);ctx.mem.w32(r+8,h);ctx.mem.w16(r+12,d); return 1
    def FreeAslRequest(self,ctx,r): pass
vamos_libs['asl.library']=Asl
class Exec(ExecLibrary):
    def setup_lib(self,ctx,b):
        super().setup_lib(ctx,b); self.exec_lib.attn_flags.val=7
    # GUARD=1: 64 bytes behind every block show whether the game writes beyond its end
    def AllocMem(self,ctx):
        size=ctx.cpu.r_reg(0)
        if 'GUARD' not in os.environ or not size: return super().AllocMem(ctx)
        ctx.cpu.w_reg(0,size+64); a=super().AllocMem(ctx)
        if a: ctx.mem.w_block(a+size,b'\xa5'*64); st.guard=getattr(st,'guard',{}); st.guard[a]=size
        return a
    def FreeMem(self,ctx):
        size,addr=ctx.cpu.r_reg(0),ctx.cpu.r_reg(9)
        if addr in getattr(st,'guard',{}):
            n=st.guard.pop(addr); st.checked=getattr(st,'checked',0)+1
            if n!=size: warn('FreeMem %d of block with %d'%(size,n))
            if bytes(ctx.mem.r_block(addr+n,64))!=b'\xa5'*64: warn('written beyond the end of a block of %d bytes'%n)
        return super().FreeMem(ctx)
    def Wait(self,ctx,s):
        return s if st.wins else super().Wait(ctx,s)
    def GetMsg(self,ctx,port):
        for w in st.wins:
            if w['port']==port:
                ctxpos=0
                try: ev=next(st.script)
                except StopIteration: ev=('close',)
                if PROF and ev: prof(ev[0]+' '+' '.join(repr(x) for x in ev[1:]))
                if PROF and ev is None: prof('idle')
                if ev is None: return 0
                m=getattr(st,'msg',None) or alloc(ctx,52,'IMsg'); st.msg=m
                cls,code,x,y={'close':(0x200,0,0,0),'tick':(0x400000,0,0,0),'refresh':(4,0,0,0),'size':(2,0,0,0)}.get(ev[0],(0,0,0,0))
                if ev[0]=='key': cls,code=0x200000,ord(ev[1])
                if ev[0]=='click': cls,code,x,y=8,0x68,ev[1],ev[2]
                ctx.mem.w32(m+20,cls);ctx.mem.w16(m+24,code);ctx.mem.w16(m+32,x);ctx.mem.w16(m+34,y)
                return m
        return super().GetMsg(ctx,port)
    def ReplyMsg(self,ctx,msg):
        if msg!=getattr(st,'msg',-1): return super().ReplyMsg(ctx,msg)
vamos_libs.update({'graphics.library':Gfx,'intuition.library':Intui,'cybergraphics.library':Cgx,'exec.library':Exec})
def L(x,y):
    """virtual 760x560 coordinate -> window coordinate"""
    w=st.wins[-1]; full=w['w']==w['s'].W; bl,bt,br,bb=(0,0,0,0) if full else (4,18,4,14)
    cw=w['w']-bl-br;ch=w['h']-bt-bb
    if cw*3>ch*4: sh=ch;sw=ch*4//3
    else: sw=cw;sh=ch if cw*100>=ch*124 else cw*3//4
    return ('click',bl+(cw-sw)//2+x*sw//760+1,bt+(ch-sh)//2+y*sh//560+1)
def MN(i,saved=0):
    """main menu: 0 play, 1 levels, 2 options, 3 scores, 4 help, 5 credits, 6 exit; saved = with CONTINUE on top (-1)"""
    return L(300,102+(i+1)*47+21 if saved else 106+i*55+22)
def play(tag,maxpairs=200):
    n=0
    while n<maxpairs:
        st.rects=[]; yield('key','h')
        yield None
        r=list(dict.fromkeys(st.rects))
        r=[q for q in r if q[1][0]-q[0][0]<60 or not cur().pal]   # tiles, not menu frames
        r=[q for q in r if not any(p[0][0]<q[0][0] and p[1][0]>q[1][0] and p[0][1]<q[0][1] and p[1][1]>q[1][1] for p in r)]   # the outermost line of each frame
        if len(r)<2: print(tag,'no hint after',n,'pairs'); break
        for (a,b),(c,d) in r[-2:]: yield('click',(a+c)//2,(b+d)//2)
        n+=1
        if n==5: yield None; shot(tag+'_mid')
    yield None
    print(tag,'pairs played',n)
def sc_full():
    yield None; shot('01_splash'); yield('key',' '); yield None; shot('02_menu')
    yield MN(2); yield None; shot('03_options')
    yield L(290,410); yield None; shot('04_settings')
    yield L(480,252); yield L(300,460); yield L(300,460); yield L(300,130); yield None; shot('05_board')
    st.skew=3; yield('tick',)
    yield from play('lvl1',5); yield('key','u'); yield None; shot('06_undo')
    yield('key','s'); yield None; shot('07_shuffle')
    yield from play('lvl1b'); shot('08_complete')
    yield L(300,300); yield None; shot('09_level2')
    yield('key','f'); yield None; shot('10_fullscreen')
    yield from play('full',6); yield('refresh',); yield None; shot('11_full_refresh')
    yield('key','f'); yield('key','\x1b'); yield MN(3,1); yield None; shot('12_scores')
def sc_mode():
    yield('key',' '); yield MN(2); yield None; shot('m1_options')
    yield L(470,330); yield None                       # requester cancelled
    st.choice=(0x50021000,800,600,16); yield L(470,330); yield None; shot('m2_chosen')
    yield('key','f'); yield None; shot('m3_full800')
    st.choice=(0x50011000,1280,720,32); yield('key','m'); yield None; shot('m4_full1280')
    yield('key','\x1b'); yield('key','\r'); yield None; shot('m5_game1280')
    yield from play('1280',6)
    yield('key','f'); yield None; shot('m6_window')
    yield('key','f'); yield None; shot('m7_again')
    yield('close',)
def sc_restart():
    yield('key',' '); yield None; shot('r1'); yield('key','f'); yield None; shot('r2'); yield('close',)
def sc_nomode():
    st.avail-={0x50011000,0x50021000}; yield('key',' '); yield None; shot('n1'); yield('close',)
sc_hd0=sc_p0=None
script={'full':sc_full,'mode':sc_mode,'restart':sc_restart,'nomode':sc_nomode,'hd':sc_hd0,'p96':sc_p0,'prev':sc_p0,'snd':sc_p0,'menu':sc_p0,'mkey':sc_p0,'bg':sc_p0,'bg2':sc_p0,'bgmiss':sc_p0,'bgall':sc_p0,'new':sc_p0,'resume':sc_p0,'aga':sc_p0,'speed':sc_p0,'levels':sc_p0,'pages':sc_p0,'hud':sc_p0,'deal':sc_p0,'hard':sc_p0}[sys.argv[2]]
if sys.argv[2]=='nomode': st.avail-={0x50011000,0x50021000}
def sc_hd():
    yield('key',' '); yield None
    st.choice=(0x50021000,1920,1080,32); yield('key','m'); yield None
    yield('key','f'); yield None; shot('h1'); yield('key','\r'); yield None; shot('h2')
    yield from play('hd',6); yield('key','s'); yield None; shot('h3'); yield('key','f'); yield('close',)
st.mdepth=int(os.environ.get('MD','24'))
def sc_p96():
    yield('key',' '); yield MN(2); yield None
    st.choice=(0x50021000,1280,1024,int(os.environ.get('RD','8'))); yield('key','m'); yield None
    yield('key','f'); yield None; shot('p1'); yield('key','\x1b'); yield('key','\r'); yield None; shot('p2'); yield from play('p96',3)
    yield('key','f'); yield None; shot('p3'); yield('key','f'); yield('close',)
def sc_prev():
    yield('key',' '); yield MN(2); yield None; shot('v1')
    yield L(300,235); yield None; shot('v2'); yield L(380,160); yield None; shot('v3')
    yield L(300,330); yield None; shot('v4'); yield L(300,235); yield None; shot('v5')
    yield L(300,400); yield None; shot('v6'); yield L(300,460); yield None
    st.choice=(0x50021000,800,600,24); yield L(470,330); yield None; shot('v7'); yield L(300,330); yield('close',)
def sc_snd():
    yield('key',' '); yield MN(2); yield None; shot('s1')
    yield L(300,280); yield None; shot('s2'); yield L(470,280); yield None; yield('key','f'); yield None; shot('s3')
    yield L(470,280); yield None; shot('s4'); yield L(300,460); yield('key',chr(131)); yield None; shot('s5'); yield L(300,460); yield('key',chr(132)); yield None; shot('s6')
    yield L(300,460); yield('key','\r'); yield('key','j'); yield None; shot('s7'); yield from play('snd',3); yield('close',)
if sys.argv[2]=='snd': script=sc_snd
if sys.argv[2]=='prev': script=sc_prev
if sys.argv[2]=='hd': script=sc_hd
if sys.argv[2]=='p96': script=sc_p96
def sc_menu():
    yield('key',' '); yield None; shot('0_main')
    for i,n in ((1,'options'),(2,'scores'),(3,'help'),(4,'credits'),(5,'quit')):
        yield MN(i+1); yield None; shot(f'{i}_{n}'); yield L(300,460); yield None
    yield MN(2); yield L(300,400); yield None; shot('6_settings'); yield L(480,252); yield None; shot("7_settings2")
    yield L(300,460); yield L(300,460); yield L(300,130); yield None; yield from play('lvl'); shot('8_complete'); yield('close',)
if sys.argv[2]=='menu': script=sc_menu
def sc_mkey():
    yield('key',' '); yield MN(4); yield None; shot('k0_help'); yield L(300,460)
    yield('key','\r'); yield None; yield('key','m'); yield None; shot('k1_off'); yield('key','M'); yield None; shot('k2_on')
    yield('key','j'); yield None; shot('k3_j_off'); yield('key','m'); yield('key','\x1b'); yield('key','m'); yield None; shot('k4_menu'); yield('close',)
if sys.argv[2]=='mkey': script=sc_mkey
def sc_bg():
    yield('key',' '); yield MN(2); yield None; shot('b1_options')
    yield L(470,160); yield None; shot('b2_second'); yield L(300,235); yield None; shot('b3_set'); yield L(470,235); yield None; shot('b4_third')
    yield L(300,460); yield('key','\r'); yield None; shot('b5_game'); yield('key','b'); yield None; shot('b6_next'); yield('key','B'); yield None; shot('b7_next2')
    yield from play('bg',12); yield('key','f'); yield None; shot('b8_full'); yield('key','b'); yield None; yield('key','\x1b'); yield MN(2,1); yield None; shot('b9_fullopt'); yield('close',)
def sc_bg2():
    yield('key',' '); yield None; shot('c1_restart'); yield MN(3); yield('key','b'); yield None; yield L(300,460); yield MN(2); yield None; shot('c2_unchanged'); yield('key','\r'); yield('close',)
def sc_bgall():
    yield('key',' '); yield MN(2); yield None
    for i in range(5): yield L(470,235); yield None; shot('a%d_options'%i)
    yield('key','f'); yield('key','\x1b'); yield('key','\r')
    for i in range(5): yield('key','b'); yield None; shot('a%d_game'%i)
    yield('close',)
if sys.argv[2]=='bg': script=sc_bg
if sys.argv[2]=='bgall': script=sc_bgall
if sys.argv[2] in('bg2','bgmiss'): script=sc_bg2
def cell(i): return L(230+i%4*100,170+i//4*86)
def sc_new():
    yield('key',' '); yield MN(2); yield L(470,410); yield None; shot('g1_optionen')
    yield L(300,460); yield None; shot('g0_menue')
    for i,n in ((3,'liste'),(4,'hilfe'),(5,'mitw'),(6,'ende')): yield MN(i); yield None; shot('g2_'+n); yield L(300,460)
    yield MN(2); yield L(290,410); yield L(480,252); yield None; shot('g3_spielopt'); yield L(300,460); yield L(300,460)
    yield MN(1); yield None; shot('g4_level'); yield L(500,420); yield None; shot('g5_seite2'); yield L(500,114); yield L(230,420); yield None; shot('g6_schwer_letzte')
    yield L(230,114); yield cell(2); yield None; shot('g7_brett'); yield from play('neu',6); yield('key','u'); yield('key','s'); yield None; yield from play('neu2',3); yield None; shot('g8_vor')
    st.skew=100; yield('tick',); yield None; yield('key','\x1b'); yield None; shot('g9_fortsetzen'); st.skew=500; yield MN(0,1); yield None; yield('key','\x1b'); yield None; shot('ga_noch_da')
    yield MN(-1,1); yield('tick',); yield None; shot('gb_weiter'); yield from play('mehr',2); yield None; shot('gc_vor_ende'); yield('close',)
def sc_resume():
    yield('key',' '); yield None; shot('r0_menue'); yield('key','\r'); yield None; shot('r1_brett'); yield('key','u'); yield None; yield from play('rest'); yield None; shot('r2_fertig')
    yield L(300,430); yield None; shot('r3_menue'); yield MN(1); yield None; shot('r4_haken')
    yield('key','f'); yield None; shot('r5_voll'); yield('close',)
if sys.argv[2]=='new': script=sc_new
if sys.argv[2]=='resume': script=sc_resume
def sc_aga():
    """with NORTG: starts on the AGA screen; otherwise Ctrl-A switches over and back"""
    yield None; shot('a0_titel')
    yield('key',' '); yield None
    if not NORTG: yield('key','\x01'); yield None
    shot('a1_menue'); yield MN(2); yield None; shot('a2_optionen'); yield L(470,235); yield None; shot('a3_hintergrund')
    yield L(300,235); yield None; shot('a4_steine'); yield L(290,410); yield None; shot('a5_spiel'); yield L(300,460); yield L(300,460)
    yield MN(4); yield None; shot('a6_hilfe'); yield L(300,460); yield MN(1); yield None; shot('a7_level'); yield L(230,114); yield cell(1); yield None; shot('a8_brett')
    yield from play('aga',6); yield('key','b'); yield None; shot('a9_brett2'); yield('key','\x01'); yield None; shot('aa_strg_a'); yield from play('danach',2)
    yield('key','f'); yield None; shot('ab_f'); yield('key','\x01'); yield None; yield('key','\x1b'); yield None; shot('ac_ende'); yield('close',)
if sys.argv[2]=='aga': script=sc_aga
def sc_speed():
    """what a player does most, for PROF"""
    yield None; shot('s0_title'); yield('key',' '); yield None; shot('s1_menu'); yield MN(2); yield None; shot('s2_options')
    yield L(300,235); yield None; shot('s3_set'); yield L(470,235); yield None; shot('s4_background')
    yield L(300,460); yield None; yield MN(1); yield None; shot('s5_levels'); yield L(500,420); yield None; shot('s6_levels2'); yield L(500,420); yield L(230,114); yield cell(0); yield None; shot('s7_board')
    yield from play('speed',3); yield None; shot('s8_moves'); yield('key','u'); yield None; yield('key','s'); yield None; shot('s9_shuffled'); yield('close',)
if sys.argv[2]=='speed': script=sc_speed
def sc_hud():
    """the four buttons in the header, by mouse; then German and the end of the time"""
    yield('key',' '); yield None; yield('key','\r'); yield None; shot('u0_board')
    yield L(455,41); yield None; shot('u1_hint'); yield from play('hud',2); yield L(525,41); yield None; shot('u2_undo')
    yield L(605,41); yield None; shot('u3_shuffle'); yield L(700,41); yield None; shot('u4_menu')
    yield MN(2,1); yield L(290,410); yield None; shot('u5_settings'); yield L(480,252); yield None; shot('u6_settings')
    yield L(300,460); yield L(470,410); yield L(300,460); yield MN(0,1); yield None; shot('u7_timed')
    st.skew=getattr(st,'skew',0)+100000; yield('tick',); yield None; shot('u8_time_up'); yield('key','r'); yield None; shot('u9_restart'); yield('close',)
if sys.argv[2]=='hud': script=sc_hud
def solve(tag):
    """to the end; where a board needs care and the hints lead nowhere, shuffle"""
    for i in range(4):
        yield from play(tag); yield None; yield('key','s'); yield None
def sc_deal():
    """boards are dealt anew at each start, but not by R or by continuing; then the statistics"""
    stats=lambda: (MN(3),L(300,407))
    yield('key',' '); yield None
    for e in stats(): yield e
    yield None; shot('v0_stats_empty'); yield L(300,460); yield None; shot('v1_highscores'); yield L(300,460)
    yield('key','\r'); yield None; shot('v2_board'); yield('key','r'); yield None; shot('v3_restart')
    yield from play('deal',3); yield None; shot('v4_three'); yield('key','\x1b'); yield('key','\r'); yield None; shot('v5_continued')
    yield('key','r'); yield None; shot('v6_restart'); yield from solve('first'); shot('v7_complete')
    yield L(300,372); yield None; shot('v8_again'); st.skew=getattr(st,'skew',0)+754; yield('key','s'); yield None; yield from solve('second')
    yield('key','\x1b')
    for e in stats(): yield e
    yield None; shot('v9_stats'); yield L(300,460); yield L(300,460)
    yield MN(1); yield None; shot('va_chooser'); yield L(380,114); yield None; shot('vb_jump'); yield L(517,114); yield None; yield L(500,420); yield None; shot('vc_next'); yield('key','\x1b')
    yield MN(2); yield L(470,410); yield None; yield L(290,410); yield L(480,252); yield L(300,460); yield L(300,460); yield MN(1); yield None; shot('vd_timed'); yield cell(0); yield None; shot('ve_timed'); yield('key','\x1b')
    for e in stats(): yield e
    yield None; shot('vf_stats_de'); yield('close',)
if sys.argv[2]=='deal': script=sc_deal
def sc_hard():
    """time to deal a hard level, for PROF; the log of the game has the numbers"""
    yield('key',' '); yield None
    yield MN(1); yield L(500,114); yield L(500,420); yield None
    for i in range(4): yield L(500,420)
    yield None; yield cell(5); yield None; shot('w0')
    for i in range(9): yield('key','\x1b'); yield('key','p'); yield MN(0); yield None
    yield('close',)
if sys.argv[2]=='hard': script=sc_hard
def sc_levels():
    """whole levels from each group with undo, shuffle and background change; FIRST=cell of the first page"""
    c=int(os.environ.get('FIRST','0'))
    yield('key',' '); yield None
    for g in range(3):
        yield MN(1); yield L(230+g*137,114); yield cell(c); yield None
        yield from play('l%d_a'%g,9); yield('key','u'); yield('key','s'); yield('key','b'); yield('key','d'); yield('key','d'); yield None
        yield from play('l%d_b'%g); yield None; shot('l%d_end'%g)
        yield('key','\x1b')
    yield('key','\x1b'); yield('close',)
if sys.argv[2]=='levels': script=sc_levels
def sc_pages():
    """every page of the level selection, then the boards given in LEVELS=page:cell of the easy, medium and hard group"""
    yield('key',' '); yield None; yield MN(1)
    for g in range(3):
        yield L(230+g*137,114)
        for p in range(6 if g<2 else 5): yield None; shot('p%d_%d'%(g,p)); yield L(500,420)
    yield('key','\x1b')
    for k,e in enumerate(os.environ.get('LEVELS','0:1 2:3 4:5').split()):
        p,c=map(int,e.split(':'))
        yield MN(1); yield L(230+k%3*137,114)
        for i in range(p): yield L(500,420)
        yield cell(c); yield None; shot('b%d'%k); yield('key','\x1b')
    yield('close',)
if sys.argv[2]=='pages': script=sc_pages
st.script=script()
t=time.time()
rc=vm.main(cfg_files=[],args=sys.argv[3:])
print('guarded blocks checked',getattr(st,'checked',0),'left',len(getattr(st,'guard',{})))
print('exit code',rc,'pens still held',getattr(st,'open',0),'windows',len(st.wins),'screens',len(st.scrs),'publocks',getattr(st,'lock',0),'rtg writes',st.writes,'secs %.1f'%(time.time()-t))
