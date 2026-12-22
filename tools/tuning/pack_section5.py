import numpy as np,sys
f=sys.argv[1]; Y=np.fromfile(f,'<f4').astype(float).reshape(6,3,2,2,-1); b=Y[0,0,0,0]
db=lambda x,r:10*np.log10(np.maximum(1e-30,(x*x).sum(-1))/(r*r).sum(-1))
nm=['Off','Ripple','Resonance','Fold','Grain','Pitch']
t=db(Y[:,:,0,0],b);d=db(Y[:,:,0,0]-b,b);L=db(Y[:,:,1,1,22000:]-Y[:,:,0,1,22000:],Y[:,:,0,1,22000:])
print('route max diff at fb0',abs(Y[:,:,0,0]-Y[:,:,1,0]).max())
for i in range(1,6):
  r=[]
  for a in range(3):
    y=Y[i,a,0,0]; al=(y@b)/(b@b); r.append((20*np.log10(abs(al)+1e-9),10*np.log10(((y-al*b)**2).sum()/(b@b))))
  print(f"{nm[i]:10s} total {t[i].round(2)}  diff35 {d[i,0]:.2f}  loop-post70 {L[i,1]:.2f}  scalar/residual35 {r[0][0]:.2f}/{r[0][1]:.2f}  70 {r[1][0]:.2f}/{r[1][1]:.2f}")
