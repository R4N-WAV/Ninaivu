"""Stage B, C, D and T04, T08, T09, T11 measurements on the real engine. usage: stages.py PACK section..."""
import sys,numpy as np
from concurrent.futures import ThreadPoolExecutor
from nnv import *
import law_fit as LF
F=48000; pack=sys.argv[1]; pm=lambda f,J: list(ThreadPoolExecutor(4).map(f,J))
def voice(sec,seed=5):   # the harness's synthetic phrase would need the toolkit; vowel-like pulses with sibilant bursts instead
    g=np.random.default_rng(seed); n=int(sec*F); t=np.arange(n)/F; ph=np.cumsum(180*(1+.06*np.sin(2*np.pi*.9*t)))/F; x=np.zeros(n); x[1:]=(np.diff(np.floor(ph))>0)
    y=np.zeros(n)
    from scipy.signal import lfilter
    for fc,bw,a in ((600,80,1),(1700,120,.5),(2700,160,.33)): r=np.exp(-np.pi*bw/F); y+=a*lfilter([1-r],[1,-2*r*np.cos(2*np.pi*fc/F),r*r],x)
    syl=(t%.25)/.25; env=np.clip(syl/.08,0,1)*np.clip((1-syl)/.3,0,1)*((t//.25)%4!=3); s=np.diff(g.normal(size=n+1))*.02*((t//.25)%2==1)*(syl<.3); y=y/abs(y).max()*env+s; return .5*y/abs(y).max()
def C_pads():
    R=LF.rows(pack); R=R[(R[:,0]==50)]
    def go(cfg):
        snd,sat,pad,ret=cfg; q=lambda f,l:(lambda y:(lambda z:np.r_[z[0]+ret-l,z[1:]-z[0]])(lines(y[:,0],[k_of(f)*h for h in (1,3,5,7)])))(render(sine(k_of(f),l+pad,3.3),sound=snd,sat=sat)[0])
        m=np.array([q(r[1],r[2]) for r in R]); ref={f:q(f,-36)[0] for f in set(R[:,1])}; m[:,0]-=[ref[f] for f in R[:,1]]; d=m-R[:,4:]; o=np.where(np.maximum(m[:,1:],R[:,5:])>-90,d[:,1:],np.nan)
        return 'H1 shape rms %.2f max %.2f | odd median %.1f p95 %.1f max %.1f'%(np.sqrt((d[:,0]**2).mean()),abs(d[:,0]).max(),np.nanmedian(abs(o)),np.nanpercentile(abs(o),95),np.nanmax(abs(o)))
    J=[('Updated 50 %',(1,50,0,0)),('Updated 12 % (default)',(1,12,0,0)),('Updated 75 %, -12 in, +9.004 out',(1,75,-12,9.004)),('Updated 50 %, -9 in, +5.968 out',(1,50,-9,5.968)),('Studio 50 %',(2,50,0,0))]
    for (n,_),r in zip(J,pm(go,[j[1] for j in J])): print('  %-34s'%n,r)
def D_top():
    E=[[float(x) for x in r[1:8]] for r in pack_table(pack,'B01') if r[0]=='E' and r[1]=='100' and r[2]=='999']
    for top in (9,12,15):
        r=pm(lambda e:(lambda q:[q[0]-e[2],*(q[1:]-q[0])])(lines(render(sine(k_of(999),e[2],3.3),sound=2,sat=100,studio=dict(top=top))[0][:,0],[k_of(999)*h for h in (1,3,5,7)])),E); q=r[0][0]
        print('  top +%d dB: '%top+' | '.join('%d: H1 %.1f (E %.1f) H3 %.1f (%.1f) H5 %.1f (%.1f)'%(e[2],m[0]-q,e[3]-2.278,m[1],e[4],m[2],e[5]) for e,m in zip(E,r) if e[2] in (-24,-18,-6)))
def T04():
    def im(a):
        snd,sat,lv,fl,fh,ra,ph=a; fl=round(fl*131072/F)*F/131072; fh=round(fh*131072/F)*F/131072; A=10**(lv/20); t=np.arange(int(3.3*F))/F; x=A*(ra*np.sin(2*np.pi*fl*t)+(1-ra)*np.sin(2*np.pi*fh*t+ph)); y,_=render(x,sound=snd,sat=sat,drift=0,time=100); q=10**(lines(y[:,0],[fh]+[fh+k*fl for k in (-4,-3,-2,-1,1,2,3,4)],half=6)/10); return 10*np.log10(np.nansum(q[1:])/q[0]+1e-20)
    print('  60 Hz + 7 kHz 4:1 noon, IM sum re 7 kHz: -18 dBFS Updated %.1f Studio %.1f (E -60.93, archive N -28.10); -6 dBFS Updated %.1f Studio %.1f (E -28.02, archive N -9.28)'%tuple(im((s,50,l,60,7000,.8,0)) for l in (-18,-6) for s in (1,2)))
    for lv in (-18,-12,-6):
        J=[(fl,fh,ra,ph) for fl in (60,120,240) for fh in (3000,5000,7000) for ra in (.8,.5,.2) for ph in (0,np.pi/2)]; u=np.array(pm(lambda j:im((1,50,lv,*j)),J)); s=np.array(pm(lambda j:im((2,50,lv,*j)),J))
        print('  %d dBFS noon, 54 pairs: Studio minus Updated median %.1f dB, worst %.1f dB'%(lv,np.median(s-u),(s-u).max()))
    for snd in (1,2):   # gain of a 20 ms tone after a gap, relative to the same tone at the start
        out=[]
        for gap in (5,20,100,500):
            n=int(.25*F); b=.5*np.sin(2*np.pi*1000*np.arange(n)/F); b2=b[:960]; x=np.r_[b,np.zeros(int(gap*F/1000)),b2,np.zeros(9600)]; y=render(x,sound=snd,sat=50,drift=0,time=100)[0][:,0]; r=render(np.r_[b2,np.zeros(9600)],sound=snd,sat=50,drift=0,time=100)[0][:,0]; a=4800+n+int(gap*F/1000); out.append(20*np.log10(np.std(y[a+100:a+900])/np.std(r[4900:5700])))
        print('  gain after a gap of 5/20/100/500 ms vs a rested start:',{1:'Updated',2:'Studio'}[snd],np.round(out,2),'dB')
def B_space():
    x=voice(4); 
    for w in (0,25,50,75,100):
        y,_=render(x,sound=2,width=w); L,R=y[:,0],y[:,1]; m0=render(x,sound=2,width=0)[0].mean(1); c=[np.vdot(L[2000:-2000],np.roll(R,k)[2000:-2000])/np.sqrt((L**2).sum()*(R**2).sum()) for k in range(-720,721,4)]; S=(L-R)/2; M=(L+R)/2
        print('  Width %3d: L/R correlation at zero lag %+.3f, best %+.3f at %+.2f ms, side/mid %.1f dB, half-sum minus Width 0 peak %.1e'%(w,c[180],max(c),(np.argmax(c)-180)*4/48,db(np.std(S)/np.std(M)) if S.any() else -999,abs(M-m0).max()))
    # linear two-history parity fixture (Pack section 8): odd repeats at D-4w/+4w ms, even at D+6w/-6w, feedback unshifted
    D=4819; g=.6; n=len(x)
    def parity(sig,w):
        y=np.zeros((n,2)); k=1; a=1
        while k*D<n:
            for ch,s in ((0,(-4,6)),(1,(4,-6))):
                d=k*D+int(round(s[(k+1)%2]*w*48)); y[d:,ch]+=a*sig[:n-d]
            a*=g; k+=1
        return y
    single=np.zeros(n); k=1
    while k*D<n: single[k*D:]+=g**(k-1)*x[:n-k*D]; k+=1
    for w in (0,.25,.5,1):
        y=parity(x,w); m=y.mean(1); f=np.fft.rfftfreq(n,1/F); P=lambda z:np.abs(np.fft.rfft(z))**2; r=[10*np.log10(P(m)[(f>=a)&(f<b)].sum()/P(single)[(f>=a)&(f<b)].sum()) for a,b in ((100,300),(300,1000),(1000,3000),(3000,8000))]
        print('  parity w=%.2f: L/R offset R1 %+.0f R2 %+.0f ms; mono level vs centred 100-300/300-1k/1-3k/3-8k Hz: %s dB; w=0 equals the loop: %s'%(w,8*w,-12*w,np.round(r,2),np.allclose(y[:,0],single,atol=1e-12) if w==0 else '-'))
def T09():
    for snd in (1,2):
        for dr in (0,.25,1):
            y,_=render(sine(k_of(5000),-18,8),sound=snd,sat=50,drift=dr); y=y[F:,0]; t=np.arange(len(y))/F; z=y*np.exp(-2j*np.pi*k_of(5000)*t); z=z[:len(z)//960*960].reshape(-1,960)@np.hanning(960); p=-np.unwrap(np.angle(z))/(2*np.pi*k_of(5000))*1e6; p-=np.polyval(np.polyfit(np.arange(len(p)),p,1),np.arange(len(p))); print('  %s drift %.2f: wander %.2f us RMS, %.1f us p-p'%({1:'Updated',2:'Studio'}[snd],dr,p.std(),np.ptp(p)))
def T11():
    for rate in (44100,48000,96000,192000):
        for snd in (1,2):
            w=0
            for frac in (0,.13,.25,.5,.77):   # 400 ms apart, so the 25 Hz tail is inside each window
                d=int(.4*rate)+frac; x=np.zeros(int(1.21*rate)); x[0]=1e-3; y=render(x,rate=rate,sound=snd,sat=0,fb=94,drift=0,time=d*1000/rate)[0][:,0]; h=int(.01*rate); a,b=(np.abs(np.fft.rfft(y[int(k*d)-h:int((k+1)*d)-h],2**19)) for k in (1,2)); f=np.fft.rfftfreq(2**19,1/rate); m=(f>5)&(f<min(.49*rate,23900)); r=(b/a)[m]; w=max(w,r.max()); at=f[m][r.argmax()]
            print('  %6d Hz %s: largest small-signal gain per pass at Feedback 94: %.4f (near %.0f Hz)'%(rate,{1:'Updated',2:'Studio'}[snd],w,at))
    x=voice(6)*1.8
    for fb in (40,60,94):
        for snd in (1,2): _,r=render(np.r_[x,np.zeros(4*F)],sound=snd,sat=12,fb=fb); print('  voice peaking at %.1f dBFS, Feedback %d, Saturation 12, %s: tape peak %.2f, return knee %d samples, wet knee %d, sanitize %d'%(db(abs(x).max()),fb,{1:'Updated',2:'Studio'}[snd],r.maxTape,r.fbKnee,r.wetKnee,r.sanitize))
for s in sys.argv[2:]: print('==',s); globals()[s]()
