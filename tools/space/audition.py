"""T03: the blind sets for the owner's own dry vocals. Nothing here scores or decides, and no result is claimed from it.
usage: audition.py OUT CLIP.wav [...] --set eighth|slap|init|grain [--bpm 140] [--ref DIR]
48 kHz clips, 8 to 12 s, mono or stereo. Six different excerpts give the planned 24 ABX trials (four a clip).
Set   candidate (new sound)                       against 0.3.0 with the same note and controls
 eighth  Vocal Eighth Open (8 ms, law, -2.85 dB)     H_ebd, Mix 50
 slap    Vocal Slap Open (1/32, 4 ms, law, -2.85)    the same slap, centred, linear
 init    Vocal Eighth Open                           Init, untouched: a trial of defaults, not of one mechanism
 grain   Grain Held Vowel                            the same Grain on the 0.3 sound
--ref: a folder with the same clip names rendered through the reference plug-in (Studio Tape; or, for grain, the reference
chosen beforehand), same length plus 4 s of tail. It is a second comparator with its own trials.
Writes abx/NN_{A,B,X}.wav, preference/NN_{1,2}.wav (four hidden identical pairs), mono/ (the same pairs folded),
RESPONSES.csv, README.txt and, one folder up, KEY_<set>.json: keep that away from the listener."""
import argparse,hashlib,json,secrets
from nnv import *
from scipy.io import wavfile
from scipy.signal import lfilter,resample_poly
a=argparse.ArgumentParser(); a.add_argument('out'); a.add_argument('clips',nargs='+'); a.add_argument('--set',default='eighth',choices=['eighth','slap','init','grain']); a.add_argument('--bpm',type=float,default=140); a.add_argument('--ref'); a=a.parse_args()
def lufs(y):
    """BS.1770 integrated loudness at 48 kHz: K weighting, 400 ms blocks at 75 %, absolute and relative gate"""
    z=lfilter([1.53512485958697,-2.69169618940638,1.19839281085285],[1,-1.69065929318241,.73248077421585],y,axis=0); z=lfilter([1,-2,1],[1,-1.99004745483398,.99007225036621],z,axis=0)
    c=np.cumsum(np.r_[np.zeros((1,2)),z*z],0); b=((c[19200:]-c[:-19200])[::4800]/19200).sum(1); l=-.691+dB(b); b=b[l>-70]
    if not len(b): return -np.inf,0
    g=b[-.691+dB(b)>-.691+dB(b.mean())-10]; return -.691+dB(g.mean()),len(g)
peak=lambda y:20*np.log10(max(abs(resample_poly(y,4,1,axis=0)).max(),1e-9))
NEW=dict(splitMs=8,trimDb=-2.85,calibrated=1); SL={**EBD,'div':4,'divR':4}
C={'eighth':((EBD,NEW),(EBD,{'sound':2})),'slap':((SL,{**NEW,'splitMs':4}),(SL,{'sound':2})),'init':((EBD,NEW),({},{'sound':2})),'grain':(({**EBD,'proc':1,'cart':3,'amt':100},{**NEW,'splitMs':0}),({**EBD,'proc':1,'cart':3,'amt':100},{'sound':2}))}[a.set]
g=np.random.default_rng(secrets.randbits(64)); os.makedirs(a.out,exist_ok=True); comps=['v0.3.0']+(['reference'] if a.ref else [])
key=dict(set=a.set,bpm=a.bpm,library_sha256=hashlib.sha256(open(os.environ['NNV_LIB'],'rb').read()).hexdigest(),clips=[],trials={}); mix={}
for i,f in enumerate(a.clips):
    F,x=wavfile.read(f); assert F==48000,f+': 48 kHz please'
    x=x/np.iinfo(x.dtype).max if x.dtype.kind=='i' else np.asarray(x,float); x=np.stack([x,x],1) if x.ndim==1 else x[:,:2]; x=np.r_[x,np.zeros((4*F,2))]
    arms={'candidate':run(x,C[0][0],bpm=a.bpm,**C[0][1])[0],'v0.3.0':run(x,C[1][0],bpm=a.bpm,**C[1][1])[0]}
    if a.ref: r=wavfile.read(os.path.join(a.ref,os.path.basename(f)))[1]; r=r/np.iinfo(r.dtype).max if r.dtype.kind=='i' else np.asarray(r,float); r=np.stack([r,r],1) if r.ndim==1 else r; arms['reference']=np.r_[r,np.zeros((max(0,len(x)-len(r)),2))][:len(x)]
    L={k:lufs(v) for k,v in arms.items()}; gated=min(v[1] for v in L.values())>=10; lev={k:(v[0] if gated else stereo(arms[k],a=0,b=len(x)/F)['rms']) for k,v in L.items()}
    gain={k:lev['candidate']-lev[k] for k in arms}; arms={k:v*10**(gain[k]/20) for k,v in arms.items()}; tp={k:peak(v) for k,v in arms.items()}; common=min(0,-1-max(tp.values())); mix[i]={k:v*10**(common/20) for k,v in arms.items()}
    key['clips'].append(dict(file=os.path.basename(f),sha256=hashlib.sha256(open(f,'rb').read()).hexdigest(),matched_by='BS.1770' if gated else 'RMS',gain_db={k:round(float(v),3) for k,v in gain.items()},common_gain_db=round(float(common),3),true_peak_dbfs={k:round(float(v+common),2) for k,v in tp.items()},residual_lu={k:round(float(lufs(v)[0]-lufs(mix[i]['candidate'])[0]),3) for k,v in mix[i].items()}))
