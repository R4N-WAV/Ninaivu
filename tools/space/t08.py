"""T08 on the engine (no analyzer plug-in here): sidebands of a held tone with and without tape movement, harmonics at four
levels, first-echo magnitude and phase, 7 + 8 kHz products. The centred echo of the new sound against 0.3.0. usage: t08.py"""
from nnv import *
F=48000
def spec(y): n=8*F; z=y[3*F:3*F+n]; w=np.hanning(n); return np.abs(np.fft.rfft(z*w))**2/(w.sum()/2)**2
def band(P,f,h=3): k=int(round(f*8)); return dB(P[k-h:k+h+1].sum()/1.5)
print('1 kHz, wet eighth: energy 2-200 Hz either side of the carrier, dBc (archive -35.0, Studio Tape -145)')
for s,d in ((2,1),(3,1),(3,0)):
    P=spec(run(sine(1000,12),EBW,sound=s,drift=d)[0][:,0]); k=np.arange(len(P))/8; m=((abs(k-1000)>=2)&(abs(k-1000)<=200)); c=P[(abs(k-1000)<.5)].sum(); print('  sound %s, tape movement %s: %.2f'%({2:'0.3',3:'0.4 centred'}[s],'on' if d else 'off',dB(P[m].sum()/c)))
print('harmonics, wet eighth, drive 0, movement off: fundamental gain | H2 H3 H4 dBc (0.4 centred; split 8 the same within .01?)')
w=0
for f in (100,1000,5000):
    for l in (-30,-18,-12,-6):
        a,b,c=(run(sine(f,12,l),EBW,drift=0,**o)[0][:,0] for o in (dict(sound=2),{},dict(splitMs=8))); assert (a==b).all(); P,Q=spec(b),spec(c); g=band(P,f); q=[band(P,f*h)-g for h in (2,3,4) if f*h<22000]; w=max(w,abs(band(Q,f)-g)); print('  %5d Hz %4d dBFS: %6.3f | %s'%(f,l,g-l,' '.join('%.1f'%v for v in q)))
print('  largest change of the fundamental by the split: %.4f dB; centred output byte-identical to 0.3.0 at all twelve points'%w)
x=sine(7000,12,-18)+sine(8000,12,-18)
P=spec(run(x,EBW,drift=0)[0][:,0]); print('7 + 8 kHz at -18 each: 1 kHz %.1f, 6 kHz %.1f, 9 kHz %.1f dBc'%tuple(band(P,f)-band(P,7000) for f in (1000,6000,9000)))
i=np.zeros(3*F); i[F]=.25; (a,_),(b,_)=run(i,EBW,drift=0),run(i,EBW,drift=0,splitMs=8); g=lambda y,c:np.fft.rfft(y[F+12000+c-2048:F+12000+c+6144])/.25
A,L,R=g(a[:,0],0),g(b[:,0],-192),g(b[:,1],192); print('first echo, impulse: split ears against the centred one after taking out +-4 ms: magnitude %.2e dB, phase %.2e rad'%(max(abs(20*np.log10(abs(z[4:3500]/A[4:3500]))).max() for z in (L,R)),max(abs(np.angle(z[4:3500]/A[4:3500])).max() for z in (L,R))))
