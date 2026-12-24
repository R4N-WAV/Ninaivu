"""T06: impulse tone at the first repeat against E (Pack p.15 / B05). usage: tone.py PACK"""
import sys,numpy as np
from nnv import *
F=48000; fr=np.array([100,200,500,1000,2000,5000,10000,16000]); g=np.geomspace(100,10000,200)
E={int(l):np.array([float(r[3]) for r in pack_table(sys.argv[1],'B05') if r[0]=='E' and r[1]==l]) for l in ('-30','-18','-6')}
for name,kw in (('Updated',dict(sound=1)),('Studio',dict(sound=2))):
    for sat in (0,50,100):
        for l in (-30,-18,-6):
            x=np.zeros(12000); x[0]=10**(l/20); y,_=render(x,sat=sat,drift=0,time=100,**kw); H=db(np.fft.rfft(y[4600:4600+4096,0],16384))-l; f=np.fft.rfftfreq(16384,1/F); H-=H[(f>=200)&(f<=2000)].mean()
            s='%s sat%3d %4d: '%(name,sat,l)+' '.join('%6.2f'%v for v in np.interp(fr,f,H))
            if sat==50:
                e=E[l][:8]; ef=np.interp(np.log(g),np.log(fr),e); ef-=ef[(g>=200)&(g<=2000)].mean(); s+='   rms vs E, 100-10k: %.2f dB'%np.sqrt(((np.interp(g,f,H)-ef)**2).mean())
            print(s)
for l in E: e=E[l][:8]; print('E        %4d: '%l+' '.join('%6.2f'%v for v in e-np.interp([200,500,1000,2000],fr,e).mean()))
