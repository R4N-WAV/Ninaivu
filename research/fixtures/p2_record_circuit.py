import numpy as np
from scipy.signal import firwin,lfilter
fs=48000
def tape(x,s,L=4,mem=.085):
    F=fs*L
    h=firwin(64*L+1,.94/L,window=('kaiser',9))
    u=np.zeros(len(x)*L)
    u[::L]=x*L
    u=lfilter(h,[1],u)
    p=np.exp(-2*np.pi*3200/F)
    a=.55
    u=(1+a)*u-a*lfilter([1-p],[1,-p],u)
    g=.85*8**s
    e=0.; m=0.
    at=np.exp(-1/(.003*F))
    rel=np.exp(-1/(.09*F))
    b=np.exp(-1/(.000055*F))
    y=np.empty_like(u)
    for i,v in enumerate(u):
        c=at if v*v>e else rel
        e=c*e+(1-c)*v*v
        z=g*v/np.sqrt(1+(.08+.25*s)*g*g*e)
        m=b*m+(1-b)*np.tanh(z)
        y[i]=np.tanh(z+mem*(m-z))/g
    y=lfilter([1,-p],[1+a*p,-(1+a)*p],y)
    y=lfilter(h,[1],y)[::L]
    for f,hp in [(15200,False),(25,True)]:
        k=np.tan(np.pi*f/fs)
        y=lfilter(([1,-1] if hp else [k,k]),[1+k,k-1],y)
    return y
t=np.arange(48000)/fs
for s in (0,.5,1):
 for amp in (-36,-18,-6):
    x=10**(amp/20)*np.sin(2*np.pi*1000*t)
    y=tape(x,s)
    A=2*abs(np.fft.rfft(y[-24000:]))/24000
    print('sat',s,amp,'gain, H3,H5 relative',np.round([20*np.log10(A[500])-amp,*20*np.log10(A[[1500,2500]]/A[500])],3))
