#!/bin/sh
# basecmp2.sh GAME... : simulated play of 3900 frames with two core builds (REF and NEW), frames and audio compared byte by byte
cd /home/claude/work/tools; KP=$(cat /tmp/kp.txt); SH="300,600,900,1200,1500,1800,2100,2400,2700,3000,3300,3600,3900"
for g in "$@"; do
  for t in ref new; do
    if [ $t = ref ]; then so=$REF; else so=$NEW; fi
    find /tmp/csys/$g -type f -delete 2>/dev/null; rm -rf ../out/$g.$t
    SO=$so TAG=$t ./corerun.sh $g 3900 "$SH" "$KP" >/dev/null
  done
  n=0; d=0; for f in ../out/$g.ref/*.ppm; do n=$((n+1)); cmp -s $f ../out/$g.new/$(basename $f) || d=$((d+1)); done
  a=$(cmp -s ../out/$g.ref/audio.wav ../out/$g.new/audio.wav && echo same || echo DIFF)
  echo "$g: $d of $n frames differ, audio $a"
done
