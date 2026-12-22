import numpy as np, subprocess, os, tempfile, json
from concurrent.futures import ThreadPoolExecutor
F=48000
def load(n): return np.fromfile(n+'.f32','<f4').reshape(-1,2).astype(float)
def rend(mode,sig,*args,bpm=140,**kw):
    fd,o=tempfile.mkstemp(dir='.',suffix='.o'); os.close(fd)
    r=subprocess.run(['./rend',mode,str(F),str(bpm),sig+'.f32',o,*args,*[f'{k}={v}' for k,v in kw.items()]],capture_output=True,text=True)
    assert r.returncode==0,r.stderr
    y=np.fromfile(o,'<f4').reshape(-1,2).astype(float); os.unlink(o); y=y.view(type('A',(np.ndarray,),{})); y.info=json.loads(r.stderr); return y
db=lambda x:20*np.log10(np.maximum(x,1e-12))
_e=np.array([80,160,250,350,480,630,800,1000,1300,1600,2000,2600,3300,4200,5400,7000,9000,12000])
def bands(x,n=1024,h=480):
    x=x if x.ndim==1 else x.mean(1); w=np.hanning(n); k=(len(x)-n)//h; S=np.abs(np.fft.rfft(np.lib.stride_tricks.sliding_window_view(x,n)[::h][:k]*w,axis=1))**2
    f=np.fft.rfftfreq(n,1/F); return np.stack([S[:,(f>=a)&(f<b)].sum(1) for a,b in zip(_e[:-1],_e[1:])],1)/n/n*8
def lsd(y,b):
    """level-matched band/time difference in dB over the frames where either is active: what is left once loudness is equal"""
    P,Q=bands(y),bands(b); t=np.maximum(P.sum(1),Q.sum(1)); m=t>t.max()*1e-4; g=Q[m].sum()/P[m].sum(); fl=t.max()*1e-6
    d=10*np.log10((P[m]*g+fl)/(Q[m]+fl)); return np.sqrt((d**2).mean())
def rms_active(y,ref):
    """RMS over the 10 ms frames in which the reference is within 30 dB of its loudest"""
    h=480; k=len(ref)//h; r=(ref[:k*h].reshape(k,-1)**2).mean(1); m=r>r.max()*1e-3; e=(y[:k*h].reshape(k,-1)**2).mean(1); return 10*np.log10(e[m].mean())
def pmap(fs): 
    with ThreadPoolExecutor(3) as p: return list(p.map(lambda f:f(),fs))
