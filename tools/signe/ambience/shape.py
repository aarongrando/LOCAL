# SPDX-License-Identifier: GPL-3.0-only
"""Cut the recordings into lo-fi 4-bit samples and lay them out in flash.
Run it in a folder with the recordings as wav/NNNN.wav (README.md):
python3 shape.py  ->  ambience.bin, signe_ambience_map.h, out/*.wav (each sample as the instrument decodes it)"""
import os,wave,zlib,struct,numpy as np
from spec import load
REGIONS=[(0x93000,0x97000),(0xB1000,0xDE000)]      # blank flash either side of the project area
STEP=[7,8,9,10,11,12,13,14,16,17,19,21,23,25,28,31,34,37,41,45,50,55,60,66,73,80,88,97,107,118,130,143,157,173,190,209,230,253,279,307,337,371,408,449,494,544,598,658,724,796,876,963,1060,1166,1282,1411,1552,1707,1878,2066,2272,2499,2749,3024,3327,3660,4026,4428,4871,5358,5894,6484,7132,7845,8630,9493,10442,11487,12635,13899,15289,16818,18500,20350,22385,24623,27086,29794,32767]
MOVE=[-1,-1,-1,-1,2,4,6,8]
def tick(n,p,i):
    s=STEP[i]; d=s>>3
    if n&4: d+=s
    if n&2: d+=s>>1
    if n&1: d+=s>>2
    return max(-32768,min(32767,p-d if n&8 else p+d)),max(0,min(88,i+MOVE[n&7]))
def enc(x,p=0,i=0):
    out=[]
    for v in x:
        s=STEP[i]; d=v-p; n=8 if d<0 else 0; d=abs(d)
        if d>=s: n|=4; d-=s
        if d>=s>>1: n|=2; d-=s>>1
        if d>=s>>2: n|=1
        p,i=tick(n,p,i); out.append(n)
    return out,p,i
def dec(ns,p,i):
    o=[]
    for n in ns: p,i=tick(n,p,i); o.append(p)
    return np.array(o,float)
def band(x,fs,lo,hi):
    X=np.fft.rfft(x,len(x)*2); f=np.fft.rfftfreq(len(x)*2,1/fs)
    H=1/(1+(lo/np.maximum(f,1))**8)**.5/(1+(f/hi)**16)**.5
    return np.fft.irfft(X*H)[:len(x)]
def rate(x,fs,r):
    n=int(len(x)*r/fs); return np.interp(np.arange(n)*fs/r,np.arange(len(x)),x)
def edge(x,a,b,r):
    a=int(a*r); b=int(b*r); x=x.copy(); x[:a]*=np.sin(np.linspace(0,np.pi/2,a))**2; x[-b:]*=np.cos(np.linspace(0,np.pi/2,b))**2; return x
def piece(n,at,l,lo,hi,r,slow=1.):
    x,fs=load(n); x=band(x,fs,lo,min(hi,r*.46*slow)); return rate(x[int(at*fs):int((at+l)*fs)],fs,r*slow)   # slow 1.4: 1.4 times as long and lower
def loop(n,at,l,lo,hi,r,slow=1.,x=.6,rms=.16):
    y=piece(n,at,(l+x)/slow,lo,hi,r,slow); k=int(x*r); L=int(l*r)&~1
    y=y[:L+k]; t=np.linspace(0,np.pi/2,len(y)-L); t2=len(t); z=y[:L].copy(); z[:t2]=y[:t2]*np.sin(t)+y[L:L+t2]*np.cos(t)
    g=rms/np.sqrt(np.mean(z**2)); z*=g
    # Start at a quiet crossing, even when Air opens mid-play.
    at=np.argmin(np.abs(z[1:1+r])+np.abs(z[:r]))+1
    return np.roll(np.tanh(z*1.1)/1.1,-at)
def shot(n,at,l,lo,hi,r,slow=1.,a=.02,b=.15,pk=.85):
    y=edge(piece(n,at,l/slow,lo,hi,r,slow),a,b,r); return y/np.abs(y).max()*pk
def turn(at,l,gap,r):
    """The bar ratchets round, then drops home: a late click of the same ratchet played far slower, with the latch's first 50 ms."""
    a=edge(piece('0795',at,l,250,5000,r),.002,.04,r); a/=abs(a).max()
    b=piece('0795',26.23,.2,200,5000,r,2.6); b=b*np.exp(-np.arange(len(b))/(.085*r)); b/=abs(b).max()
    c=piece('3442',.03,.2,200,5000,r); c=c*np.exp(-np.arange(len(c))/(.028*r)); c/=abs(c).max()
    k=int((l+gap)*r); y=np.zeros(k+len(b)); y[:len(a)]+=a*.5; y[k:]+=b; y[k:k+len(c)]+=c*.6
    return edge(y,.002,.08,r)/abs(y).max()*.85
