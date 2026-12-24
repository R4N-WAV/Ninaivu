"""Stage A: does the v0.2.0 engine reproduce the archived N measurements? usage: baseline.py PACK"""
import sys,numpy as np
from concurrent.futures import ThreadPoolExecutor
from nnv import *
pack=sys.argv[1]
rows=[r for r in pack_table(pack,'B01') if r[0]=='N']
def one(r):
    _,s,f,l=map(float,['0']+r[1:4]); f0=k_of(f); y,_=render(sine(f0,l,3.6),sat=s); q=lines(y[:,0],[f0*h for h in (1,3,5,7)])
    return [q[0]-l,*(q[1:]-q[0])]
for name,snd in (('Updated',1),('Legacy',0)):
    def go(r):
        f0=k_of(float(r[2])); l=float(r[3]); y,_=render(sine(f0,l,3.6),sound=snd,sat=float(r[1])); q=lines(y[:,0],[f0*h for h in (1,3,5,7)]); return [q[0]-l,*(q[1:]-q[0])]
    with ThreadPoolExecutor(4) as p: m=np.array(list(p.map(go,rows)))
    ref=np.array([[float(x) for x in r[4:8]] for r in rows]); d=m-ref; ok=ref>-110; ok[:,0]=True
    print(name,'B01 N rows',len(rows),' max|dH1| %.3f dB'%np.nanmax(abs(d[:,0])),' median|dH3,5,7| above -110 dBc:',*[ '%.2f'%np.nanmedian(abs(d[:,i][ok[:,i]])) for i in (1,2,3)],' max',*['%.2f'%np.nanmax(abs(d[:,i][ok[:,i]])) for i in (1,2,3)])
    if snd==1:
        for lab,want in (('P-F02 H3@-18','N 50 999 -18'),('H3@-6','N 50 999 -6')):
            i=[' '.join(r[:4]) for r in rows].index(want); print(lab,'measured',m[i].round(2),'archive',ref[i])
if __name__=='__main__':
    for lv in (-24,-6):
        e=decay(lv,50,raw=None,fb=60.5); ref=[r for r in pack_table(pack,'B03') if r[0]=='N' and r[2]=='50' and int(r[3])==lv]
        for t in (2,4,8): r=ref[t-1]; print('P-F10',lv,'R%d'%t,'measured',e[t-1][[0,1,3,6]].round(2),'archive',r[6],*r[8:11])
    y,_=render(sine(k_of(5000),-6,3.6),sat=50); y=y[-131072:,0]; w=bh4(131072); P=db(np.fft.rfft(y*w)); f=np.fft.rfftfreq(131072,1/48000)
    m=np.ones(len(f),bool); m[f<60]=False
    for h in range(1,5): m&=abs(f-h*k_of(5000))>30
    print('P-F08 5 kHz -6 dBFS noon worst inharmonic (>30 Hz from harmonics) %.1f dBc at %.1f Hz (archive -110.7)'%(P[m].max()-P.max(),f[m][P[m].argmax()]))
