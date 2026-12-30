import numpy as np
from scipy.optimize import least_squares
fr=np.fft.rfftfreq(2048,1/44100); HL,HR=np.load('build/rec/H4_L.npy'),np.load('build/rec/H4_R.npy')
f=np.array([200,250,300,400,500,600,700,800,900,1000,1150,1300,1450,1600,1800,2000,2200,2400,2600,2800,3000,3200,3400,3600]); g=lambda H:np.array([H[(fr>q*.95)&(fr<q*1.05)].mean() for q in f])
L,R=g(HL),g(HR)
def cti(h): return np.interp(np.log2(h),np.log2([10e3,40e3,100e3]),[.067,.159,.080])
def chip(f,ms):
    fc=8192e3/ms; return 20*np.log10(np.sinc(f/fc))-4*8.686*cti(fc)*(1-np.cos(2*np.pi*f/fc))
print('chip law alone, L minus R: rms error of the difference %.2f dB'%np.std((L-R)-(chip(f,490.2)-chip(f,245.5))), 'between 1 and 3.4 kHz: %.2f'%np.std(((L-R)-(chip(f,490.2)-chip(f,245.5)))[(f>=1000)&(f<=3400)]))
db=lambda x:20*np.log10(np.abs(x))
def stages(f,f0,Q,n): s=1j*f/f0; return -n*db(s*s+s/Q+1)
def butt(f,fc): return -10*np.log10(1+(f/fc)**16)-10*np.log10(1+(f/fc)**20)
def tilt(f,g_db,p): G=10**(g_db/20); s=1j*f/p; return db((G*s+1/G)/(1+s))
def hp(f,f1,n=2): s=1j*f/f1; return n*db(s/(1+s))
def run(name,filt,p0,lo,hi):
    def res(p):
        m=filt(p); a=np.r_[L-m-chip(f,490.2),R-m-chip(f,245.5)]; k=len(f); return np.r_[a[:k]-a[:k].mean(),a[k:]-a[k:].mean()]
    best=min((least_squares(res,np.array(q),bounds=(lo,hi)) for q in p0),key=lambda r:r.cost); print(f'{name:52s} rms {np.sqrt((best.fun**2).mean()):.2f} dB ',np.round(best.x,2)); return best
run('A Butterworth 8+10 (old), corner, HP',lambda p:butt(f,p[0])+hp(f,p[1]),[[3000,30]],[1000,1],[9000,400])
run('B same + tilt',lambda p:butt(f,p[0])+hp(f,p[1])+tilt(f,p[2],p[3]),[[3000,30,0,700],[4000,60,-3,700]],[1000,1,-15,200],[9000,400,15,3000])
run('C nine equal stages f0,Q + HP',lambda p:stages(f,p[0],p[1],9)+hp(f,p[2]),[[5000,.6,60]],[1000,.3,1],[20000,2,400])
run('D nine equal stages + HP + tilt',lambda p:stages(f,p[0],p[1],9)+hp(f,p[2])+tilt(f,p[3],p[4]),[[5000,.6,60,0,700],[5000,.6,60,3,700],[5000,.6,60,-3,700]],[1000,.3,1,-15,200],[20000,2,400,15,3000])
run('E pre f0,Q x4, post f0,Q x5 + HP',lambda p:stages(f,p[0],p[1],4)+stages(f,p[2],p[3],5)+hp(f,p[4]),[[5000,.6,4000,.6,60],[3000,.6,6000,.7,60]],[1000,.3,1000,.3,1],[20000,2,20000,2,400])
