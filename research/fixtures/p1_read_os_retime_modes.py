import numpy as np
from scipy.signal import firwin, freqz, resample_poly
db=lambda x:20*np.log10(np.maximum(np.abs(x),1e-15))
for T in (16,32,48,64):
 for v in (1,1.5,2):
  u=np.arange(129)[:,None]/128
  z=np.arange(1-T//2,T//2+1)-u
  c=1 if v==1 else 1/v-5/T
  b=np.sinc(c*z)*np.i0(8.6*np.sqrt(np.maximum(0,1-(2*z/T)**2)))
  b/=b.sum(1,keepdims=True)
  B=db(np.fft.rfft(b,4096))
  print('read',T,v,round(c,4),'max dB',round(B.max(),5),'at 18k/48k',round(B[:,1536].min(),3),'at .8c',round(B[:,round(2048*.8*c)].min(),3),'fold band max',round(B[:,int(np.ceil(2048/v)):].max(),3) if v>1 else '-')
fs=48000
x=.9*np.sin(2*np.pi*7013*np.arange(fs+2048)/fs)
for L in (1,2,4,8,16,32):
 if L>1:
  h=firwin(64*L+1, .94/L,window=('kaiser',9))
  w,H=freqz(h,worN=65536,fs=fs*L)
  y=resample_poly(np.tanh(3*resample_poly(x,L,1,window=h))/3,1,L,window=h)
  print('FIR',L,'pass dB',round(db(H[w<=20000]).min(),5),'stop dB',round(db(H[w>=26000]).max(),3))
 else:y=np.tanh(3*x)/3
 y=y[1024:-1024]
 Y=np.fft.rfft(y)
 Y[[7013,21039]]=0
 print('OS',L,'non harmonic dBr',round(db(np.linalg.norm(np.fft.irfft(Y))/np.linalg.norm(y)),2))
for delta in (5,50,500,2000):
 for sign in (-1,1):
  e=sign*delta*fs/1000
  i=0
  while abs(e)>.01:
   e-=.5*np.tanh(e/(.5*fs*.016))
   i+=1
  print('settle',sign*delta,round(i*1000/fs,3))
for m in [36,57,81]:
 f=440*2**((m-69)/12)
 for T in (.12,1,4):
  z=np.exp((-np.log(1000)/T+2j*np.pi*f)/fs)
  print('mode',m,T,round(db(z**round(fs*T)),5),round(np.angle(z)*fs/(2*np.pi),3))
