"""Unused strips of the face, measured on the pixels: the empty rows and columns between inked or raised content.
usage: face_gaps.py face.png ...   (1x renders with the knobs on, one per candidate height)"""
import sys, numpy as np
from PIL import Image
from scipy.ndimage import gaussian_filter
def runs(b, n=3):
    out=[]; s=None
    for i,v in enumerate(list(b)+[True]):
        if not v and s is None: s=i
        if v and s is not None:
            if i-s>=n: out.append((s,i))
            s=None
    return out
KIT=16   # clearance a row keeps to the next one (4 mm): not surplus
for p in sys.argv[1:]:
    a=np.asarray(Image.open(p).convert('L'),float); H,W=a.shape; g=gaussian_filter(a,.6); e=np.hypot(*np.gradient(g))>7; e[:42]=False
    e[:, :30]=False   # screws at the edge are not content
    for x,y in ((692,60),(692,H-20),(1184,H-20)): e[y-11:y+13,x-11:x+13]=False
    out=[]
    for n,x0,x1 in (('controls',30,700),('cartridge side',712,1196)):
        r=[q for q in runs(e[42:,x0:x1].sum(1)>0)]; r=[(s+42,t+42) for s,t in r]; sur=sum(max(0,t-s-KIT) for s,t in r); out.append((n,r,sur))
    print(p.split('/')[-1],'height',H)
    for n,r,s in out: print('   %-15s empty strips %s | beyond the %d px clearance: %d px'%(n,' '.join('%d-%d(%d)'%(s_,t,t-s_) for s_,t in r if t-s_>=6),KIT,s))
    y0,y1=(150,280); c=runs(e[y0:y1,30:700].sum(0)>0,12); print('   main row, empty columns:',' '.join('%d-%d(%d)'%(s+30,t+30,t-s) for s,t in c if t-s>=24))
