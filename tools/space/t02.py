"""T02 Grain continuity. usage: t02.py diagnose | arms | blend | sizes | pitch | vowel"""
from nnv import *
import sys
V=lambda f,**k:sine(f,**k)
def vowel(f0=147,sec=20,F=48000,seed=2,vib=.012):
    """held synthetic vowel: glottal pulses with vibrato, jitter and three formants, -18 dBFS RMS. Not a voice recording."""
    g=np.random.default_rng(seed); n=int(sec*F); t=np.arange(n)/F; f=f0*(1+vib*np.sin(2*np.pi*5.3*t)+.003*np.cumsum(g.standard_normal(n))/np.sqrt(np.arange(1,n+1))); p=np.cumsum(f)/F; x=sum(np.sin(2*np.pi*k*p)/k**1.1 for k in range(1,40))
    from scipy.signal import lfilter
    y=0
    for fr,bw,a in ((700,90,1),(1220,110,.6),(2600,160,.35)): r=np.exp(-np.pi*bw/F); y=y+a*lfilter([1-r],[1,-2*r*np.cos(2*np.pi*fr/F),r*r],x)
    y+=.002*g.standard_normal(n); k=int(.02*F); y[:k]*=np.linspace(0,1,k); y[-k:]*=np.linspace(1,0,k); return y*10**(-18/20)/np.sqrt((y*y).mean())
def fmt(v): return ' '.join('%7.2f'%z for z in v)
G=lambda amt=100,**k:CART(3,amt,**k)
OLD=dict(alignMode=0); K=dict(alignLevel=0); PV={**K,'alignMode':2,'alignRef':1,'apartMs':0}; S={**K,'alignMode':1,'alignRef':1}; EC=dict(alignMode=2,alignRef=0); ECK={**EC,**K}; EI={**K,'alignMode':2,'alignRef':2,'apartMs':1}; PA={**PV,'apartMs':1}
what=sys.argv[1] if len(sys.argv)>1 else 'arms'
pink=pad(pink_core())
def med(y,a=16,b=23): return dB((y[a*48000:b*48000]**2).mean())
if what=='diagnose':
    print('archive (0.3.0): 1 kHz Amount 100 P05 L/R/M -8.58 -9.46 -9.50; Amount 35 L -7.97; pink L -1.54, off -1.32')
    for n,x in (('1 kHz',pad(V(1000))),('pink',pink)):
        for a in (35,100): print('  0.3.0 %-6s Amount %3d  P05 L/R/M'%(n,a),fmt(p05(run(x,G(a),sound=2)[0])))
        print('  0.3.0 %-6s cart off    P05 L/R/M'%n,fmt(p05(run(x,EBW,sound=2)[0])))
    x=pad(V(1000,sec=10)); 
    for n,o in (('0.3.0 positions',OLD),('matched to echo',EC)):
        y,r,w=run(x,G(),want='probe',**o); i=slice(16*48000,23*48000); W=w[i]; k=960; q=lambda c:W[:,c].reshape(-1,k)
        cov=q(0).mean(1); coh=np.stack([abs(q(1+c)).sum(1)/(q(4+c).sum(1)+1e-20) for c in range(3)],1); lev=dB((y[i].mean(1).reshape(-1,k)**2).mean(1)); lev-=np.median(lev)
        lo=lev<=np.percentile(lev,5); print('  %-16s window sum %.6f..%.6f | |net|/sum |parts|, mono: all frames median %.3f, lowest 5 %% of frames %.3f, correlation of level with it %.3f | taken %d of %d'%(n,cov.min(),cov.max(),np.median(coh[:,2]),np.median(coh[lo,2]),np.corrcoef(lev,dB(coh[:,2]**2))[0,1],r.taken,r.tried))
if what=='arms':
    probes=[('%g Hz'%f,pad(V(f))) for f in (80,220,997,1000,3000,4000)]+[('pink',pink),('vowel',pad(vowel())),('vowel 220',pad(vowel(220,seed=4)))]
    arms=[('off',OLD),('short',S),('long',PV),('long, 1 ms apart',PA),('echo',ECK),('echo, level',EC),('echo+prev',EI)]
    J=[((x,G()),o) for _,x in probes for _,o in arms]; R=par(J); print('Amount 100, Scatter 38, Size 64: P05 L R M | level against off, dB | taken/tried')
    for i,(n,_) in enumerate(probes):
        for j,(m,_) in enumerate(arms): y,r=R[i*len(arms)+j]; print('  %-9s %-16s'%(n,m),fmt(p05(y)),' | %6.2f | %d/%d'%(med(y)-med(R[i*len(arms)][0]),r.taken,r.tried))
if what=='blend':
    probes=[('%g Hz'%f,pad(V(f))) for f in (220,997,1000,1310,3000)]+[('pink',pink),('vowel',pad(vowel()))]; arms=[('off',OLD),('prev',PV),('echo',ECK),('echo, level',EC)]
    for a in (20,35,60): 
        R=par([((x,G(a)),o) for _,x in probes for _,o in arms]); B=par([((x,EBW),{}) for _,x in probes])
        for i,(n,_) in enumerate(probes): print('  Amount %3d %-8s'%(a,n),'   '.join('%s P05 M %6.2f lev %5.2f'%(m,p05(R[i*len(arms)+j][0])[2],med(R[i*len(arms)+j][0])-med(B[i][0])) for j,(m,_) in enumerate(arms)))
