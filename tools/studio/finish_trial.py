"""Stage E, harness only: the causal predictive finish of Pack section 6 on the final law at 16x. Control = peak hold of the
record output before decimation, 10 ms release, smoothstep, causal 64q+1 kernel whose centre is the decimator's. usage: finish_trial.py PACK"""
import sys,numpy as np
from concurrent.futures import ProcessPoolExecutor
from nnv import db,pack_table
import law_fit as LF
from scipy.signal import lfilter
V=np.array([.11914,.21081,.36114,.09559,.001,.00062,.52978,2527.75,1.3]); F=48000; q=16; N=16384
def os16(x,g=1):
    X=np.fft.rfft(x,N); n=N*q; Y=np.zeros(n//2+1,complex); f=np.fft.rfftfreq(n,1/(F*q)); m=np.arange(-512,513); h=np.sinc(.94*m/q)*np.kaiser(1025,9); H=np.abs(np.fft.rfft(h/h.sum(),n)); k=np.arange(n//2+1)
    r=k%N; full=np.where(r<=N//2,X[np.minimum(r,N//2)],np.conj(X[np.minimum(N-r,N//2)]))   # spectrum of the zero-stuffed signal
    P=LF.P(f,V[6],V[7],F*q); z=np.fft.irfft(full*H*P*q,n); o=np.fft.irfft(np.fft.rfft(LF.S(g*z,V)/g)/P,n); return o,np.fft.irfft(np.fft.rfft(o)*H,n)[::q]
f1=np.fft.rfftfreq(N,1/F); j=1j*np.tan(np.pi*f1/F); K=lambda c:np.tan(np.pi*c/F); lp=lambda c:K(c)/(K(c)+j)
def finish(o,y,d,lo,hi,kern,g=1,hp=5500,top=13500):
    Y=np.fft.rfft(y); b=np.fft.irfft(Y*lp(15200)*(1-lp(25)),N); z=np.fft.irfft(Y*lp(15200)*(1-lp(25))*(1-lp(hp))*lp(top),N)
    c=np.exp(-1/(.010*F*q)); s=np.abs(g*np.r_[o,o]); e=np.log(np.maximum(s,1e-9))-np.log(c)*np.arange(2*N*q); e=np.exp(np.maximum.accumulate(e)+np.log(c)*np.arange(2*N*q))   # exact peak hold with exponential release, second period
    t=np.clip((e-lo)/(hi-lo),0,1); m=t*t*(3-2*t); L=len(kern)//2; M=np.fft.irfft(np.fft.rfft(m[N*q:])*np.abs(np.fft.rfft(kern,N*q)),N*q)[::q]; return b-d*M*z,b
hann=np.hanning(64*q+3)[1:-1]; hann/=hann.sum(); box=np.ones(32*q+1); tri=np.convolve(box,box); tri/=tri.sum(); KERN={'hann':hann,'two boxes':tri}
def spur(a):
    k,l,d,kn,scale=a; x=10**(l/20)*np.sin(2*np.pi*k*np.arange(N)/N); o,y=os16(x); w,b=finish(o,y,d,TH[0]*scale,TH[1]*scale,KERN[kn]); r=[]
    for u in (w,b): P=np.abs(np.fft.rfft(u)); P/=P[k]; h3=db(P[3*k]) if 3*k<N//2 else np.nan; P[::k]=0; r+=[db(P[1:-1].max()),h3]
    return r+[db(np.abs(np.fft.rfft(w))[k]/np.abs(np.fft.rfft(b))[k])]
def imp(l):
    x=np.zeros(N); x[N//2]=10**(l/20); return os16(x)
R=[]
for l in (-18,-6): o,y=imp(l); b=np.fft.irfft(np.fft.rfft(y)*lp(15200)*(1-lp(25)),N); R.append(abs(b).max()/abs(o).max()); print('impulse %d: pre-decimation peak %.4f, post-playback %.4f'%(l,abs(o).max(),abs(b).max()))
TH=[.1/np.median(R),.3/np.median(R)]; print('thresholds',np.round(TH,3))
if __name__=='__main__':
    E={int(l):np.array([float(r[3]) for r in pack_table(sys.argv[1],'B05') if r[0]=='E' and r[1]==l][:8]) for l in ('-30','-18','-6')}; fr=np.array([100,200,500,1000,2000,5000,10000,16000]); g=np.geomspace(100,10000,200)
    kb=[341,682,1024,1707,2389,3073,3499,3755,4097]; lv=[-18,-15,-12,-9,-6]
    sh=lambda f:20*np.log10(abs(1-(1-10**(-.9/20))*(1j*f/2400)/(1+1j*f/2400)))
    with ProcessPoolExecutor(4) as ex:
        for kn in KERN:
            for sc in (.8,1,1.25):
                for d in (.45,.7,.9):
                    if sc!=1 and d!=.7: continue
                    J=[(k,l,d,kn,sc) for k in kb for l in lv]; r=np.array(list(ex.map(spur,J))); i=np.nanargmax(r[:,0]); tone=[]
                    for l in E: 
                        o,y=imp(l); w,b=finish(o,y,d,TH[0]*sc,TH[1]*sc,KERN[kn]); H=db(np.fft.rfft(w))+sh(f1); H-=H[(f1>=200)&(f1<=2000)].mean(); e=np.interp(np.log(g),np.log(fr),E[l]); e-=e[(g>=200)&(g<=2000)].mean(); tone.append(np.sqrt(((np.interp(g,f1,H)-e)**2).mean()))
                    hf=[a for a,b in zip(r,J) if b[0] in (1707,2389,3755) and b[1]==-12]
                    print('%-9s x%.2f d=%.2f worst spur %.1f dBc at %.0f Hz %d dBFS (without finish %.1f) | tone rms -30/-18/-6: %s | steady -12 dBFS gain at 5/7/11k: %s | H3 change of 3k tone at -6: %+.1f dB'%(kn,sc,d,r[i,0],J[i][0]*F/N,J[i][1],r[i,2],np.round(tone,2),np.round([a[4] for a in hf],2),[a[1]-a[3] for a,b in zip(r,J) if b[0]==1024 and b[1]==-6][0]))
