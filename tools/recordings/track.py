# side = (wetL - wetR)/2 has no dry. Per frame: align it on the delayed mid, keep the lag (modulation) and add up the cross-spectrum (response)
import sys; sys.path.insert(0,'build/rec')
from survey import *
from multiprocessing import Pool
JOBS=[('04','L',490.2),('04','R',245.5),('01','L',989.3),('01','R',496.4),('02','L',340.6),('02','R',680.9),('03','L',558.7),('03','R',160.5),('05','L',501.4),('06','L',273.7)]
F=np.array([200,300,400,600,800,1000,1300,1600,2000,2300,2600,3000,3400])
def job(a):
    k,c,ms=a; x,fs=rd(k); mid=x.mean(1); side=(x[:,0]-x[:,1])/2*(1 if c=='L' else -1)
    bp=butter(3,[250,2200],'bp',fs=fs,output='sos'); mb,sb=sosfiltfilt(bp,mid),sosfiltfilt(bp,side)
    n=4096; hop=1024; M=int(.012*fs); d0=int(ms*fs/1000); w=np.hanning(n); lag=[];tt=[];q=[]; f=np.fft.rfftfreq(n,1/fs)
    Sxy=np.zeros(len(f),complex);Sxx=np.zeros(len(f));Syy=np.zeros(len(f))
    for i in range(M,len(mid)-n-d0-M,hop):
        r=mb[i:i+n]*w; s=sb[i+d0-M:i+d0+M+n]; er=(r*r).sum()
        if er<n*3e-6: continue
        cc=correlate(s,r,'valid'); en=np.sqrt(np.convolve(s*s,w*w,'valid')*er)+1e-12; v=cc/en; j=int(np.argmax(v))
        if j in (0,len(v)-1): continue
        d=.5*(v[j-1]-v[j+1])/(v[j-1]-2*v[j]+v[j+1]); lag.append((j+d-M)/fs*1000); tt.append(i/fs); q.append(v[j])
        if v[j]>.75:
            A=np.fft.rfft(mid[i:i+n]*w); B=np.fft.rfft(side[i+d0-M+j:i+d0-M+j+n]*w); Sxy+=np.conj(A)*B; Sxx+=np.abs(A)**2; Syy+=np.abs(B)**2
    lag,tt,q=map(np.array,(lag,tt,q)); np.savez(f'build/rec/tr_{k}{c}.npz',lag=lag,t=tt,q=q)
    g=q>.8; H=20*np.log10(np.abs(Sxy)/Sxx+1e-9)+6.02; coh=np.abs(Sxy)**2/(Sxx*Syy+1e-20); b=lambda A,p:A[(f>p*.94)&(f<p*1.06)].mean()
    np.save(f'build/rec/Hs_{k}{c}.npy',np.array([[b(H,p),b(coh,p)] for p in F]))
    r0=b(H,800); L=lag[g]; return f'{k}{c} {ms:.0f} ms  good frames {g.sum()}/{len(q)}  lag 5/50/95 % '+(' '.join('%.2f'%v for v in np.percentile(L,[5,50,95])) if len(L) else '-')+f' ms | gain800 {r0:+.1f} | '+' '.join(f'{p}:{b(H,p)-r0:+.1f}({b(coh,p):.1f})' for p in F)
if __name__=='__main__':
    with Pool(8) as p: print('\n'.join(p.map(job,JOBS)))
    fig,ax=plt.subplots(5,2,figsize=(20,20))
    for a,(k,c,ms) in zip(ax.flat,JOBS): z=np.load(f'build/rec/tr_{k}{c}.npz'); g=z['q']>.6; a.scatter(z['t'][g],z['lag'][g],s=5,c=z['q'][g],cmap='viridis'); a.set_title(f'{k}{c} {ms}'); a.set_ylim(-12,12); a.grid()
    plt.tight_layout(); plt.savefig('build/rec/track.png',dpi=50)
