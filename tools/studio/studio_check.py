"""T02, T05 on the real engine: Studio against the archived E rows, folded lines per factor and rate. usage: studio_check.py PACK [noalias]"""
import sys,numpy as np
from concurrent.futures import ThreadPoolExecutor
from nnv import *
import law_fit as LF
R=LF.rows(sys.argv[1]); R=R[R[:,1]<=7000]
def run(r,**k):
    f=k_of(r[1]); y,_=render(sine(f,r[2],3.3),sound=2,sat=r[0],**k); q=lines(y[:,0],[f*h for h in (1,3,5,7)]); return np.r_[q[0]-r[2],q[1:]-q[0]]
def sweep(**k):
    with ThreadPoolExecutor(4) as p:
        quiet=dict(zip(sorted(set(R[:,1])),p.map(lambda f:run([50,f,-36],**k)[0],sorted(set(R[:,1]))))); m=np.array(list(p.map(lambda r:run(r,**k),R)))
    m[:,0]-=[quiet[f] for f in R[:,1]]; return m
def stats(n,R,m):
    d=m-R[:,4:]; o=np.where(np.maximum(m[:,1:],R[:,5:])>-90,d[:,1:],np.nan); print('%-22s n=%3d H1 rms %.2f max %.2f | odd median %.2f p95 %.2f max %.1f (%d lines, %d excluded)'%(n,len(R),np.sqrt(np.nanmean(d[:,0]**2)),np.nanmax(abs(d[:,0])),np.nanmedian(abs(o)),np.nanpercentile(abs(o),95),np.nanmax(abs(o)),np.isfinite(o).sum(),(~np.isfinite(o)).sum()))
if __name__=='__main__':
    m=sweep(); v=np.array([.11914,.21081,.36114,.09559,.001,.00062,.52978,2527.75,1.3]); s=LF.model(R[:,1],R[:,3],v)
    big=(m[:,1:]>-90)&(R[:,1:2]*np.array([3,5,7])<16000); print('engine vs steady-sine model, lines above -90 dBc below 16 kHz: max %.2f dB, H1 max %.3f dB'%(np.nanmax(abs((m-s)[:,1:][big])),np.nanmax(abs((m-s)[:,0]))))
    trn=[60,100,999,3000,5000]
    for n,k in (('noon, all',R[:,0]==50),('noon, held-out freqs',(R[:,0]==50)&~np.isin(R[:,1],trn)),('sat 0/25',R[:,0]<50),('sat 75/100',R[:,0]>50),('all E rows',R[:,0]>=0)): stats(n,R[k],m[k])
    i=np.zeros(9600); i[100]=.01; y,_=render(i,sound=2,drift=0,time=100,record=3); print('impulse: peak at',np.argmax(abs(y[:,0])),'(expected',100+4800,') gain %.5f'%(y[:,0].sum()/.01))
