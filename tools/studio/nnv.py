"""Engine access and spectral estimators for the v0.3.0 measurements. NNV_LIB selects the shared library."""
import ctypes as C, numpy as np, os
class Opts(C.Structure): _fields_=[('sound',C.c_int),('rate',C.c_double),('bpm',C.c_double),('block',C.c_int),('record',C.c_int),('drift',C.c_double),('protect',C.c_int),('studio',C.c_double*24)]
class Report(C.Structure): _fields_=[(n,C.c_double) for n in ('maxTape','minEnergy')]+[(n,C.c_longlong) for n in ('sanitize','fbKnee','wetKnee','quarantine','tailTerm','quietClears')]+[('pitchP',C.c_int),('bytes',C.c_longlong)]
ID=dict(bypass=1,mode=10,source=11,time=12,timeR=13,div=14,divR=15,nudge=16,fb=17,sat=18,lc=19,hc=20,width=21,duck=22,mix=23,proc=30,cart=31,amt=32,route=33)
SV=['t','c','t2','c2','w','a','h','b','join','top','gain','lp','bellHz','bellQ','bellDb','factor','loop','shelf']
_libs={}
def lib(path=None):
    path=path or os.environ['NNV_LIB']
    if path not in _libs:
        l=C.CDLL(path); l.nnv_norm.restype=C.c_double; l.nnv_norm.argtypes=[C.c_uint32,C.c_double]; _libs[path]=l
    return _libs[path]
WET=dict(source=0,time=100.4,fb=0,width=0,duck=0,mix=100,proc=0,lc=20,hc=20000)
def render(x,sound=1,rate=48000,block=512,bpm=120,record=0,drift=1,protect=1,studio=None,path=None,points=(),raw=None,**p):
    """x: mono or (n,2). p: physical parameter values over a wet-only 100.4 ms slap. raw: {id: normalized}. Returns (n,2) float64, report."""
    L=lib(path); q={**WET,**p}; n=len(x); x=np.asarray(x,'<f4'); x=np.stack([x,x],1) if x.ndim==1 else x
    l,r=(np.ascontiguousarray(x[:,i]) for i in (0,1)); a=np.zeros(n,'f4'); b=np.zeros(n,'f4')
    o=Opts(sound,rate,bpm,block,record,drift,protect,(C.c_double*24)(*[float('nan')]*24))
    for k,v in (studio or {}).items(): o.studio[SV.index(k)]=v
    v={ID[k]:L.nnv_norm(ID[k],float(y)) for k,y in q.items()}; v.update(raw or {})
    ids=np.array(list(v),'u4'); vals=np.array(list(v.values()),'f8')
    pt=sorted(points); po=np.array([z[0] for z in pt],'i4'); pid=np.array([z[1] for z in pt],'u4'); pv=np.array([z[2] for z in pt],'f8')
    P=lambda z:z.ctypes.data_as(C.c_void_p); rep=Report()
    assert L.nnv_render(C.byref(o),P(ids),P(vals),len(ids),P(l),P(r),P(a),P(b),n,P(po),P(pid),P(pv),len(pt),C.byref(rep))==0
    return np.stack([a,b],1).astype(float),rep
db=lambda x:20*np.log10(np.abs(x)+1e-30)
def sine(f,level,sec,F=48000,phase=0): return 10**(level/20)*np.sin(2*np.pi*f*np.arange(int(sec*F))/F+phase)
_w={}
def bh4(N):
    if N not in _w: t=2*np.pi*np.arange(N)/(N-1); _w[N]=.35875-.48829*np.cos(t)+.14128*np.cos(2*t)-.01168*np.cos(3*t)
    return _w[N]
def lines(y,freqs,F=48000,N=131072,window='bh',half=None):
    """dBFS peak of each line. Archived method: 4-term Blackman-Harris, +-14 bins, local background removed. 'hann': +-21."""
    y=y[-N:]; w=bh4(N) if window=='bh' else np.hanning(N); half=half or (14 if window=='bh' else 21)
    P=np.abs(np.fft.rfft(y*w))**2*4/(N*(w**2).sum()); out=[]
    for f in freqs:
        k=int(round(f*N/F))
        if k+4*half>=len(P): out.append(np.nan); continue
        s=P[k-half:k+half+1].sum()
        if window=='bh': s-=np.median(np.r_[P[max(k-4*half,1):k-half-2],P[k+half+3:k+4*half]])*(2*half+1)
        out.append(10*np.log10(max(s,1e-30)))
    return np.array(out)
def pack_table(path,tag):
    """rows of a section 14 series (B01..B09) from the data pack"""
    t=open(path).read().split('### '+tag)[1].split('```text\n')[1].split('```')[0].splitlines()
    return [r.replace('—','nan').split() for r in t[1:]]
def k_of(f): return round(f*16384/48000)*48000/16384 if f>=900 else f
B=[(60,150),(150,500),(500,2000),(2000,5000),(5000,10000),(10000,16000)]
def decay(level,sat,taps=14,F=48000,**k):
    x=np.zeros(int(F*(1.6+.1))); x[0]=10**(level/20); y,_=render(x,sat=sat,**k); y=y[:,0]; T=k.get('time',100.4)*F/1000; out=[]
    for j in range(1,taps+1):
        c=int(j*T); g=y[c-int(.005*F):][:int(.08*F)]; f=np.fft.rfftfreq(16384,1/F); i=np.arange(len(g))
        g=g*np.clip(np.minimum(i,len(g)-1-i)*1000/F,0,1); P=np.abs(np.fft.rfft(g,16384))**2
        out.append([P.sum()]+[P[(f>=a)&(f<b)].sum() for a,b in B])
    e=10*np.log10(np.array(out)+1e-30); e-=e[0]; e[:,1:]-=e[:,:1]; return e
