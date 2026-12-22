from lib import *
Y=np.fromfile('al','<f4').astype(float).reshape(3,3,10,48000); X=np.abs(np.fft.rfft(Y,axis=-1))*2/48000
fs=[7000,9000,11000,15000]
print('worst inharmonic (folded) line, dBFS   stock | C | C.325      (rows sat; columns tone)')
for si,s in enumerate((12,50,100)):
  for t in range(10):
    r=[]
    for v in range(3):
      x=X[v,si,t].copy(); x[:20]=0
      if t<8:
        for k in range(1,20):
          if k*fs[t%4]<24000: x[k*fs[t%4]]=0
      elif t==8:
        for a in range(0,4):
          for b in range(-60,61):
            f=a*7000+b*60
            if 0<=f<24000: x[f]=0
      else:
        for a in range(-15,16):
          for b in range(-15,16):
            f=a*18000+b*19000
            if 0<=f<24000 and abs(a)+abs(b)<=7: x[f]=0
      r.append(db(x.max()))
    if max(r)>-110: print(s,['7k','9k','11k','15k','7k','9k','11k','15k','60+7k','18+19k'][t],['-18','-6'][t//4] if t<8 else '-6',np.round(r,1), 'FLAG' if r[1]>r[0]+3 and r[1]>-90 else '')
