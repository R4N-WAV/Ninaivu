"""Stage F: tone and gain of the repeats. usage: loop_fit.py PACK [fit]"""
import sys,numpy as np
from scipy.optimize import least_squares
from nnv import *
pack=sys.argv[1]; F=48000
f=np.fft.rfftfreq(16384,1/F); j=1j*np.tan(np.pi*f/F); k=lambda c:np.tan(np.pi*min(c,.43*F)/F)
def C(x):
    g,lp,c,Q,d=x; A=10**(d/40); s=j/k(c); return g*abs((k(lp)/(k(lp)+j))/(k(15200)/(k(15200)+j))*(s*s+s*A/Q+1)/(s*s+s/(Q*A)+1))
def spectra(level,sat,taps,**kw):
    x=np.zeros(int(F*(.1*taps+.25))); x[0]=10**(level/20); y,_=render(x,sat=sat,**kw); out=[]
    for t in range(1,taps+1):
        c=int(t*100.4*48); g=y[c-240:c-240+3840,0]; i=np.arange(3840); g=g*np.clip(np.minimum(i,3839-i)/48,0,1); out.append(np.abs(np.fft.rfft(g,16384))**2)
    return np.array(out)
def summary(P):
    e=np.array([[p.sum()]+[p[(f>=a)&(f<b)].sum() for a,b in B] for p in P]); e=10*np.log10(e+1e-30); e-=e[0]; e[:,1:]-=e[:,:1]; return e
T={2:[-5.99,1.78,1.71,1.13,.21,-.15,-.27],4:[-19.07,4.99,4.83,3.15,.35,-.72,-1.04],8:[-43.73,9.91,9.57,5.92,-.77,-3.35,-4.09]}
SC={2:[.25,1,1,1,1,1,1],4:[.5,1.5,1.5,1.5,1,1,1],8:[1,3,3,3,2,2,2]}
if __name__=='__main__':
    if 'fit' in sys.argv:
        P=spectra(-24,50,8,sound=2,fb=60.5,studio=dict(loop=0)); print('loop off R2/R4/R8',summary(P)[[1,3,7]].round(2).tolist())
        def pred(x): return summary(np.array([P[t]*C(x)**(2*t) for t in range(8)]))
        r=min((least_squares(lambda x:np.concatenate([(pred(x)[t-1]-T[t])/SC[t] for t in T]),x0,bounds=([.6,15200,800,.15,-4],[1.3,20500,9000,2,0]),x_scale=[.1,3000,2000,.2,1]) for x0 in ([.98,18000,6000,.4,-1],[1,19500,4000,.6,-1.5],[.95,16500,7500,.25,-2])),key=lambda r:r.cost)
        print('fit gain, lp, bell Hz, Q, dB:',r.x.round(5),'cost',round(r.cost,3)); print('predicted',pred(r.x)[[1,3,7]].round(2).tolist())
        for q in (.15,.2,.25,.35,.5):
            z=least_squares(lambda x:np.concatenate([(pred([x[0],x[1],x[2],q,x[3]])[t-1]-T[t])/SC[t] for t in T]),[.98,18000,6000,-1],bounds=([.6,15200,800,-4],[1.3,20500,9000,0]),x_scale=[.1,3000,2000,1]); print('  Q fixed',q,'->',z.x.round(4),'cost',round(z.cost,3))
    else:
        for name,kw in (('Updated',dict(sound=1)),('Studio',dict(sound=2)),('Studio, loop correction off',dict(sound=2,studio=dict(loop=0)))):
            print('==',name)
            for ch in 'LR':
                for sat in (0,50,100):
                    for lv in (-24,-6):
                        E=np.array([[float(r[i]) for i in (6,8,9,10)] for r in pack_table(pack,'B03') if r[0]=='E' and r[1]==ch and int(r[2])==sat and int(r[3])==lv]); m=summary(spectra(lv,sat,14,fb=60.5,**kw))[:,[0,1,3,6]]; d=m-E
                        print(ch,'sat%3d %3d dBFS  level err R2 %+.2f R4 %+.2f R8 %+.2f R14 %+.2f | R4 bass/mid/air err %s'%(sat,lv,d[1,0],d[3,0],d[7,0],d[13,0],d[3,1:].round(2)))
