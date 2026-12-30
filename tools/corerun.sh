#!/bin/sh
# corerun.sh GAME FRAMES "shots" ["presses"] : core run, output in /home/claude/work/out/GAME (ppm + audio.wav)
# env SO (default the repo build), ROMDIR, TAG, KEEPNV=1 keeps the NVRAM of the previous run
G=$1; F=$2; S=$3; P=$4
# every shot is taken with the 8 frames before and after it, for the alignment done by cmp.py
S=$(python3 -c "import sys;print(','.join(str(n+k) for n in map(int,sys.argv[1].split(',')) for k in range(-8,9) if n+k>0))" "$S")
F=$((F+8))
R=${ROMDIR:-/home/claude/roms/sc}; O=/home/claude/work/out/$G${TAG:+.$TAG}
rm -rf $O; mkdir -p $O /tmp/csys/$G; [ -n "$KEEPNV" ] || find /tmp/csys/$G -type f -delete
WAV=$O/audio.wav /home/claude/work/tools/run2 ${SO:-/home/claude/mame2003-plus-libretro/mame2003_plus_libretro.so} $R/$G.zip /tmp/csys/$G $F $O "mame2003-plus_sample_rate=48000;mame2003-plus_skip_disclaimer=enabled;mame2003-plus_skip_warnings=enabled" "$S" "$P" 2>&1 | tail -c 4000 > $O/log.txt
ls $O | wc -l
