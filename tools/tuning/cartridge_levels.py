from lib import *
import sys
N=['Ripple','Resonance','Fold','Grain','Pitch']; SIG=['voxA','drums','gtr','bass']
base=['23=100','14=13','30=1','19=20','20=20000']
off={(m,s):np.asarray(rend(m,s,'23=100','14=13','30=0','19=20','20=20000')) for m in('legacy','updated') for s in SIG}
def one(m,s,c,a,extra=()):
    y=np.asarray(rend(m,s,*base,f'31={c}',f'32={a}',*extra)); o=off[m,s]
    return rms_active(y,o)-rms_active(o,o), lsd(y,o)
ex=sys.argv[1:]
print('cart  amt | level error dB per source (stock → updated) | level-matched difference LSD')
for c in range(5):
  for a in (35,70,100):
    jobs=[(lambda m=m,s=s:one(m,s,c,a,ex if m=='updated' else ())) for m in('legacy','updated') for s in SIG]
    r=pmap(jobs); L=np.array(r[:4]); U=np.array(r[4:])
    print(f"{N[c]:9s} {a:3d} | {L[:,0].round(1)} → {U[:,0].round(1)}  med|e| {np.median(abs(L[:,0])):.1f}→{np.median(abs(U[:,0])):.1f} | {L[:,1].round(1)} → {U[:,1].round(1)}")
