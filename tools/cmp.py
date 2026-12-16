#!/usr/bin/env python3
"""cmp.py GAME [TAG] : compare core output with the MAME reference: frames (% of different pixels) and audio
   (level ratio, 10 ms envelope correlation, lag)."""
import sys,os,glob,wave
import numpy as np
from PIL import Image
g=sys.argv[1]; tag=('.'+sys.argv[2]) if len(sys.argv)>2 else ''
R='/home/claude/work/ref/'+g+tag; O='/home/claude/work/out/'+g+tag
same=0; res=[]
for f in sorted(glob.glob(R+'/f*.png')):
    n=os.path.basename(f)[:-4]; k0=int(n[1:]); lab=str(k0)
    a=np.asarray(Image.open(f).convert('RGB')).astype(int)
    # the core output is 15-bit: compare the top 5 bits; the core may run a few frames ahead or
    # behind MAME (lag frames), so the best core frame within +-8 is taken and its offset reported
    best=None
    for k in [0]+[s*i for i in range(1,9) for s in (-1,1)]:
        c=O+'/f%06d.ppm'%(k0+k)
        if not os.path.exists(c): continue
        b=np.asarray(Image.open(c).convert('RGB')).astype(int)
        if a.shape!=b.shape: best=('size %s/%s'%(a.shape[1::-1],b.shape[1::-1]),0,1); break
        d=((a>>3)!=(b>>3)).any(axis=2).mean()*100
        if best is None or d<best[2]: best=(None,k,d)
        if d==0: break
    if best is None: res.append(lab+':missing'); continue
    if best[0]: res.append(lab+':'+best[0]); continue
    if best[2]==0: same+=1
    res.append('%s:%s%s'%(lab,'same' if best[2]==0 else '%.1f%%'%best[2],'' if best[1]==0 else '(%+d)'%best[1]))
print(g,'frames %d/%d'%(same,len(res)),' '.join(res))
def load(p):
    w=wave.open(p); n=w.getnframes(); d=np.frombuffer(w.readframes(n),dtype=np.int16).astype(float).reshape(-1,w.getnchannels()).mean(axis=1); return d,w.getframerate()
try:
    a,ra=load(R+'/audio.wav'); b,rb=load(O+'/audio.wav')
    step=ra//100; ea=np.sqrt((a[:len(a)//step*step].reshape(-1,step)**2).mean(axis=1)); step=rb//100; eb=np.sqrt((b[:len(b)//step*step].reshape(-1,step)**2).mean(axis=1))
    n=min(len(ea),len(eb)); ea=ea[:n]; eb=eb[:n]
    if ea.max()<1 and eb.max()<1: print(g,'audio silent in both')
    else:
        best=(-2,0)
        for lag in range(-30,31):
            x=ea[max(0,lag):n+min(0,lag)]; y=eb[max(0,-lag):n+min(0,-lag)]
            if x.std()>0 and y.std()>0:
                c=np.corrcoef(x,y)[0,1]
                if c>best[0]: best=(c,lag)
        print(g,'audio level %.2f corr %.3f lag %d ms (ref rms %.0f, core rms %.0f)'%(eb.mean()/max(ea.mean(),1e-9),best[0],best[1]*10,ea.mean(),eb.mean()))
except Exception as e: print(g,'audio: n/a',e)
