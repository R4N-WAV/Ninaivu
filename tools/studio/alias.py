"""T05: strongest line outside the harmonics, drift frozen. rows: dBc and its frequency."""
import sys,numpy as np
from concurrent.futures import ThreadPoolExecutor
from nnv import *
N=16384
def worst(f0,level,F,**k):
    y,_=render(sine(f0,level,(4*N+.6*F)/F,F),rate=F,drift=0,time=100,**k); y=y[-4*N:,0]; w=bh4(4*N); P=db(np.fft.rfft(y*w)); f=np.fft.rfftfreq(4*N,1/F); m=(f>20)&(f<min(F/2,24000)-20)
    for h in range(1,int(F/2/f0)+2): m&=abs(f-h*f0)>8*F/(4*N)
    i=np.where(m)[0][P[m].argmax()]; return P[i]-P.max(),f[i]
if __name__=='__main__':
    jobs=[]
    for F in (44100,48000,96000,192000):
        for kb in (1707,2389,2795,3073,3171,3499,3755,4097): 
            for sat in (50,100): jobs.append((F,kb*48000/N,sat))
    V=dict(updated=dict(sound=1),x4=dict(sound=2,studio=dict(factor=4)),x8=dict(sound=2,studio=dict(factor=8)),x16=dict(sound=2,studio=dict(factor=16)),auto=dict(sound=2))
    with ThreadPoolExecutor(4) as p: r={n:list(p.map(lambda j:worst(j[1],-6,j[0],sat=j[2],**k),jobs)) for n,k in V.items() }
    for F in (44100,48000,96000,192000):
        for sat in (50,100):
            ix=[i for i,j in enumerate(jobs) if j[0]==F and j[2]==sat]; print(F,'sat',sat,' '.join('%s %.1f'%(n,max(r[n][i][0] for i in ix)) for n in V), '| auto per bin',*['%.0f:%.0f'%(jobs[i][1],r['auto'][i][0]) for i in ix])
