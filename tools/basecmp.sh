#!/bin/sh
# basecmp.sh GAME... : simulated play of 3900 frames, frames and audio compared byte by byte with the run saved as GAME.base
cd /home/claude/work/tools; KP=$(cat /tmp/kp.txt); SH="300,600,900,1200,1500,1800,2100,2400,2700,3000,3300,3600,3900"
for g in "$@"; do
  find /tmp/csys/$g -type f -delete 2>/dev/null; rm -rf ../out/$g.opt
  TAG=opt ./corerun.sh $g 3900 "$SH" "$KP" >/dev/null
  n=0; d=0; for f in ../out/$g.base/*.ppm; do n=$((n+1)); cmp -s $f ../out/$g.opt/$(basename $f) || d=$((d+1)); done
  a=$(cmp -s ../out/$g.base/audio.wav ../out/$g.opt/audio.wav && echo same || echo DIFF)
  echo "$g: $d of $n frames differ, audio $a"
done