def distance(y,r):
    """A few dark early reflections, rendered once, to set a call back from the keys."""
    n=int(r*.28); bed=np.zeros(n+len(y))
    bed[:len(y)]=y
    for delay,gain in ((.037,.37),(.054,.24),(.091,-.2),(.132,.17),(.181,.11),(.242,-.06),(.271,.04)):
        at=int(r*delay)
        bed[at:at+len(y)]+=gain*y
    return bed/np.abs(bed).max()*.81
def concourse(a,b,m=.4,r=4800):
    """Mix the room and its quieter second recording, then add short tiled reflections."""
    level=m*np.sqrt(np.mean(a*a)/np.mean(b*b))
    y=a+level*b
    z=.82*y+.43*np.roll(y,round(r*.078))-.25*np.roll(y,round(r*.134))+.17*np.roll(y,round(r*.291))-.28*np.roll(y,round(r*.429))+.18*np.roll(y,round(r*.561))
    z=np.tanh(z/np.sqrt(np.mean(z*z))*.168)
    # Put the seam at a quiet crossing after adding the reflections.
    at=np.argmin(abs(z[1:r+1])+abs(z[:r]))+1
    return np.roll(z,-at)
def platform():
    return concourse(loop('3041',50.53,3.4,125,1780,4800,1.21,x=.8),
                     loop('3039',.3,3.4,310,1960,4800,1.18,x=.8),.8)
def motor():
    return concourse(loop('0957',6.21,2.36,260,1760,4800,1.12,x=.8),
                     loop('3041',38.90,2.36,420,1950,4800,1.5,x=.8),.68)
def departure(r=6400):
    """Brake air just before the wheels rise. Leave a gap after the last axle."""
    y=shot('3595',.64,5.84,175,2700,r,a=1.15,b=1.1)
    for at,duration,delay,speed,gain in ((36.75,1.75,.14,1.12,.54),(46.80,2.21,3.30,1.07,.43)):
        z=shot('3039',at,duration,165,2570,r,speed,a=.08,b=.28)
        k=round(delay*r)
        y[k:k+len(z)]+=z*gain
    return y*.84/abs(y).max()

# Two beds with different periods. Leave the transients to the calls.
S=[
 ('traffic',1,6000,lambda:loop('0608',64.5,6.54,130,2380,6000,x=1.2)),
 ('tyres',  1,6400,lambda:loop('0608',58.2,3.42,510,2460,6400,x=.9)),
 ('pass',   0,7000,lambda:shot('0608',82.08,3.84,155,2850,7000,a=1.32,b=1.27)),
 ('horn',   0,5500,lambda:distance(shot('0260',0,.42,300,1300,5500,1.09,a=.04,b=.18),5500)),

 ('waves',  1,7000,lambda:loop('0266',28.85,8.65,110,3040,7000,x=1.75)),
 ('fire',   1,7000,lambda:loop('0030',34.56,4.15,480,3150,7000,x=.8,rms=.101)),
 ('tern',   0,7800,lambda:distance(shot('0267',7.79,.71,1930,3460,7800,1.32,a=.23,b=.22),7800)),
 ('terns',  0,7800,lambda:distance(shot('0267',6.42,2.35,1890,3450,7800,1.2,a=.25,b=.26),7800)),

 ('wind',   1,6400,lambda:loop('0907',64.8,7.04,185,2880,6400,x=1.38)),
 ('leaves', 1,7500,lambda:loop('0904',92.32,3.52,730,2920,7500,x=.92)),
 ('robin',  0,9600,lambda:distance(shot('1672',.14,1.89,1450,4650,9600,1.19,a=.11,b=.15),9600)),
 ('song',   0,9600,lambda:shot('3572',2.365,1.22,1450,4000,9600,1.31,a=.14,b=.16)),
 ('chirp',  0,9600,lambda:shot('3572',49.055,.52,1770,3660,9600,1.28,a=.12,b=.18)),

 ('platform',1,4800,platform),
 ('motor',  1,4800,motor),
 ('train',  0,6400,departure),
 ('stile_a',0,8000,lambda:turn(15.95,.25,.03,8000)),
 ('stile_b',0,8000,lambda:turn(25.68,.62,.02,8000)),
]
def wav(p,x,r):
    w=wave.open(p,'wb'); w.setparams((x.ndim,2,r,0,'NONE','')); w.writeframes(np.clip((x.T if x.ndim>1 else x)*32767,-32768,32767).astype('<i2').tobytes()); w.close()
