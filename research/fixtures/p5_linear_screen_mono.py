import numpy as np
from scipy.signal import freqz,firwin,lfilter
for F in (44100,48000,88200,96000,192000):
    w=np.linspace(0,np.pi,8193)
    fir=freqz(firwin(257,.94/4,window=('kaiser',9)),worN=w/4)[1]
    b=np.exp(-1/(.000055*F*4))
    y=fir**2*(.915+.085*(1-b)/(1-b*np.exp(-1j*w/4)))
    for f,hp in ((25,True),(15200,False)):
        k=np.tan(np.pi*f/F)
        y*=freqz(([1,-1] if hp else [k,k]),[1+k,k-1],worN=w)[1]
    print(F, 'linear screen',round(.94*max(abs(y)),7),'20/80/1k/8k/15k dB',np.round(np.interp([20,80,1000,8000,15000],w*F/(2*np.pi),20*np.log10(abs(y)+1e-15)),2))
F=48000
x=np.random.default_rng(42).normal(0,.1,F)
k=np.tan(np.pi*180/F)
z=lfilter([1,-1],[1+k,k-1],x)
def ap(x,pairs):
    for ms,a in pairs:
        c=np.zeros(round(F*ms/1000)+1)
        c[0]=1
        c[-1]=a
        x=lfilter(c[::-1],c,x)
    return x
s=.325*(ap(z,[(1.13,.47),(2.71,-.53),(4.37,.39)])-ap(z,[(1.79,-.42),(3.19,.51),(5.03,-.36)]))
print('mono max error',abs((x+s+x-s)*.5-x).max(),'correlation',np.corrcoef(x+s,x-s)[0,1])
