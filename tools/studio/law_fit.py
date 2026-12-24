"""Steady-sine fit of the Studio record law to the archived EchoBoy rows (Pack B01). usage: law_fit.py PACK
Effective level = input + 24 (s - .5) dB. Trains on 60, 100, 999, 3000 and 5000 Hz at noon; 200, 500, 2000, 7000 Hz and the
Saturation 75/100 rows are held out. The archive has been seen before, so this is not a blind holdout."""
import sys,numpy as np
from scipy.optimize import least_squares
from nnv import pack_table
A256=np.arange(512)*np.pi/1024+np.pi/2048; H=np.array([1,3,5,7]); SN=np.sin(A256[:,None]*H)*2/512
def P(f,h,b,R=768000): p=np.exp(-2*np.pi*b/R); return 1+h*(1-(1-p)/(1-p*np.exp(-2j*np.pi*f/R)))
def play(f,F=48000):
    j=1j*np.tan(np.pi*np.minimum(f,F*.4999)/F); k=lambda c:np.tan(np.pi*c/F); return abs(k(15200)/(k(15200)+j)*j/(k(25)+j))
def K(d,w): return np.where(d>=w,d*d+w*w/3,np.clip(d+w,0,2*w)**3/(6*w))
def S(x,v):
    t,c,t2,c2,w,a,h,b,J=v; r=np.abs(x); V=lambda r:r-a*r*r-c*K(r-t,w)-c2*K(r-t2,w); m=1-2*a*J-2*c*(J-t)-2*c2*max(J-t2,0); B=.5
    return np.sign(x)*np.where(r<=J,V(np.minimum(r,J)),V(J)+m*B*np.tanh(np.maximum(r-J,0)/B))
def model(f,lev,v,playback=True):
    """rows of H1 gain dB, H3, H5, H7 dBc"""
    f=np.atleast_1d(f).astype(float); A=10**(np.atleast_1d(lev)/20); h,b=v[6:8]
    y=S((A*abs(P(f,h,b)))[:,None]*np.sin(A256),v)@SN/abs(P(f[:,None]*H,h,b))
    if playback: y=y*play(f[:,None]*H)
    y[f[:,None]*H>=24000]=np.nan; q=20*np.log10(abs(y)+1e-18); g=q[:,0]-20*np.log10(A)
    if playback: g=g-20*np.log10(play(f))
    return np.c_[g,q[:,1:]-q[:,:1]]
PACK=np.array([.12208,.21061,1.2,0,.001,.00062,.49728,2251.42,1.2])
QUIET={0:-3.522,25:-3.422,50:-3.222,75:-2.122,100:2.278}
def rows(path):
    out=[]
    r=[[float(x) for x in q[1:8]] for q in pack_table(path,'B01') if q[0]=='E']; q0={}
    for s,f,l,*z in r: q0[f]=min(q0.get(f,(99,0)),(l+24*(s/100-.5),z[0])) if s==50 else q0.get(f,(99,0))
    for s,f,l,g,h3,h5,h7 in r:
        base=q0[f][1]+(QUIET[s]-QUIET[50]) if f in q0 and q0[f][0]<0 else np.nan
        if f<=7000: out.append([s,f,l,l+24*(s/100-.5),g-base,h3,h5,h7])
    return np.array(out)
def err(R,v):
    m=model(R[:,1],R[:,3],v); d=m-R[:,4:]; d[:,1:]=np.where(np.maximum(m[:,1:],R[:,5:])>-90,d[:,1:],np.nan); return d
def show(name,R,v):
    d=err(R,v); o=d[:,1:]; print('%-26s n=%3d H1 rms %.2f | odd median %.1f p95 %.1f | H3 med %.1f max %.1f, H5 med %.1f max %.1f, H7 med %.1f max %.1f'%(name,len(R),np.sqrt(np.nanmean(d[:,0]**2)),np.nanmedian(abs(o)),np.nanpercentile(abs(o),95),*[g(abs(o[:,i])) for i in range(3) for g in (np.nanmedian,np.nanmax)]))
if __name__=='__main__':
    R=rows(sys.argv[1]); noon=R[:,0]==50; low=R[:,0]<50; tr=noon&np.isin(R[:,1],[60,100,999,3000,5000]); te=noon&~tr; hot=R[:,0]>50
    sc=np.array([.25,2,4,5]); lo=[.08,.05,.15,-.25,.2,300,.9]; hi=[.2,.4,1.0,.35,1.6,8000,3.0]
    def full(x,two): t,c,t2,c2,h,b,J=x; return np.array([t,c,t2,c2 if two else 0,.001,.00062,h,b,J])
    def fun(x,two,D):
        v=full(x,two); m=1-2*v[5]*v[8]-2*v[1]*(v[8]-v[0])-2*v[3]*max(v[8]-v[2],0); return np.r_[np.nan_to_num(err(D,v)/sc).clip(-6,6).ravel(),40*min(m-.05,0)]
    def fit(two,D):
        best=None; g=np.random.default_rng(3)
        for i in range(14):
            x0=np.array([.12,.2,.4,.05,.5,2200,1.3])*np.exp(g.normal(size=7)*.35*(i>0)); x0=np.clip(x0,np.array(lo)*1.001+1e-6*np.sign(1),np.array(hi)*.999)
            r=least_squares(fun,x0,args=(two,D),bounds=(lo,hi),x_scale=[.1,.2,.4,.1,.5,2000,1],loss='soft_l1',max_nfev=60)
            if best is None or r.cost<best.cost: best=r
        return full(best.x,two)
    cands={'pack section 4':PACK,'one knee, noon':fit(0,R[tr]),'two knees, noon':fit(1,R[tr]),'one knee, noon+hot999':fit(0,R[tr|(hot&(R[:,1]==999))]),'two knees, noon+hot999':fit(1,R[tr|(hot&(R[:,1]==999))])}
    for n,v in cands.items():
        print('==',n,np.array2string(v,precision=5,suppress_small=True))
        for l,k in (('train noon',tr),('held-out noon freqs',te),('sat 0/25',low),('sat 75/100',hot)): show('  '+l,R[k],v)
