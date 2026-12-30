"""Fit the MN3005 constants used by src/engine/ikarem.c to the Panasonic data sheet curves.
Points read by eye off the enlarged scan (page 26): about +-0.1 dB and +-5 %.
  python -I tools/mn3005_fit.py
"""
import numpy as np
# --- treble loss: insertion gain (dB re low frequency) against f, for three clocks (Gi-fi curve)
G = {10e3: [(1000,-.32),(1400,-.67),(2000,-1.17),(2900,-2.17),(3900,-3.17),(5000,-5.0)],
     40e3: [(4000,-.42),(7000,-1.17),(10000,-2.17),(16000,-5.0)],
     100e3:[(10000,-.37),(20000,-1.4),(30000,-2.5),(40000,-3.8),(50000,-4.9)]}
print("charge-transfer loss a = N*eps in H = sinc(f/fc) * exp(-a(1-cos(2 pi f/fc)))")
allr=[]
for fc,p in G.items():
    f,g=np.array(p).T; x=f/fc; extra=g-20*np.log10(np.sinc(x)); b=-8.686*(1-np.cos(2*np.pi*x))
    a=(b@extra)/(b@b); r=extra-a*b; allr+=list(zip(b,extra)); print(f"  fc={fc/1e3:5.0f}k a={a:.3f} rms err {np.sqrt((r**2).mean()):.2f} dB, sinc alone {np.sqrt((extra**2).mean()):.2f} dB")
b,e=np.array(allr).T; a=(b@e)/(b@b); print(f"  one value for all: a={a:.3f}, rms err {np.sqrt(((e-a*b)**2).mean()):.2f} dB")
# --- distortion: THD against input (Vrms), best bias
V=np.array([.45,.5,.6,.7,.8,.9,1.,1.2,1.4,1.57]); T=np.array([.178,.193,.217,.24,.265,.295,.33,.40,.51,.65])
CLIP=3.03/1.17   # the DC curve saturates at +-3.03 V at the OUTPUT; gain 1.15 (Gi-fi) to 1.22 (slope of the DC curve), so about 2.6 V at the input
def shape(x,a2,c,p):  # window of the DC curve, order-p knee, plus a small square term
    y=x+a2*x*x; return y/(1+(y/c)**p)**(1/p)
t=np.arange(4096)/4096*2*np.pi
def thd(v,a2,c,p,bias=0):
    s=np.abs(np.fft.rfft(shape(np.sqrt(2)*v*np.sin(t)+bias,a2,c,p)))
    return 100*np.sqrt((s[2:12]**2).sum())/s[1]
for p in (8,16,32):
    e,a2=min((sum(np.log(thd(v,a,CLIP,p)/T[i])**2 for i,v in enumerate(V)),a) for a in np.linspace(.003,.008,26))
    print(f"THD fit, clip fixed at {CLIP:.2f} V, order {p}: a2={a2:.4f}/V, rms error {np.sqrt(e/len(V))*100:.0f} %, at 1.57 V {thd(1.57,a2,CLIP,p):.2f} (sheet 0.65), bias off by 1.5 V at 0.775 V: {thd(.775,a2,CLIP,p,1.5):.1f} % (sheet 1.5)")