if what=='sizes':
    probes=[('220 Hz',pad(V(220))),('1 kHz',pad(V(1000))),('pink',pink),('vowel',pad(vowel()))]
    for sz in (12,64,160):
        for sc in (38,100):
            R=par([((x,G(size=sz,scatter=sc)),o) for _,x in probes for o in (OLD,PV,EC)])
            for i,(n,_) in enumerate(probes): print('  Size %3d Scatter %3d %-7s'%(sz,sc,n),' | '.join('%s taken %4d/%4d'%(fmt(p05(R[i*3+j][0])),R[i*3+j][1].taken,R[i*3+j][1].tried) for j in range(3)))
if what=='pitch':
    probes=[('220 Hz',pad(V(220))),('1 kHz',pad(V(1000))),('pink',pink),('vowel',pad(vowel()))]
    for st in (-12,-5,3,7,12):
        R=par([((x,G(gpitch=st)),o) for _,x in probes for o in (OLD,{**PA,'alignPitched':1},{**PA,'alignLevel':1,'alignPitched':1})])
        for i,(n,_) in enumerate(probes): print('  %+3d st %-7s'%(st,n),' | '.join('%s lev %6.2f taken %4d/%4d'%(fmt(p05(R[i*3+j][0])),med(R[i*3+j][0]),R[i*3+j][1].taken,R[i*3+j][1].tried) for j in range(3)))
if what=='rates':
    print('decimated search against the full-rate one: 1 kHz / 220 Hz / vowel, P05 mono, taken')
    from scipy.signal import resample_poly
    for F in (44100,96000,192000):
        def at(x): from math import gcd; g=gcd(F,48000); return resample_poly(x,F//g,48000//g)
        xs=[np.concatenate([np.zeros(F),at(z)]) for z in (sine(1000,sec=6),sine(220,sec=6),vowel(sec=6))]
        R=par([((x,G()),{**o,'rate':F}) for x in xs for o in (OLD,EC,{**EC,'alignMode':3})])
        for i,n in enumerate(('1 kHz','220 Hz','vowel')): print('  %6d %-7s'%(F,n),' | '.join('%6.2f taken %d/%d'%(p05(R[i*3+j][0],F,2,7)[2],R[i*3+j][1].taken,R[i*3+j][1].tried) for j in range(3)))
if what=='seeds':
    # the seed is fixed in the product; five different start times give five independent stretches of its sequence
    R=par([((np.concatenate([np.zeros(int((2+.337*s)*48000)),z]),G()),{**o}) for s in range(5) for z in (V(1000,sec=12),V(220,sec=12),pink_core()[:12*48000]) for o in (OLD,EC)])
    for i,n in enumerate(('1 kHz','220 Hz','pink')): print('  %-7s'%n,'  '.join('off %6.2f new %6.2f'%tuple(p05(R[s*6+i*2+j][0],48000,4,11).min() for j in (0,1)) for s in range(5)),'(worst of L, R, mono)')
if what=='clicks':
    x=np.zeros(48000*12)
    for k in range(20): put(x,48000+k*24000)
    p=vowel(sec=12); g=(np.arange(len(p))%24000<9600)*1.; from scipy.signal import lfilter
    g=lfilter([1/48.],[1,-1+1/48.],g); plos=p*g+x*.8
    for n,z in (('click train',x),('gated vowel with plosive',plos)):
        (a,ra),(b,rb)=par([((z,G()),OLD),((z,G()),EC)]); d=b-a
        e=lambda y:dB(np.sort((y[:len(y)//48*48].reshape(-1,48,2)**2).mean((1,2)))[-40:].mean())
        print('  %-26s taken %d/%d, difference re old %.1f dB, loudest 1 ms frames %.2f -> %.2f dB'%(n,rb.taken,rb.tried,dB((d*d).mean()/(a*a).mean()),e(a),e(b)))
if what=='exact':
    x=pad(vowel(sec=6)); q=lambda p,**o:run(x,p,**o)[0]; b=q(EBW)
    print('  Scatter 0, Pitch 0 equals no cartridge:',bool((q(G(scatter=0))==b).all()),' Amount 0:',bool((q(G(0))==b).all()),' LOOP equals 0.3.0:',bool((q(G(route=1,fb=60))==q(G(route=1,fb=60),sound=2)).all()))
    print('  Dual / Ping Pong Output Only finite:',[float(abs(q(G(mode=m,fb=50))).max()) for m in (1,2)])
if what=='whistle':
    y=[r[0] for r in par([((pink,G()),OLD),((pink,G()),EC)])]; from scipy.signal import welch
    f,a=welch(y[0][16*48000:32*48000,0],48000,nperseg=8192); f,b=welch(y[1][16*48000:32*48000,0],48000,nperseg=8192); k=(f>40)&(f<16000); print('  pink spectrum, new minus old: max %.2f dB, min %.2f dB'%((10*np.log10(b/a))[k].max(),(10*np.log10(b/a))[k].min()))
