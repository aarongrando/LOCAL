import spec,numpy as np,wave,sys
from shape import S
def ld(p):
    w=wave.open(p); r=w.getframerate(); x=np.frombuffer(w.readframes(w.getnframes()),'<i2')/32768.
    n=int(len(x)*22050/r); return np.interp(np.arange(n)*r/22050,np.arange(len(x)),x)
P=[]
for group in ([name for name,loop,_,_ in S if loop==kind] for kind in (1,0)):
    for k in range(0,len(group),4):
        row=[]
        for n in group[k:k+4]: row+=[spec.panel(ld(f'out/{n}.wav'),22050,W=345,H=150),np.full((150,5,3),255,'u1')]
        row=np.concatenate(row,1); full=np.full((154,1400,3),255,'u1'); full[:150,:row.shape[1]]=row; P.append(full)
spec.png(sys.argv[1],np.concatenate(P))
