# Spectrogram sheets. python3 spec.py out.png name:start:len ...
import sys,wave,zlib,struct,numpy as np
def load(n):
    w=wave.open(f'wav/{n}.wav'); return np.frombuffer(w.readframes(w.getnframes()),'<i2').astype(float)/32768,w.getframerate()
def png(p,a):
    h,w,_=a.shape; r=b''.join(b'\0'+a[y].tobytes() for y in range(h)); c=lambda t,d: struct.pack('>I',len(d))+t+d+struct.pack('>I',zlib.crc32(t+d))
    open(p,'wb').write(b'\x89PNG\r\n\x1a\n'+c(b'IHDR',struct.pack('>IIBBBBB',w,h,8,2,0,0,0))+c(b'IDAT',zlib.compress(r))+c(b'IEND',b''))
def panel(x,fs,W=1400,H=110):
    N=1024; hop=max(1,(len(x)-N)//W); win=np.hanning(N)
    S=np.array([np.abs(np.fft.rfft(x[i*hop:i*hop+N]*win)) for i in range(min(W,(len(x)-N)//hop))]).T
    f=np.fft.rfftfreq(N,1/fs); e=np.geomspace(80,8000,H+1)
    R=np.array([S[max(0,np.searchsorted(f,e[k])-1):np.searchsorted(f,e[k+1])+1].max(0) for k in range(H)])[::-1]
    d=20*np.log10(R+1e-6); v=np.clip((d-np.percentile(d,20))/45,0,1)
    im=np.zeros((H,W,3),'u1'); im[:,:v.shape[1],0]=255*np.clip(v*1.6,0,1); im[:,:v.shape[1],1]=255*np.clip(v*1.6-.5,0,1); im[:,:v.shape[1],2]=255*np.clip(.45*v+np.clip(v*3-2,0,1),0,1)
    for hz in (500,1000,2000,4000): im[H-1-np.searchsorted(e,hz),::8]=90
    return im
if __name__=='__main__':
    out=[]
    for a in sys.argv[2:]:
        n,s,l=(a.split(':')+['0','0'])[:3]; x,fs=load(n); s=float(s); l=float(l) or len(x)/fs-s
        y=x[int(s*fs):int((s+l)*fs)]; im=panel(y,fs)
        for t in range(10): im[-6:,int(t*140)]=255
        rms=[20*np.log10(np.sqrt(np.mean(y[int(k*len(y)/10):int((k+1)*len(y)/10)]**2))+1e-9) for k in range(10)]
        print(f'{n} {s:.1f}+{l:.1f}s tick {l/10:.2f}s rms/tenth',' '.join('%.0f'%r for r in rms)); out+= [im,np.full((4,1400,3),255,'u1')]
    png(sys.argv[1],np.concatenate(out))
