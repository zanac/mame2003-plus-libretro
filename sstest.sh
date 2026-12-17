#!/bin/sh
# sstest.sh GAME : save state round trip during simulated play (every run starts without NVRAM). The state is saved at frame 1500 and
# loaded back at 1700; the frames after it must be equal to those of a run without save states.
G=$1; R=${ROMDIR:-/home/claude/roms/sc}; SO=${SO:-/home/claude/mame2003-plus-libretro/mame2003_plus_libretro.so}
KP="400:2:6;520:3:6"; f=700; while [ $f -lt 2400 ]; do KP="$KP;$f:0:5"; f=$((f+67)); done
KP2="$KP"; f=700; while [ $f -lt 2400 ]; do KP2="$KP2;$((f+200)):0:5"; f=$((f+67)); done
O=/home/claude/work/out/$G.ss; rm -rf $O; mkdir -p $O/a $O/b /tmp/csys/$G.ss
OPT="mame2003-plus_sample_rate=48000;mame2003-plus_skip_disclaimer=enabled;mame2003-plus_skip_warnings=enabled"
# the runner renumbers the frames after the load, so the same presses and shots apply to both runs
find /tmp/csys/$G.ss -type f -delete
/home/claude/work/tools/run2 $SO $R/$G.zip /tmp/csys/$G.ss 2101 $O/a "$OPT" "1600,1800,2100" "$KP" >/dev/null 2>&1
find /tmp/csys/$G.ss -type f -delete
SSAVE=1500 SLOAD=1700 /home/claude/work/tools/run2 $SO $R/$G.zip /tmp/csys/$G.ss 2101 $O/b "$OPT" "1600,1800,2100" "$KP" >$O/log.txt 2>&1
r=""; for n in 1600 1800 2100; do f=$(printf "f%06d.ppm" $n)
  if [ -f $O/a/$f ] && cmp -s $O/a/$f $O/b/$f; then r="$r $n:same"; else r="$r $n:DIFF"; fi; done
# second test: the state of that run, saved to a file, is loaded by a new process while it is still in attract mode
mkdir -p $O/c $O/d
find /tmp/csys/$G.ss -type f -delete
SSAVE=1500 SFILE=$O/state.bin /home/claude/work/tools/run2 $SO $R/$G.zip /tmp/csys/$G.ss 1501 $O/c "$OPT" "1" "$KP" >/dev/null 2>&1
find /tmp/csys/$G.ss -type f -delete
SLOAD=300 SAT=1500 SFILE=$O/state.bin /home/claude/work/tools/run2 $SO $R/$G.zip /tmp/csys/$G.ss 2101 $O/d "$OPT" "1600,1800,2100" "$KP" >$O/log2.txt 2>&1
q=""; for n in 1600 1800 2100; do f=$(printf "f%06d.ppm" $n)
  if [ -f $O/a/$f ] && cmp -s $O/a/$f $O/d/$f; then q="$q $n:same"; else q="$q $n:DIFF"; fi; done
echo "$G savestate, same session:$r ($(grep -c 'ok=1' $O/log.txt)/2 ok); new process:$q ($(grep -c 'ok=1' $O/log2.txt)/1 ok)"