rows=['comparison,phase,trial,answer,vowel or consonant,centre,masking of the next word,fatigue,notes']
for c in comps:
    d=os.path.join(a.out,'set_%d'%(comps.index(c)+1)); [os.makedirs(os.path.join(d,s),exist_ok=True) for s in ('abx','preference','mono')]; put=lambda n,v:wavfile.write(os.path.join(d,n+'.wav'),48000,v.astype('f4')); K=key['trials'][os.path.basename(d)]={'comparator':c,'abx':{},'preference':{}}
    T=[(i,x) for i in mix for x in g.permutation([0,0,1,1])]
    for n,j in enumerate(g.permutation(len(T)),1):
        i,x=T[j]; s=int(g.integers(2)); ab=['candidate',c][::-1 if s else 1]; put('abx/%02d_A'%n,mix[i][ab[0]]); put('abx/%02d_B'%n,mix[i][ab[1]]); put('abx/%02d_X'%n,mix[i][ab[x]]); K['abx']['%02d'%n]=dict(clip=i,A=ab[0],B=ab[1],X='AB'[x]); rows.append('%s,abx,%02d,,,,,,'%(os.path.basename(d),n))
    P=[(i,s,False) for i in mix for s in (0,1,0,1)]+[(int(g.integers(len(mix))),int(g.integers(2)),True) for _ in range(4)]
    for n,j in enumerate(g.permutation(len(P)),1):
        i,s,same=P[j]; o=['candidate',c][::-1 if s else 1]; o=[o[0],o[0]] if same else o
        for k in (0,1): put('preference/%02d_%d'%(n,k+1),mix[i][o[k]]); put('mono/%02d_%d'%(n,k+1),np.repeat(mix[i][o[k]].mean(1)[:,None],2,1))
        K['preference']['%02d'%n]=dict(clip=i,first=o[0],second=o[1],hidden_duplicate=same); rows.append('%s,preference,%02d,,,,,,'%(os.path.basename(d),n))
open(os.path.join(a.out,'RESPONSES.csv'),'w').write('\n'.join(rows)+'\n')
open(os.path.join(a.out,'README.txt'),'w').write('''Fixed listening level, any number of replays, a break after every 12 trials. No stopping early.
abx: is X the same as A or as B?  Answer A or B for every trial.
preference (another day): which one should stay in the mix, 1 or 2?  tie is allowed and counts as no win. Then the same pair in mono/: note any that falls apart.
Decided beforehand, for each comparison: 18 of 24 right in abx, 18 of 24 for the candidate in preference, wins on at least 4 of 6 clips, no repeated harm in mono. Anything less keeps the present Init.
''')
json.dump(key,open(os.path.join(os.path.dirname(os.path.abspath(a.out)),'KEY_%s.json'%a.set),'w'),indent=1); print(len(comps),'comparison(s),',4*len(mix),'ABX and',4*len(mix)+4,'preference pairs each, in',a.out,'| largest residual level error %.3f LU'%max(abs(v) for c in key['clips'] for v in c['residual_lu'].values()))
