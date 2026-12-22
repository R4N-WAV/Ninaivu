import numpy as np, parselmouth as pm, glob, os
from parselmouth.praat import call
from scipy.signal import resample_poly, butter, sosfilt
from scipy.io import wavfile
F=48000; import sys; D=sys.argv[1].rstrip('/')+'/'   # docs/examples/audio of the praat-parselmouth 0.4.7 source archive (PyPI)
beat=60/140
def word(f,midi,dur=None):
    r,x=wavfile.read(D+f); s=pm.Sound(x.astype(float)/32768,r)
    m=call(s,"To Manipulation",.01,75,500); pt=call(m,"Extract pitch tier"); hz=440*2**((midi-69)/12)
    call(pt,"Remove points between",0,s.xmax); 
    for t in np.arange(0,s.xmax,.02): call(pt,"Add point",t,hz*(1+.006*np.sin(2*np.pi*5.2*t)*(t>.25)))
    call([m,pt],"Replace pitch tier")
    if dur:
        dt=call("Create DurationTier","d",0,s.xmax); call(dt,"Add point",0,dur/s.xmax); call([m,dt],"Replace duration tier")
    y=call(m,"Get resynthesis (overlap-add)").values[0]; y=resample_poly(y,160,147)
    e=np.abs(y)>.02; i=np.argmax(e); j=len(y)-np.argmax(e[::-1]); y=y[max(0,i-480):j+1500]; y[-960:]*=np.linspace(1,0,960)
    return y/np.sqrt(np.mean(y**2)+1e-12)*.09
def phrase(ws,total=12.0):
    o=np.zeros(int(total*F))
    for (b,f,m,d) in ws:
        w=word(f,m,d); n=int(b*beat*F); k=min(len(w),len(o)-n); o[n:n+k]+=w[:k]
    return o
A=phrase([(0,'1_b.wav',57,.35),(1,'2_b.wav',57,.35),(2,'bat.wav',60,.4),(3,'3_b.wav',62,.4),(4,'4_b.wav',57,.9),(8,'bet.wav',64,.35),(9,'5_b.wav',62,.35),(10,'1_y.wav',60,.35),(11,'2_y.wav',57,.35),(12,'4_y.wav',55,1.1),(17,'bat.wav',57,.3),(17.5,'bet.wav',57,.3)])
B=phrase([(0,'the_north_wind_and_the_sun.wav',58,None),(4,'3_y.wav',55,.4),(5,'5_y.wav',58,.4),(6,'2_b.wav',63,.35),(7,'bet.wav',62,.7),(10,'the_north_wind_and_the_sun.wav',53,1.1),(14,'1_b.wav',60,.35),(15,'bat.wav',58,1.0),(19,'4_y.wav',53,.5)])
rng=np.random.default_rng(1); N=len(A); dr=np.zeros(N)
def kick(): t=np.arange(int(.25*F))/F; return .7*np.sin(2*np.pi*(48*t+28*(1-np.exp(-t*30))/3))*np.exp(-t*14)
def snare(): t=np.arange(int(.2*F))/F; return .35*(rng.standard_normal(len(t))*np.exp(-t*28)*.6+np.sin(2*np.pi*190*t)*np.exp(-t*35))
def hat(): t=np.arange(int(.05*F))/F; return .12*sosfilt(butter(4,7000,'hp',fs=F,output='sos'),rng.standard_normal(len(t)))*np.exp(-t*90)
for b in np.arange(0,18,.5):
    n=int(b*beat*F); h=hat() ; dr[n:n+len(h)]+=h
    if b%4 in(0,2.5): k=kick(); dr[n:n+len(k)]+=k
    if b%4==2: k=snare(); dr[n:n+len(k)]+=k
def ks(m,d,a=.25):
    n=int(d*F); P=F/(440*2**((m-69)/12)); L=int(P); buf=rng.uniform(-1,1,L); o=np.zeros(n); fr=P-L
    for i in range(n): o[i]=buf[i%L]; buf[i%L]=.996*((.5+.0)*buf[i%L]+.5*buf[(i+1)%L])
    return o*a
g=np.zeros(N)
for b,ns in ((0,(45,52,57,60)),(4,(41,48,53,57)),(8,(48,52,55,60)),(12,(43,50,55,59))):
    for i,m in enumerate(ns): 
        for r in (0,1.5): k=ks(m,1.2,.12); n=int((b+r+i*.25)*beat*F); k=k[:N-n]; g[n:n+len(k)]+=k
bs=np.zeros(N)
for b,m in ((0,33),(1.5,33),(4,29),(5.5,29),(8,36),(12,31)): k=ks(m,.9,.35); n=int(b*beat*F); bs[n:n+len(k[:N-n])]+=k[:N-n]
for n,x in (('voxA',A),('voxB',B),('drums',dr),('gtr',g),('bass',bs)):
    x=x*10**(-9/20)/np.max(abs(x)); np.stack([x,x],1).astype('<f4').tofile(n+'.f32'); wavfile.write(n+'.wav',F,(x*32767).astype(np.int16)); print(n,'rms active',20*np.log10(np.sqrt(np.mean(x[abs(x)>.003]**2))))
