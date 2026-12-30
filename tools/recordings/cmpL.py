import sys,glob,re; sys.path.insert(0,'build/rec')
from survey import *
from multiprocessing import Pool
fs=44100; x=rd('04')[0][:270000]; st=np.array([2.343,3.35,4.383,5.403]); dry=np.fromfile('build/rec/dry04.f32','<f4')[:270000].astype(float); bp=butter(3,[300,2500],'bp',fs=fs,output='sos'); W=np.hanning(133)/np.hanning(133).sum(); T=np.arange(-2,205,2.); m=T>=2
en=lambda s:10*np.log10(np.convolve(s**2,W,'same')+1e-12); d=sosfiltfilt(bp,dry); D=en(d); on=[int((s-.02)*fs)+np.argmax(np.diff(D[int((s-.02)*fs):int((s+.03)*fs)])) for s in st]; n=int(.2*fs)
def prof(sig,nom):
    y=sosfiltfilt(bp,sig); E=en(y); o=[]
    for i in on: a=i+int((nom-1.6)*fs/1000); a+=int(np.argmax(correlate(y[a:a+n+141],d[i:i+n],'valid'))); o.append([E[int(a+t*fs/1000)] for t in T])
    v=np.median(o,0); return v-v[T>=100].mean()
seg=lambda v:' '.join(f'{v[(T>=a)&(T<b)].mean():+5.1f}' for a,b in ((2,6),(6,10),(10,14),(14,20),(20,30),(30,50),(50,100)))
def one(f):
    a=np.fromfile(f,'<f4').astype(float); h=len(a)//2; R,L=prof(a[h:],245.6),prof(a[:h],490.6); return f,R,L
if __name__=='__main__':
    rR,rL=prof(x[:,1],245.6),prof(x[:,0],490.3); print('real R',seg(rR),'| real L',seg(rL))
    with Pool(8) as p: Z=p.map(one,sorted(glob.glob('build/rec/L_*.f32')))
    e=lambda a,b:np.sqrt(((a-b)[m]**2).mean()); Z=sorted((e(R,rR),e(L,rL),re.findall('L_(.*).f32',f)[0],seg(R)) for f,R,L in Z)
    for q in Z: print('R %.2f  L(held out) %.2f  tauC_drive_tauE_limit %-16s %s'%q)
