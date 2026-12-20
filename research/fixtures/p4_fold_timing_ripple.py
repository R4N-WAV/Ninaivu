import numpy as np
F=48000
for a in (0,.25,.5,1):
    sp=[]
    for h in (.30,.4,.5):
        u=np.arange(0,1,1/4800)
        dep=.92*a*h
        lag=np.where(u<h,dep*np.sin(np.pi*u/(2*h))**2,dep*np.sin(np.pi*(1-u)/(2*(1-h)))**2)
        v=1-4800*np.diff(np.r_[lag,0])
        sp.append((round(v.min(),4),round(v.max(),4),round((v<0).mean(),4)))
    print(a,sp)
for F in (44100,48000,88200,96000,192000):
    N=1536*(1 if F<=48000 else 2 if F<=96000 else 4)
    P=N+N//8
    D=F*60/1120
    print(F,D,P,round(D-P-64,3),round((P+64+32)*1000/F,3))
for den in (0,.11,.25,.9,1.):
    d=3+9*den
    j=np.arange(1,13)
    w=np.clip(d-j+1,0,1)*np.exp(-2*j/d)
    w*=.8/w.sum()
    print('ripple',d,round(sum(w),6),round(np.linalg.norm(w),4))
