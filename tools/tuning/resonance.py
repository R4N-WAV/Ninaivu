from lib import *
N=['Ripple','Resonance','Fold','Grain','Pitch']
# ring: one tuned 160 ms A3 burst, time from release to -30 dB below the level at release (x2 = T60)
n=np.arange(5*F); x=np.where(n<7680,.25*np.sin(2*np.pi*220*n/F),0)*np.minimum(1,np.maximum(0,np.minimum(n,7680-n))/240); np.stack([x,x],1).astype('<f4').tofile('burst.f32')
x2=x+ .02*np.roll(x,int(1.1*F))/.25*1.0; np.stack([x2,x2],1).astype('<f4').tofile('burst2.f32')
def env(y,h=480): y=y[:,0]; k=len(y)//h; return db(np.sqrt((y[:k*h].reshape(k,-1)**2).mean(1)))
print('ring T60 from -5..-25 dB below release; default release .25 s min')
for dec in (.12,.5,1,2,4):
  r=[]
  for m,k in (('legacy',{}),('updated',dict(cap=.75)),('updated',dict(cap=.65,tau=.08)),('updated',dict(cap=.65,tau=.05))):
    e=env(np.asarray(rend(m,'burst','23=100','11=0','12=100','30=1','31=1','32=100',f'111={dec}',**k))); i0=int((.1+.16)*100); p=e[i0-3:i0].max()
    a=np.argmax(e[i0:]<p-5); b=np.argmax(e[i0:]<p-25); r.append(f"{(b-a)*.01*3:.2f}s peak {p:.0f}")
  print(dec,r)
# retrigger: loud note, then a 22 dB softer note 1.1 s later; largest sample jump vs steady waveform
for m,k in (('legacy',{}),('updated',dict(cap=.65,tau=.08))):
  y=np.asarray(rend(m,'burst2','23=100','11=0','12=100','30=1','31=1','32=100','111=4',**k))[:,0]; i=int(1.2*F); seg=y[i-480:i+4800]; print('retrigger',m,k,'max 2nd diff',abs(np.diff(seg,2)).max().round(6),'before',abs(np.diff(y[i-4800:i-480],2)).max().round(6))

off={(s):np.asarray(rend('updated',s,'23=100','14=13','30=0','19=20','20=20000')) for s in('voxA','drums','gtr','bass')}
for tau in(.25,.08):
 for cap in(.65,.75):
  for dec in(.3,1,3):
   r=[]
   for s in off:
    y=np.asarray(rend('updated',s,'23=100','14=13','30=1','19=20','20=20000','31=1','32=100',f'111={dec}',cap=cap,tau=tau)); r.append((float(rms_active(y,off[s])-rms_active(off[s],off[s])).__round__(1),float(lsd(y,off[s])).__round__(1)))
   print('tau',tau,'cap',cap,'decay',dec,r)
for tau in(.25,.08):
  r=[]
  for s in('voxA','drums','gtr'):
    a,b=pmap([lambda q=q:np.asarray(rend('updated',s,'23=100','14=10','17=40','30=1','31=1','32=70',f'33={q}',cap=.75,tau=tau)) for q in(0,1)]); r.append(float(lsd(b,a)).__round__(1))
  print('route contrast tau',tau,r)
