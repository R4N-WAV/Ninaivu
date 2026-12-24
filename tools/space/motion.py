"""Grain movement (T02) and the four other cartridges (T04): stereo treatment alone, split alone, both.
usage: motion.py grain | families | stereo | resonance | clicks"""
from nnv import *
import sys
what=sys.argv[1]; pink=pad(pink_core()); G=lambda amt=100,**k:CART(3,amt,**k); M=lambda **k:dict(movement=1,**k)
def line(n,y,extra=''): m=stereo(y); print('  %-34s B %7.2f F %6.2f bias %6.2f SD %5.2f P95 %5.2f RMS %7.2f %s'%(n,m['B'],m['F'],m['bias'],m['sd'],m['p95'],m['rms'],extra))
if what=='grain':
    arms=[('0.3.0 pan law',{})]+[('paired s %g'%s,M(grainPan=s)) for s in (.35,.5,.7,.85,1)]+[('unpaired s %g'%s,M(grainPan=s,grainPaired=0)) for s in (.5,.7)]+[('R window 0.94',M(grainPan=0,grainRight=.94)),('R window 1.06',M(grainPan=0,grainRight=1.06)),('split 8',dict(splitMs=8)),('split 8 + paired .7',M(grainPan=.7,splitMs=8))]
    t=pad(sine(1000)); R=par([((x,G()),o) for _,o in arms for x in (pink,t)])
    for i,(n,_) in enumerate(arms): line(n,R[2*i][0],'| 1 kHz P05 %s | pink P05 %s'%(' '.join('%.2f'%v for v in p05(R[2*i+1][0])),' '.join('%.2f'%v for v in p05(R[2*i][0]))))
FAM=[(0,'Ripple','rippleQ',(.015,.03)),(1,'Resonance','resCents',(1.5,3)),(2,'Fold','foldQ',(.01,.03))]
if what=='families':
    for c,n,k,vals in FAM+[(4,'Pitch',None,())]:
        print(n); arms=[('as 0.3.0',{}),('split 8',dict(splitMs=8))]+[(f'{k} {v}',M(**{k:v})) for v in vals]+[(f'split 8 + {k} {vals[-1]}',M(splitMs=8,**{k:vals[-1]})) for _ in vals[:1]]
        for amt in (35,100):
            R=par([((pink,CART(c,amt)),o) for _,o in arms])
            for (a,_),(y,_) in zip(arms,R): line('Amount %3d %s'%(amt,a),y)
if what=='stereo':
    print('independent stereo and anti-phase input: B in dB (no collapse) and level against no treatment'); st=pad(pink_core(both=True)); an=pad(np.stack([pink_core(),-pink_core()],1)); hard=pad(np.stack([pink_core(),0*pink_core()],1))
    for c,n,k,vals in FAM+[(3,'Grain','grainPan',(.7,))]:
        R=par([((x,CART(c)),o) for x in (st,an,hard) for o in ({},M(**{k:vals[-1]}))])
        d=lambda i:(stereo(R[i][0])['B'],stereo(R[i+1][0])['B'],stereo(R[i+1][0])['rms']-stereo(R[i][0])['rms']); print('  %-10s independent %6.2f -> %6.2f (%+.2f dB)  anti-phase %7.2f -> %7.2f (%+.2f dB)  hard left: right side %.1f dB'%((n,)+d(0)+d(2)+(dB((R[5][0][:,1]**2).mean()/(R[5][0][:,0]**2).mean()),)))
if what=='resonance':
    x=np.zeros(48000*9); put(x,48000); 
    for v in (0,1.5,3):
        y,_=run(x,CART(1),**M(resCents=v)); z=y[int(1.27*48000):int(3.27*48000)]; w=np.hanning(len(z)); f=np.fft.rfftfreq(8*len(z),1/48000); out=[]
        for q in (z[:,0],z[:,1]): s=abs(np.fft.rfft(q*w,8*len(z))); k=(f>200)&(f<240); i=np.argmax(np.where(k,s,0)); a,b,c=np.log(s[i-1:i+2]); out.append(f[i]+(a-c)/2/(a-2*b+c)*f[1])
        from scipy.signal import butter,sosfiltfilt; so=butter(4,(200,240),'bp',fs=48000,output='sos'); env=lambda q:dB((sosfiltfilt(so,q)[:432000//960*960].reshape(-1,960)**2).mean(1))
        e=[env(q) for q in (y[:,0],y[:,1],y.mean(1))]; t=np.arange(450)*.02; k=(t>1.35)&(t<2.0); T=[-60/np.polyfit(t[k],q[k],1)[0] for q in e]; late=(t>1.3)&(t<2.6); dev=(e[2]-e[0])[late]
        print('  %.1f ct: L %.3f R %.3f Hz (centre 220), T60 L %.3f R %.3f mono %.3f s, mono against one ear 0.05..1.35 s after the hit: min %.2f max %.2f dB'%(v,*out,*T,dev.min(),dev.max()))
if what=='clicks':
    x=np.zeros(48000*8)
    for k in range(6): put(x,48000+48000*k)
    for c,n,k,vals in FAM:
        R=par([((x,CART(c)),o) for o in ({},*[M(**{k:v}) for v in vals])]); print(' ',n)
        for nm,(y,_) in zip(('as is',)+vals,R):
            m=y.mean(1); pk=[abs(z).max() for z in (y[:,0],y[:,1],m)]; att=[dB((z.reshape(-1,48)**2).mean(1).max()) for z in (y[:,0],y[:,1],m)]; print('    %-6s peak L/R/M %.4f %.4f %.4f   loudest 1 ms %s dB   energy %.2f dB'%(nm,*pk,' '.join('%.2f'%a for a in att),dB((y*y).mean())))
