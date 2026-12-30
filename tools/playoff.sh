#!/bin/sh
# playoff.sh GAME OFFSET COINPORT PLAYPORT STARTPORT FRAMES : simulated play, core vs MAME 0.264 when MAME boots OFFSET frames later:
# MAME gets the presses and the shots OFFSET frames later; frames compared core f <-> MAME f+OFFSET (exact) and audio level.
G=$1; O=$2; CP=$3; PP=$4; SP=${5:-$4}; F=${6:-4000}
MP="$((1300+O))::$CP:Coin 1:10;$((1420+O))::$SP:1 Player Start:10"; KP="1300:2:10;1420:3:10"
f=1600; while [ $f -lt $((F-100)) ]; do
  MP="$MP;$((f+O))::$PP:P1 Button 1:5;$((f+20+O))::$PP:P1 Right:12;$((f+40+O))::$PP:P1 Down:8"
  KP="$KP;$f:0:5;$((f+20)):7:12;$((f+40)):5:8"; f=$((f+67)); done
MP=$(echo "$MP" | sed 's/:::/::/g')
SH=$(seq -s, 1400 300 $((F-100))); MSH=$(seq -s, $((1400+O)) 300 $((F-100+O)))
TAG=poff /home/claude/work/tools/mameref.sh $G $((F+O)) "$MSH" "$MP" >/dev/null
TAG=poff /home/claude/work/tools/corerun.sh $G $F "$SH" "$KP" >/dev/null
grep -h "no field" /home/claude/work/ref/$G.poff/log.txt | sort -u | head -3
python3 - $G $O "$SH" <<'PY'
import sys,numpy as np
from PIL import Image
g,o,sh=sys.argv[1],int(sys.argv[2]),[int(x) for x in sys.argv[3].split(',')]
same=0; res=[]
for f in sh:
    a=np.asarray(Image.open('/home/claude/work/out/%s.poff/f%06d.ppm'%(g,f)).convert('RGB')).astype(np.int16)
    b=np.asarray(Image.open('/home/claude/work/ref/%s.poff/f%06d.png'%(g,f+o)).convert('RGB')).astype(np.int16)
    d=(np.abs(a-b).sum(2)>0).mean()*100; same+=d==0; res.append('%d:%.1f%%'%(f,d))
print(g,'play frames identical %d/%d'%(same,len(sh)),' '.join(res))
PY
