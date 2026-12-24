"""T01 timing: arrival split per rate, tempo and block, six repeats, leakage, unchanged return, Mix sweep, fold nulls.
usage: t01_timing.py"""
from nnv import *
from scipy.signal import resample_poly
def clicks(F,sec,at,ch='M'):
    x=np.zeros((int(F*sec),2)); 
    for k,i in enumerate('LR'):
        if ch in ('M',i): put(x[:,k],int(at*F))
    return x
def arrival(y,F,t,gate):
    """signed template lag (parabolic, 32x) in ms from t, per ear; and the highest sample"""
    c=int(round(t*F)); g=int(gate*F); s=click(); out=[]
    for e in (0,1):
        z=y[c-g-64:c+g+65,e]; r=np.correlate(z,s,'valid'); r=resample_poly(r,32,1); i=np.argmax(abs(r)); out.append((i/32-g)/F*1000)
    return np.array(out)
print('== first echo, 8 ms and 4 ms split, wet, Feedback 0: R minus L in ms (gate +-.05), block 128')
worst=0
for F in (44100,48000,96000,192000):
    jobs=[];tag=[]
    for bpm in (60,90,120,140,150,200):
        for sp in (8,4): jobs.append(((clicks(F,2.6,1.0),EBW),dict(rate=F,bpm=bpm,splitMs=sp))); tag.append((bpm,sp))
    row=[]
    for (bpm,sp),(y,r) in zip(tag,par(jobs)):
        T=30/bpm; a=arrival(y,F,1+T,min(T/4+.004,.2)); d=a[1]-a[0]; worst=max(worst,abs(d-sp)); row.append('%.3f'%d)
    print('  %6d '%F,' '.join(row))
print('  worst error %.4f ms'%worst)
print('== 140 BPM 1/32 slap (53.571 ms)')
for sp in (8,4,0):
    y,r=run(clicks(48000,2,1.0),{**EBW,'div':4,'divR':4},bpm=140,splitMs=sp); a=arrival(y,48000,1.0,.07)
    print('  split %g: L %.3f R %.3f ms, telemetry %.3f'%(sp,a[0],a[1],r.splitMs))
print('== Feedback 47, one click, split 8: L and R arrival against k x 250 ms, and the centred return')
x=clicks(48000,4,1.0); P={**EBW,'fb':47}
(y,_,b8),(y0,_,b0)=run(x,P,want='ret',splitMs=8),run(x,P,want='ret',splitMs=0)
print('  k   L      R      R-L    dB'); e0=None
for k in range(1,9):
    a=arrival(y,48000,1+.25*k,.0625); c=int((1+.25*k)*48000); e=dB((y[c-3000:c+3000]**2).sum()/2); e0=e if e0 is None else e0; print('  %d %6.3f %6.3f %6.3f %7.2f'%(k,a[0],a[1],a[1]-a[0],e-e0))
print('  centred echo identical with and without the split:',bool((b8==b0).all()),' output at split 0 equals 0.3.0:',bool((y0==run(x,P,sound=2)[0]).all()))
print('== leakage, one side only, split 8, wet: other side re active side (gate -100 dB)')
for ch in 'LR':
    y,_=run(clicks(48000,2,1.0,ch),P,splitMs=8); i='LR'.index(ch); q=(y[:,1-i]**2).sum(); print('  %s only: %s dB'%(ch,'-inf' if q==0 else '%.1f'%dB(q/(y[:,i]**2).sum())))
print('== blocks: output with split 8, law, trim against block 128')
rng=np.random.default_rng(3); v=rng.standard_normal(48000*2)*.05; o=dict(splitMs=8,trimDb=-2.85,calibrated=1); ref=run(v,{**P,'mix':50},**o)[0]
print('  ',{n:float(abs(run(v,{**P,'mix':50},block=n,**o)[0]-ref).max()) for n in (1,16,64,127,512,2048)})
print('== Mix sweep: worst error of dry and wet stems against cos and trim sin')
x=clicks(48000,2,1.0); wet=run(x,EBW)[0]; w=0
for m in range(0,101,5):
    y,_=run(x,{**EBD,'mix':m},trimDb=-2.85,calibrated=1); d=0. if m==100 else np.cos(np.pi*m/200); g=10**(-2.85/20)*(1. if m==100 else np.sin(np.pi*m/200)); w=max(w,abs(y-d*np.float32(x)-g*wet).max())
print('   %.2e'%w)
print('== mono fold of the wet pair, split 8, tone level re one ear (nulls 62.5, 187.5, 312.5 Hz) and with dry at Mix 50')
tn=[62.5,125,187.5,250,312.5,1000]; J=[((sine(f,3),EBW),dict(splitMs=8)) for f in tn]+[((sine(f,3),EBD),dict(splitMs=8,trimDb=-2.85,calibrated=1)) for f in tn]
R=[dB((y[48000:96000].mean(1)**2).mean()/(y[48000:96000]**2).mean()) for y,_ in par(J)]
for i,f in enumerate(tn): print('  %7.1f Hz  wet %7.2f   with dry %6.2f   cos law %7.2f'%(f,R[i],R[i+6],20*np.log10(abs(np.cos(np.pi*f*.008))+1e-9)))
