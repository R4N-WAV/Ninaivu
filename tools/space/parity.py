"""PDF P03 outside the engine: a linear two-period recurrence with alternating output taps. Bench only.
v[n] = x[n] + g^2 v[n-2T];  wet = v(T +- D/2) + g v(2T -+ .75 D). usage: parity.py"""
import numpy as np
F=48000; T=12000
def run(x,g,D,frac=0.):
    n=len(x); v=np.zeros(n+1); y=np.zeros((n,2)); rd=lambda k,a:0. if k<a else (1-(a%1))*v[k-int(a)]+(a%1)*v[k-int(a)-1]
    P=2*T+frac
    for k in np.flatnonzero(np.ones(n)): v[k]=x[k]+g*g*rd(k,P)
    for e,s in ((0,-1),(1,1)):
        for a,h in ((T+s*D/2,1.),(2*T-.75*s*D,g)):
            i=int(a); f=a-i; z=np.zeros(n); z[i:]+=(1-f)*v[:n-i]; z[i+1:]+=f*v[:n-i-1]; y[:,e]+=h*z
    return y
x=np.zeros(F*3); x[0]=1; g=.5
y=run(x,g,384); print('arrivals, ms re k x 250, D = 8 ms, g = .5')
for k in range(1,9):
    w=[np.argmax(abs(y[k*T-3000:k*T+3000,e]))-3000 for e in (0,1)]; print('  %d  L %+.3f R %+.3f  R-L %+.3f ms   level %.5f (g^%d = %.5f)'%(k,w[0]/48,w[1]/48,(w[1]-w[0])/48,abs(y[k*T-3000:k*T+3000,0]).max(),k-1,g**(k-1)))
z=run(x,g,0)[:,0]; print('D = 0 equals the plain geometric train:',all(abs(z[k*T]-g**(k-1))<1e-12 for k in range(1,9)))
r=np.random.default_rng(1).uniform(-1,1,F*20); v=run(r,.95,384); print('g = .95, 20 s of full-scale noise: peak %.2f, bound for v 1/(1-g^2) = %.2f, times two taps %.2f'%(abs(v).max(),1/(1-.95**2),1.95/(1-.95**2)))
