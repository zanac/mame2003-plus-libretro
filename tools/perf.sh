#!/bin/sh
# perf.sh GAME... : unthrottled speed of the core and of MAME 0.264 (-bench), 3000 frames of attract mode, as % of real time
R=${ROMDIR:-/home/claude/roms/sc}; SO=${SO:-/home/claude/mame2003-plus-libretro/mame2003_plus_libretro.so}
OPT="mame2003-plus_sample_rate=48000;mame2003-plus_skip_disclaimer=enabled;mame2003-plus_skip_warnings=enabled"
for G in "$@"; do
  mkdir -p /tmp/perf/$G; best=0
  for i in 1 2 3; do
    s=$(date +%s.%N); /home/claude/work/tools/run2 $SO $R/$G.zip /tmp/csys/$G 3000 /tmp/perf/$G "$OPT" "" "" >/tmp/perf/$G/log 2>&1; e=$(date +%s.%N)
    fps=$(grep -o "fps [0-9.]*" /tmp/perf/$G/log | cut -d' ' -f2)
    v=$(python3 -c "print(round(3000/float('$fps')/($e-$s)*100))"); [ $v -gt $best ] && best=$v
  done
  m=$(cd /home/claude/work/mame && /usr/games/mame $G -rompath $R -nvram_directory /tmp/mnv/perf -cfg_directory /tmp/mnv/perf/cfg -bench 50 -skip_gameinfo 2>/dev/null | grep -o "Average speed: [0-9.]*" | cut -d' ' -f3)
  echo "$G core $best% mame ${m}%"
done
