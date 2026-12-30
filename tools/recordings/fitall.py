import numpy as np
from scipy.optimize import least_squares
fr=np.fft.rfftfreq(2048,1/44100); f4=np.array([200,250,300,400,500,600,700,800,900,1000,1150,1300,1450,1600,1800,2000,2200,2400,2600,2800,3000,3200,3400,3600.])
sm=lambda H:np.array([H[(fr>q*.95)&(fr<q*1.05)].mean() for q in f4])
S={'04L':(f4,sm(np.load('build/rec/H4_L.npy')),490.2,0,1.),'04R':(f4,sm(np.load('build/rec/H4_R.npy')),245.6,0,1.)}
a=np.load('build/rec/St_06L.npy'); S['06L']=(a[:,0],a[:,1],274.5,1,.7)
def cti(h): return np.interp(np.log2(h),np.log2([10e3,40e3,100e3]),[.067,.159,.080])
def chip(f,ms): fc=8192e3/ms; return 20*np.log10(np.sinc(f/fc))-4*8.686*cti(fc)*(1-np.cos(2*np.pi*f/fc))
db=lambda x:20*np.log10(np.abs(x))
def mod(p,f,ms,g):
    s=1j*f/p[0]; h=1j*f/p[2]; G=10**(g/20); u=1j*f/p[3]; return -9*db(s*s+s/p[1]+1)+2*db(h/(1+h))+db((G*u+1/G)/(1+u))+chip(f,ms)
def fit(keys,hpfix=None):
    def res(p,full=False):
        q=p.copy(); 
        if hpfix: q[2]=hpfix
        o={}
        for k in keys: f,H,ms,i,w=S[k]; r=H-mod(q,f,ms,q[4+i]); o[k]=(r-r.mean())*w
        return o if full else np.concatenate(list(o.values()))
    b=min((least_squares(res,[f0,.6,60,pv,g,0],bounds=([1500,.35,5,300,-14,-14],[15000,1.6,400,2500,14,14])) for f0 in (4000,6000) for pv in (600,1000,1600) for g in (0,5)),key=lambda r:r.cost)
    o=res(b.x,True); print(('HP fixed %g '%hpfix if hpfix else 'HP free ')+'f0 %.0f Q %.2f HP %.0f pivot %.0f tilt04 %+.1f tilt06 %+.1f | rms '%tuple(b.x)+' '.join(f'{k} {np.sqrt((v**2).mean())/S[k][4]:.2f}' for k,v in o.items())); return b.x
fit(['04L','04R','06L']); 
for h in (15,30.6,60,100): p=fit(['04L','04R','06L'],h)
p=fit(['04L','04R','06L'],30.6)
print('one repeat, tone flat, dB re 400 Hz:'); q=p.copy(); q[2]=30.6
for ms in (80,300,600,1200): print(ms,'ms',' '.join(f'{x}:{mod(q,np.array([float(x)]),ms,0)[0]-mod(q,np.array([400.]),ms,0)[0]:+.1f}' for x in (60,100,1000,1500,2000,2500,3000,4000,5000)))
