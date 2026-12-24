"""Engine access, the archive's probes and estimators for the v0.4.0 measurements. NNV_LIB selects the shared library."""
import ctypes as C, numpy as np, os
from concurrent.futures import ThreadPoolExecutor
nan=float('nan')
F_=[('sound',C.c_int),('block',C.c_int),('rate',C.c_double),('bpm',C.c_double),('drift',C.c_double)]+[(k,C.c_int) for k in ('bypassSplit','bypassLaw','bypassAlign','bypassMove')]+[('splitMs',C.c_double),('trimDb',C.c_double),('calibrated',C.c_int),('movement',C.c_int),('alignMode',C.c_int),('alignRef',C.c_int),('alignPitched',C.c_int),('alignLevel',C.c_int)]+[(k,C.c_double) for k in ('rippleQ','resCents','foldQ','grainPan','grainRight','apartMs')]+[('grainPaired',C.c_int),('probe',C.c_int)]
class Opts(C.Structure): _fields_=F_
class Report(C.Structure): _fields_=[('maxTape',C.c_double),('splitMs',C.c_double)]+[(k,C.c_longlong) for k in ('quarantine','wetKnee','fbKnee','tailTerm','tried','taken')]
D=dict(sound=3,block=128,rate=48000.,bpm=120.,drift=1.,bypassSplit=0,bypassLaw=0,bypassAlign=0,bypassMove=0,splitMs=0.,trimDb=0.,calibrated=0,movement=0,alignMode=-1,alignRef=-1,alignPitched=-1,alignLevel=-1,rippleQ=nan,resCents=nan,foldQ=nan,grainPan=nan,grainRight=nan,apartMs=nan,grainPaired=1,probe=0)
ID=dict(bypass=1,mode=10,source=11,time=12,timeR=13,div=14,divR=15,nudge=16,fb=17,sat=18,lc=19,hc=20,width=21,duck=22,mix=23,proc=30,cart=31,amt=32,route=33,radius=100,density=101,damping=102,tune=110,decay=111,material=112,depth=120,scale=121,sym=122,size=130,scatter=131,gpitch=132,shift=140,fine=141,formant=142)
L=C.CDLL(os.environ['NNV_LIB']); L.nnv_norm.restype=C.c_double; L.nnv_norm.argtypes=[C.c_uint32,C.c_double]
norm=lambda k,v:L.nnv_norm(ID[k],float(v))
# the campaign's states: everything not named is the registry default
EBD=dict(div=10,divR=10,sat=0,lc=20,hc=20000,mix=50); EBW={**EBD,'mix':100}
CART=lambda c,amt=100,**k:{**EBW,'proc':1,'cart':c,'amt':amt,**k}
def run(x,p,points=(),want=None,**o):
    """x (n,) or (n,2); p physical parameters; o engine options. points: (sample, name, physical). want: 'probe' or 'ret'"""
    x=np.asarray(x,'<f4'); x=np.stack([x,x],1) if x.ndim==1 else x; n=len(x)
    l,r=(np.ascontiguousarray(x[:,i]) for i in (0,1)); a=np.zeros(n,'f4'); b=np.zeros(n,'f4')
    q={**D,**o,'probe':int(want=='probe')}; op=Opts(**q)
    ids=np.array([ID[k] for k in p],'u4'); v=np.array([norm(k,z) for k,z in p.items()],'f8')
    pt=sorted(points); po=np.array([z[0] for z in pt],'i4'); pid=np.array([ID[z[1]] for z in pt],'u4'); pv=np.array([norm(z[1],z[2]) for z in pt],'f8')
    P=lambda z:None if z is None else z.ctypes.data_as(C.c_void_p); rep=Report()
    w=np.zeros((n,7)) if want=='probe' else None; ret=np.zeros((n,2),'f4') if want=='ret' else None
    assert L.nnv_run(C.byref(op),P(ids),P(v),len(ids),P(l),P(r),P(a),P(b),n,P(po),P(pid),P(pv),len(pt),P(w),P(ret),C.byref(rep))==0
    y=np.stack([a,b],1).astype(float); return (y,rep) if want is None else (y,rep,w if want=='probe' else ret)
def par(jobs):
    """[(args, kwargs)] over four cores, in order (the C call releases the GIL)"""
    with ThreadPoolExecutor(4) as e: return [f.result() for f in [e.submit(run,*a,**k) for a,k in jobs]]
# ---- probes (reference p.4). Time zero of a file is 12 s of host pre-roll before the probe's own 2 s of silence.
PRE=12
def pad(x,F=48000,pre=PRE,tail=2): z=np.zeros((int((pre+2)*F),)+x.shape[1:]); return np.concatenate([z,x,np.zeros((int(tail*F),)+x.shape[1:])])
def pink_core(F=48000,both=False):
    g=np.random.default_rng(1); out=[]
    for _ in range(2 if both else 1):
        n=20*F; s=np.fft.rfft(g.standard_normal(n)); f=np.fft.rfftfreq(n,1/F); h=np.zeros(len(f)); k=(f>=20)&(f<=21000); h[k]=1/np.sqrt(f[k]); y=np.fft.irfft(s*h,n); out.append(y*10**(-24/20)/np.sqrt((y*y).mean()))
    return np.stack(out,1) if both else out[0]
def click(): n=np.arange(-64,65); return .25*np.sinc(.9*n)*np.blackman(129)
def one(F=48000,sec=10): x=np.zeros(int(F*sec)); x[:65]=click()[64:]; return x   # centre handled by put()
def put(x,at,s=None): s=click() if s is None else s; h=len(s)//2; x[at-h:at-h+len(s)]+=s
def sine(f,sec=20,peak=-18,F=48000):
    t=np.arange(int(sec*F)); y=10**(peak/20)*np.sin(2*np.pi*f*t/F); k=int(.02*F); y[:k]*=np.linspace(0,1,k); y[-k:]*=np.linspace(1,0,k); return y
dB=lambda v:10*np.log10(np.maximum(v,1e-30))
def stereo(y,F=48000,a=16,b=32):
    y=y[int(a*F):int(b*F)]; M=y.mean(1); S=(y[:,0]-y[:,1])/2; P=(y*y).mean(); k=int(.05*F); z=dB((y[:len(y)//k*k].reshape(-1,k,2)**2).mean(1)); im=z[:,0]-z[:,1]
    return dict(rms=dB(P),B=dB((S*S).mean()/(M*M).mean()) if (S*S).mean()>0 else -np.inf,F=dB((M*M).mean()/P),bias=dB((y[:,0]**2).mean()/(y[:,1]**2).mean()),sd=im.std(),p95=np.percentile(abs(im),95))
def p05(y,F=48000,a=16,b=23,ms=20):
    """L, R, mono: fifth percentile minus median of the frame levels"""
    k=int(ms*F/1000); out=[]
    for z in (y[:,0],y[:,1],y.mean(1)): e=dB((z[int(a*F):int(b*F)][:int((b-a)*F)//k*k].reshape(-1,k)**2).mean(1)); out.append(np.percentile(e,5)-np.median(e))
    return np.array(out)
