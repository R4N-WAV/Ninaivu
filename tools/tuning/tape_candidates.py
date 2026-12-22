from lib import *
C0=dict(curve=.65,load=.16,mem=.08)
V={'stock':('legacy',{}),'B drive curve only':('updated',dict(curve=.65,load=.25,mem=0)),'C (shipped)':('updated',C0),'C curve .325':('updated',dict(C0,curve=.325)),'C curve 0':('updated',dict(C0,curve=0))}
def crest(y): return db(np.max(abs(y)))-db(np.sqrt((y**2).mean()))
for sat in (12,35,60,100):
    print('SAT',sat)
    lin=rend('legacy','voxA','23=100','18=0','11=0','12=55',drift=0)
    for n,(m,k) in V.items():
        y=rend(m,'voxA','23=100',f'18={sat}','11=0','12=55',drift=0,**k)
        P=bands(y);e=P.sum(1); E=bands(lin).sum(1); 
        # attack: energy of the first 20 ms of each word against the following 150 ms, relative to the undriven pass
        on=[i for i in range(3,len(E)-20) if E[i]>E.max()*1e-3 and E[i-3:i].max()<E.max()*2e-4]
        att=np.mean([10*np.log10(e[i:i+3].mean()/e[i+4:i+18].mean())-10*np.log10(E[i:i+3].mean()/E[i+4:i+18].mean()) for i in on])
        g=np.sqrt((lin**2).sum()/(y**2).sum()); hf=10*np.log10(P[:,13:].sum()/P.sum())-10*np.log10(bands(lin)[:,13:].sum()/E.sum())
        print(f"  {n:20s} level {rms_active(y,lin)-rms_active(lin,lin):6.2f} dB  crest {crest(y):5.2f}  attack {att:+.2f}  air>4k {hf:+.2f}  colour(LSD) {lsd(y,lin):.2f}")
