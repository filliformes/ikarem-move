import numpy as np,wave,sys
from scipy.signal import stft,correlate,butter,sosfiltfilt
import matplotlib; matplotlib.use('Agg'); import matplotlib.pyplot as plt
def rd(k):
    w=wave.open(f'reference/bonedo/{k}.wav'); return np.frombuffer(w.readframes(w.getnframes()),'<i2').reshape(-1,2)/32768, w.getframerate()
if __name__=='__main__':
    fig,ax=plt.subplots(6,2,figsize=(20,24))
    for j,k in enumerate(['01','02','03','04','05','06']):
        x,fs=rd(k); out=[]
        for c in (0,1):
            f,t,Z=stft(x[:,c],fs,nperseg=2048,noverlap=2048-256); M=np.abs(Z)+1e-7
            # onset flux in log bands -> autocorrelation
            lo=np.log(M[(f>150)&(f<3500)]); fl=np.maximum(np.diff(lo,axis=1),0).sum(0); fl-=np.convolve(fl,np.ones(173)/173,'same')
            ac=correlate(fl,fl,'full')[len(fl)-1:]; ac/=ac[0]; dt=256/fs; r=np.arange(len(ac))*dt; s=(r>.07)&(r<1.3)
            i=np.where(s)[0]; pk=[q for q in i if ac[q]==ac[max(0,q-4):q+5].max()]; pk=sorted(pk,key=lambda q:-ac[q])[:6]
            out.append(' '.join(f'{r[q]*1000:.0f}:{ac[q]:.2f}' for q in pk))
            n=len(x); a=max(0,n-13*fs); seg=x[a:,c]; f,t,Z=stft(seg,fs,nperseg=1024,noverlap=1024-128)
            ax[j,c].pcolormesh(a/fs+t[::2],f[f<6000],20*np.log10(np.abs(Z[f<6000][:,::2])+1e-6),vmin=-110,vmax=-30,cmap='magma'); ax[j,c].set_title(f'{k} {"LR"[c]} last 13 s')
        print(k,'L',out[0],'\n   R',out[1])
    plt.tight_layout(); plt.savefig('build/rec/tails.png',dpi=55)
