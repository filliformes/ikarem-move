# complex gain of L and R on the delayed mid, aligned on the tracked delay of the left echo: how much of the first echo is on each side?
import sys; sys.path.insert(0,'build/rec')
from survey import *
for k,c in (('06','L'),('02','L'),('05','L'),('04','L'),('04','R')):
    x,fs=rd(k); mid=x.mean(1); z=np.load(f'build/rec/mod_{k}{c}.npz'); t,l=z['t'],z['l']; n=2048; w=np.hanning(n); f=np.fft.rfftfreq(n,1/fs); b=(f>900)&(f<2400); C=[0,0]; X=0; cnt=0
    for i in range(4,len(t)-4):
        if t[i+3]-t[i-3]>.05 or np.ptp(l[i-3:i+4])>.25: continue
        s0=int(t[i]*fs-n/2); lag=l[i]/1000*fs; i0=int(lag)
        if s0-i0<0 or s0+n>len(mid): continue
        A=np.fft.rfft(mid[s0-i0:s0-i0+n]*w); X+=(np.abs(A[b])**2); cnt+=1
        for q in (0,1): C[q]=C[q]+np.conj(A[b])*np.fft.rfft(x[s0:s0+n,q]*w)[b]*np.exp(2j*np.pi*f[b]*(lag-i0)/fs)
    g=[np.mean(np.real(v/X)) for v in C]; print(f'{k}, echo of {c}: {cnt} frames, gain on L {g[0]:+.3f}  on R {g[1]:+.3f}')
