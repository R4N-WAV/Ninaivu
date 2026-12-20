import numpy as np
F,N=48000,1536
M,H=4096,N//8
w=.5-.5*np.cos(2*np.pi*np.arange(N)/N)
j=np.arange(-N//2,N//2)%M
def render(x,st):
    ratio=2**(st/12)
    y=np.zeros(len(x)+N)
    prev=None
    phase=0.
    for start in range(0,len(x)-N+1,H):
        buf=np.zeros(M)
        buf[j]=x[start:start+N]*w
        X=np.fft.rfft(buf)
        p=np.argmax(abs(X))
        omega=2*np.pi*p/M
        if prev is not None:
            omega+=np.angle(X[p]*prev[p].conjugate()*np.exp(-1j*omega*H))/H
            phase+=H*(ratio-1)*omega
        d=(ratio-1)*omega*M/(2*np.pi)
        k=int(np.floor(d))
        f=d-k
        Y=np.zeros_like(X)
        a=np.arange(1,len(X)-1)
        for q,g in enumerate([1-f,f]):
            b=a+k+q
            ok=(b>0)&(b<len(X)-1)
            Y[b[ok]]+=X[a[ok]]*g*np.exp(1j*phase)
        y[start+N:start+2*N]+=w*np.fft.irfft(Y)[j]/3
        prev=X
    return y[N:]
t=np.arange(2*F)/F
for f in (110,220,440,930.5):
 for st in (-12,-2,0,7,12):
    y=render(np.cos(2*np.pi*f*t),st)[F//2:-F//2]
    Y=abs(np.fft.rfft(y*np.hanning(F),8*F))
    fo=np.argmax(Y)/8
    target=f*2**(st/12)
    a=np.exp(2j*np.pi*target*np.arange(F)/F)
    fit=2*np.mean(a.conjugate()*y)
    print(f,st, 'Hz',fo,'cents',round(1200*np.log2(fo/target),2),'dB',round(20*np.log10(abs(fit)),3),'residual',round(20*np.log10(np.linalg.norm(y-(fit*a).real)/np.linalg.norm(y)),1))
