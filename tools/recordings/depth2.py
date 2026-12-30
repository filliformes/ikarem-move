import numpy as np
# one phase-coherent sine over the whole file, robust: maximise the points within 0.08 ms of the curve
for k,D in (('04R',.2457),('04L',.4902),('02L',.3404),('06L',.2745),('05L',.5009)):
    z=np.load(f'build/rec/mod_{k}.npz'); t,l=z['t'],z['l']; best=(0,)
    c0=np.median(l); g=np.abs(l-c0)<1.6; t,l=t[g][::3],l[g][::3]
    for f in np.arange(2.50,2.68,.002):
        s,c=np.sin(2*np.pi*f*t),np.cos(2*np.pi*f*t)
        for A in np.arange(.1,1.5,.05):
            for ph in np.arange(0,2*np.pi,.3):
                r=l-A*(s*np.cos(ph)+c*np.sin(ph)); h=np.histogram(r,bins=np.arange(c0-.6,c0+.6,.08))[0].max()
                if h>best[0]: best=(h,f,A)
    h,f,A=best; m=A/1000*np.pi*f/abs(np.sin(np.pi*f*D)); P=32e6*D/8192; print(f'{k}: rate {f:.3f} Hz, delay +-{A:.2f} ms, {100*h/len(t):.0f} % of points on the curve -> clock +-{100*m:.2f} % = +-{m*P:.1f} counts')