def build():
    os.makedirs('out',exist_ok=True); items=[]
    for name,lp,r,f in S:
        x=f(); x=np.round(x[:len(x)&~1]*32767).astype(int).tolist(); p,i=0,0
        if lp:
            for _ in range(4): _,p,i=enc(x,p,i)
        ns,_,_=enc(x,p,i); y=dec(ns,p,i); e=y-np.array(x)
        snr=10*np.log10(np.mean(np.array(x,float)**2)/np.mean(e**2))
        data=bytes(ns[k]|ns[k+1]<<4 for k in range(0,len(ns),2))
        items.append(dict(name=name,loop=lp,rate=r,n=len(ns),p=p,i=i,data=data,y=y/32768,seam=abs(y[-1]-y[0])/32768))
        print(f'{name:14s} {len(data):6d} B {len(ns)/r:5.2f} s {r:5d} Hz  snr {snr:4.1f} dB  rms {20*np.log10(np.sqrt(np.mean((y/32768)**2))):5.1f}  seam {items[-1]["seam"]:.3f}')
        wav(f'out/{name}.wav',np.concatenate([y,y])/32768 if lp else y/32768,r)
    return items
DIR=0xDD000+0x1000-16-16*len(S)                   # the last bytes, written last: until then the player stays silent
def pack(items):
    """Pack the small region first; no sample crosses from one region to the other."""
    free=[list(REGIONS[0]),[REGIONS[1][0],DIR]]
    flash=bytearray(b'\xff'*sum(b-a for a,b in REGIONS)); at=lambda off: off-REGIONS[0][0] if off<REGIONS[0][1] else off-REGIONS[1][0]+REGIONS[0][1]-REGIONS[0][0]
    small=[]; room=free[0][1]-free[0][0]
    best={0:[]}                                  # fill the 16 KB exactly as full as it will go
    for k,i in enumerate(items):
        for used,l in list(best.items()):
            n=used+len(i['data'])
            if n<=room and n not in best: best[n]=l+[k]
    small=best[max(best)]
    for k,i in enumerate(items):
        r=free[0 if k in small else 1]; i['off']=r[0]; r[0]+=len(i['data'])
        if r[0]>r[1]: raise SystemExit('the samples do not fit')
        flash[at(i['off']):at(i['off'])+len(i['data'])]=i['data']
    d=b''.join(struct.pack('<IIHhBBH',i['off'],i['n'],round(i['rate']*65536/44100),i['p'],i['i'],i['loop'],0) for i in items)
    flash[at(DIR):at(DIR)+len(d)]=d
    ident=zlib.crc32(flash[:-16])
    flash[-16:]=struct.pack('<4sIII',b'SGAM',ident,len(items),DIR)
    for s in range(0x1000,len(flash)+1,0x1000):    # nothing here may read as an update record
        assert flash[s-0x100+6:s-0x100+8]!=b'AT'
    return bytes(flash),ident,[r[1]-r[0] for r in free]
if __name__=='__main__':
    it=build(); flash,ident,left=pack(it)
    open('ambience.bin','wb').write(flash)
    with open('signe_ambience_map.h','w') as f:
        f.write('/* Generated by tools/signe/ambience/shape.py with signe_ambience.bin. */\n')
        f.write(f'#define SG_AMB_ID 0x{ident:08x}u\n#define SG_AMB_TAIL 0x{REGIONS[1][1]-16:x}u\n#define SG_AMB_DIR 0x{DIR:x}u\n#define SG_AMB_BYTES {len(flash)}u\n')
        split=REGIONS[0][1]-REGIONS[0][0]
        f.write(f'#define SG_AMB_CRC_A 0x{zlib.crc32(flash[:split]):08x}u\n#define SG_AMB_CRC_B 0x{zlib.crc32(flash[split:-16]):08x}u\n')
        f.write(f"#define SG_AMB_SOUND 0x{zlib.crc32(b''.join(np.round(i['y']*32768).astype('<i2').tobytes() for i in it)):08x}u /* every sample, decoded in order */\n")
        f.write('enum { '+', '.join('SA_'+i['name'].upper() for i in it)+', SA_ITEMS };\n')
    print('total',sum(len(i['data']) for i in it),'of',len(flash),'left',left,hex(ident))
