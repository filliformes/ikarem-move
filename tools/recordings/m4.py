import sys; sys.path.insert(0,'build/rec')
from survey import *
from scipy.signal import resample_poly,welch
x,fs=rd('04'); mid=x.mean(1)
hp=butter(4,4500,'hp',fs=fs,output='sos'); h=sosfiltfilt(hp,mid); en=np.sqrt(np.convolve(h**2,np.ones(441)/441,'same'))
# stabs: loud above 4.5 kHz for > 150 ms
on=en>en.max()*.12; ed=np.flatnonzero(np.diff(on.astype(int))); st=[(a,b) for a,b in zip(ed[::2],ed[1::2]) if b-a>.12*fs]
print(len(st),'stabs, starts',[round(a/fs,3) for a,b in st],'lengths ms',[int((b-a)/fs*1000) for a,b in st])
bp=butter(4,[300,2500],'bp',fs=fs,output='sos'); y=[sosfiltfilt(bp,x[:,c]) for c in (0,1)]; m=sosfiltfilt(bp,mid)
nf=2048; fr=np.fft.rfftfreq(nf,1/fs); D=[]; E=[[],[]]; T=[[],[]]; C=[[],[]]; G=[[],[]]
def psd(s): return welch(s,fs,nperseg=1024,noverlap=768,nfft=nf)[1]
for a,b in st:
    a0=a+int(.02*fs); n=min(b-a,int(.215*fs))-int(.03*fs); r=m[a0:a0+n]
    for c,(lo,hi) in ((1,(.22,.30)),(0,(.46,.56))):
        i0,i1=a0+int(lo*fs),a0+int(hi*fs)
        if i1+n>len(x): continue
        q=y[c][i0:i1+n]; cc=correlate(q,r,'valid'); e=np.sqrt(np.convolve(q**2,np.ones(n),'valid')*(r**2).sum()); k=np.argmax(np.abs(cc)/e); v=(cc/e)
        # parabolic peak
        p=np.abs(v); d=0 if k in (0,len(v)-1) else .5*(p[k-1]-p[k+1])/(p[k-1]-2*p[k]+p[k+1]); 
        T[c].append((i0+k+d-a0)/fs*1000); C[c].append(v[k]); s=i0+k
        # delay at start and end of the stab: speed (pitch) of the echo
        h2=n//3; sl=[]
        for o in (0,n-h2):
            rr=m[a0+o:a0+o+h2]; w=y[c][s+o-80:s+o+h2+80]; cc2=correlate(w,rr,'valid'); kk=np.argmax(cc2*np.sign(v[k])); dd=.5*(cc2[kk-1]-cc2[kk+1])/(cc2[kk-1]-2*cc2[kk]+cc2[kk+1]) if 0<kk<len(cc2)-1 else 0; sl.append(kk+dd-80)
        G[c].append(1731*(sl[1]-sl[0])/(n-h2)*-1)   # cents
        E[c].append(psd(x[s:s+n,c])/psd(mid[a0:a0+n]))
for c in (1,0):
    t=np.array(T[c]); print('LR'[c],'delay ms',np.round(t,2),'\n  corr',np.round(C[c],2),'\n  pitch cents',np.round(G[c],0))
    H=10*np.log10(np.exp(np.median(np.log(np.array(E[c])),0))); np.save(f'build/rec/H4_{"LR"[c]}.npy',H)
    print('  gain dB:',' '.join(f'{f0}:{H[(fr>f0*.94)&(fr<f0*1.06)].mean():+.1f}' for f0 in (100,150,200,300,400,600,800,1000,1300,1600,2000,2300,2600,2800,3000,3200,3400,3600,3800,4000,4500,5000,6000)))
