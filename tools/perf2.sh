#!/bin/sh
# perf2.sh GAME... : unthrottled speed of the core without the loading time (difference between a run of
# 1500 and one of 4500 frames of attract mode, best of 2) and of MAME 0.264 (-bench 60), as % of real time
R=${ROMDIR:-/home/claude/roms/sc}; SO=${SO:-/home/claude/mame2003-plus-libretro/mame2003_plus_libretro.so}
OPT="mame2003-plus_sample_rate=48000;mame2003-plus_skip_disclaimer=enabled;mame2003-plus_skip_warnings=enabled"
t() { s=$(date +%s.%N); /home/claude/work/tools/run2 $SO $R/$1.zip /tmp/csys/$1 $2 /tmp/perf/$1 "$OPT" "" "" >/tmp/perf/$1/log 2>&1; e=$(date +%s.%N); python3 -c "print($e-$s)"; }
for G in "$@"; do
  mkdir -p /tmp/perf/$G; best=0
  for i in 1 2; do
    a=$(t $G 1500); b=$(t $G 4500)
    fps=$(grep -o "fps [0-9.]*" /tmp/perf/$G/log | cut -d' ' -f2)
    v=$(python3 -c "print(round(3000/float('$fps')/($b-$a)*100))"); [ $v -gt $best ] && best=$v
  done
  if [ -z "$NOMAME" ]; then m=$(cd /home/claude/work/mame && /usr/games/mame $G -rompath $R -nvram_directory /tmp/mnv/perf -cfg_directory /tmp/mnv/perf/cfg -bench 60 -skip_gameinfo 2>/dev/null | grep -o "Average speed: [0-9.]*" | cut -d' ' -f3); fi
  echo "$G core $best% mame ${m}% (load+1500 frames: ${a}s)"
done
