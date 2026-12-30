import numpy as np
from scipy.optimize import least_squares
# clock wobble m from the delay wobble: amplitude = m/(pi f) |sin(pi f D)|, robust sine fit in 2.5 s windows
for k,D in (('06L',.2745),('04R',.2457),('04L',.4902),('02L',.3404),('05L',.5009)):
    z=np.load(f'build/rec/mod_{k}.npz'); t,l=z['t'],z['l']; o=[]
    for a in np.arange(t[0],t[-1]-2.5,1.25):
        g=(t>=a)&(t<a+2.5)
        if g.sum()<150: continue
        b=min((least_squares(lambda p:np.clip(p[0]+p[1]*np.sin(2*np.pi*p[3]*(t[g]-a))+p[2]*np.cos(2*np.pi*p[3]*(t[g]-a))-l[g],-9,9),[np.median(l[g]),.3*np.cos(q),.3*np.sin(q),2.6],loss='soft_l1',f_scale=.05,bounds=([0,-3,-3,2.3],[999,3,3,2.9])) for q in (0,1.6,3.1,4.7)),key=lambda r:r.cost)
        r=np.abs(b.fun); 
        if np.median(r)<.12*max(.3,np.hypot(*b.x[1:3])): o.append((np.hypot(*b.x[1:3]),b.x[3]))
    if not o: print(k,'no clean window'); continue
    A,f=np.median(o,0); m=A/1000*np.pi*f/abs(np.sin(np.pi*f*D)); P=32e6*D/8192
    print(f'{k}: {len(o)} windows, rate {f:.3f} Hz (spread {np.std([q[1] for q in o]):.3f}), delay +-{A:.3f} ms -> clock +-{100*m:.2f} % = +-{m*P:.1f} counts of {P:.0f}')
