"""T01 Space: separate split, law and trim on the campaign's states. usage: t01.py"""
from nnv import *
x=pad(pink_core()); S=lambda **k:k
arms=[('H_ebd (0.3.0)',EBD,S(sound=2)),('H_ebd, new sound neutral',EBD,S()),('split 8 only',EBD,S(splitMs=8)),('split 4 only',EBD,S(splitMs=4)),('law only',EBD,S(calibrated=1)),('law + trim',EBD,S(calibrated=1,trimDb=-2.85)),
 ('Center: law + trim, split 0',EBD,S(calibrated=1,trimDb=-2.85)),('split 2, law, -2.85',EBD,S(calibrated=1,trimDb=-2.85,splitMs=2)),('split 4, law, -2.85',EBD,S(calibrated=1,trimDb=-2.85,splitMs=4)),('split 8, law, 0',EBD,S(calibrated=1,splitMs=8)),
 ('split 8, law, -3.40',EBD,S(calibrated=1,trimDb=-3.4,splitMs=8)),('split 8, law, -2.85',EBD,S(calibrated=1,trimDb=-2.85,splitMs=8)),('H_ebw (0.3.0)',EBW,S(sound=2)),('wet split 8',EBW,S(splitMs=8)),
 ('H_dual8w (0.3.0)',{**EBW,'mode':1,'source':0,'time':246.17,'timeR':254.17},S(sound=2)),('H_dual8d (0.3.0)',{**EBD,'mode':1,'source':0,'time':246.17,'timeR':254.17},S(sound=2)),('H_def (0.3.0)',{},S(sound=2)),('Init, new sound',{},S())]
print('pink, seconds 16-32      %8s %8s %7s %7s %6s %6s'%('RMS','B','F','bias','SD','P95'))
for (n,p,o),(y,r) in zip(arms,par([((x,p),o) for _,p,o in arms])): m=stereo(y); print('%-28s %8.3f %8.3f %7.3f %7.3f %6.2f %6.2f'%(n,m['rms'],m['B'],m['F'],m['bias'],m['sd'],m['p95']))
print('EchoBoy Studio Tape default, reference p.5:  RMS -25.43  B -7.25  F -0.75')
