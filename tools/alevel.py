#!/usr/bin/env python3
"""alevel.py GAME[.TAG] [MAXLAG_FRAMES] : audio level core/MAME after aligning the 10 ms envelopes (best correlation)."""
import sys,wave,numpy as np
g=sys.argv[1]; maxlag=int(sys.argv[2]) if len(sys.argv)>2 else 120
def rd(p):
    w=wave.open(p); x=np.frombuffer(w.readframes(w.getnframes()),dtype=np.int16).reshape(-1,w.getnchannels()).astype(float); return x.mean(1),w.getframerate()
c,r=rd('/home/claude/work/out/%s/audio.wav'%g); m,_=rd('/home/claude/work/ref/%s/audio.wav'%g)
k=r//100; e=lambda x: np.sqrt((x[:len(x)//k*k].reshape(-1,k)**2).mean(1))
ec,em=e(c),e(m); n=min(len(ec),len(em))-maxlag*100//60-1
best=max((np.corrcoef(ec[200:n],em[200+d:n+d])[0,1],d) for d in range(0,maxlag*100//60))
d=best[1]; print(g,'lag %d ms corr %.3f level core/mame %.3f'%(d*10,best[0],ec[200:n].mean()/em[200+d:n+d].mean()))
