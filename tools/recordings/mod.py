import sys; sys.path.insert(0,'build/rec')
from survey import *
from scipy.signal import lombscargle
from multiprocessing import Pool
# finer tracking: 46 ms frames every 5.8 ms, searched only +-3 ms around the known delay
J=[('06','L',274.6,1),('06','R',549.2,1),('04','R',245.8,1),('04','L',490.2,1),('02','L',340.4,1),('05','L',500.9,1)]
def job(a):
    k,c,ms,_=a; x,fs=rd(k); mid=x.mean(1); side=(x[:,0]-x[:,1])/2*(1 if c=='L' else -1)
    bp=butter(3,[500,2600],'bp',fs=fs,output='sos'); mb,sb=sosfiltfilt(bp,mid),sosfiltfilt(bp,side); n=2048; hop=256; M=int(.003*fs); d0=int(ms*fs/1000); w=np.hanning(n); o=[]
    for i in range(M,len(mid)-n-d0-M,hop):
        r=mb[i:i+n]*w; er=(r*r).sum()
        if er<n*1e-6: continue
        s=sb[i+d0-M:i+d0+M+n]; cc=correlate(s,r,'valid'); v=cc/(np.sqrt(np.convolve(s*s,w*w,'valid')*er)+1e-12); j=int(np.argmax(v))
        if 0<j<len(v)-1 and v[j]>.45: o.append((( i+d0+j+n/2)/fs, ms+(j-M+.5*(v[j-1]-v[j+1])/(v[j-1]-2*v[j]+v[j+1]))/fs*1000,v[j]))
    o=np.array(o); t,l=o[:,0],o[:,1]; med=np.median(l); g=np.abs(l-med)<2.2; t,l=t[g],l[g]
    fr=np.linspace(.15,10,4000); P=lombscargle(t,l-l.mean(),2*np.pi*fr); P/=((l-l.mean())**2).sum()/2; ix=np.argsort(-P); pk=[]
    for q in ix:
        if all(abs(fr[q]-u)>.12 for u in pk): pk.append(fr[q])
        if len(pk)==4: break
    f0=pk[0]; ph=(t*f0)%1; bins=[np.median(l[(ph>=b/16)&(ph<(b+1)/16)]) if ((ph>=b/16)&(ph<(b+1)/16)).any() else np.nan for b in range(16)]
    np.savez(f'build/rec/mod_{k}{c}.npz',t=t,l=l)
    return f'{k}{c}: {len(t)} points, median {med:.2f} ms, 5-95 % {np.percentile(l,5):.2f} .. {np.percentile(l,95):.2f}; rates Hz '+' '.join(f'{u:.3f}({P[np.argmin(abs(fr-u))]:.2f})' for u in pk)+'\n   folded on the first: '+' '.join('%.2f'%b for b in bins)
if __name__=='__main__':
    with Pool(6) as p: print('\n'.join(p.map(job,J)))
    fig,ax=plt.subplots(6,1,figsize=(20,22))
    for a,(k,c,ms,_) in zip(ax,J): z=np.load(f'build/rec/mod_{k}{c}.npz'); t0={'06':26,'04':5,'02':19,'05':19}[k]; g=(z['t']>t0)&(z['t']<t0+6); a.plot(z['t'][g],z['l'][g],'.',ms=4); a.set_title(k+c); a.grid()
    plt.tight_layout(); plt.savefig('build/rec/mod.png',dpi=48)
