"""T16: blind listening set from the owner's dry vocals (48 kHz WAV, one phrase each). Nothing here scores or decides.
usage: audition.py OUT CLIP.wav [CLIP.wav ...] [--sat 50] [--fb 25] [--time 100.4] [--dry DB]
Writes OUT/abx/NN_{A,B,X}.wav (four trials per clip, X balanced), OUT/preference/dayD_NN_{1,2}.wav (two per clip and day,
sides reversed on day 2, two identical anchors a day), OUT/answers.csv to fill in, and OUT/KEY_do_not_open.json.
Return energy is matched over the whole clip including the tail with one stereo gain; the dry level never changes."""
import sys,json,hashlib,secrets,numpy as np,argparse,os
from scipy.io import wavfile
from nnv import render,lib
a=argparse.ArgumentParser(); a.add_argument('out'); a.add_argument('clips',nargs='+'); a.add_argument('--sat',type=float,default=50); a.add_argument('--fb',type=float,default=25); a.add_argument('--time',type=float,default=100.4); a.add_argument('--dry',type=float,default=0.0); a.add_argument('--wet',type=float,default=-9.0); a=a.parse_args()
g=np.random.default_rng(secrets.randbits(64)); os.makedirs(a.out+'/abx',exist_ok=True); os.makedirs(a.out+'/preference',exist_ok=True); key=dict(settings=vars(a),library=hashlib.sha256(open(os.environ['NNV_LIB'],'rb').read()).hexdigest(),clips=[],abx={},preference={}); mixes=[]
for c in a.clips:
    F,x=wavfile.read(c); assert F==48000,c+': 48 kHz please'
    if x.dtype.kind=='i': x=x/np.iinfo(x.dtype).max
    x=np.asarray(x,float); x=np.stack([x,x],1) if x.ndim==1 else x[:,:2]; x=np.r_[x,np.zeros((3*F,2))]
    w=[render(x,sound=s,sat=a.sat,fb=a.fb,time=a.time)[0] for s in (1,2)]; e=[(v**2).sum() for v in w]; k=np.sqrt(e[0]/e[1]); m=[x*10**(a.dry/20)+10**(a.wet/20)*v for v in (w[0],w[1]*k)]; p=max(abs(v).max() for v in m); s=min(1,.89/p)
    mixes.append([v*s for v in m]); key['clips'].append(dict(file=c,sha256=hashlib.sha256(open(c,'rb').read()).hexdigest(),studio_return_gain_db=round(20*np.log10(k),3),common_gain_db=round(20*np.log10(s),3),residual_level_error_db=round(10*np.log10(((w[1]*k)**2).sum()/e[0]),6)))
def put(n,v): wavfile.write(f'{a.out}/{n}.wav',48000,v.astype('f4'))
T=[(c,i) for c in range(len(mixes)) for i in range(4)]; xs=g.permutation([i%2 for i in range(len(T))]); rows=['trial,answer (A or B; 1 or 2 or tie),reason and time in the clip']
for n,j in enumerate(g.permutation(len(T)),1):
    c=T[j][0]; sw=int(g.integers(2)); ab=mixes[c][::-1] if sw else mixes[c]; put(f'abx/{n:02d}_A',ab[0]); put(f'abx/{n:02d}_B',ab[1]); put(f'abx/{n:02d}_X',ab[xs[n-1]]); key['abx'][f'{n:02d}']=dict(clip=c,A=['updated','studio'][sw],X='AB'[xs[n-1]]); rows.append(f'abx {n:02d},,')
side=g.integers(2,size=(len(mixes),2))
for d in (1,2):
    L=[(c,r,None) for c in range(len(mixes)) for r in range(2)]+[(int(g.integers(len(mixes))),0,int(g.integers(2))) for _ in range(2)]
    for n,j in enumerate(g.permutation(len(L)),1):
        c,r,anchor=L[j]; f=int(side[c,r])^(d==2); one,two=(f,1-f) if anchor is None else (anchor,anchor); put(f'preference/day{d}_{n:02d}_1',mixes[c][one]); put(f'preference/day{d}_{n:02d}_2',mixes[c][two]); key['preference'][f'day{d}_{n:02d}']=dict(clip=c,first=['updated','studio'][one],second=['updated','studio'][two],anchor=anchor is not None); rows.append(f'day{d} {n:02d},,')
open(a.out+'/answers.csv','w').write('\n'.join(rows)+'\n'); json.dump(key,open(a.out+'/KEY_do_not_open.json','w'),indent=1)
print(len(T),'ABX trials,',2*(2*len(mixes)+2),'preference pairs in',a.out)
