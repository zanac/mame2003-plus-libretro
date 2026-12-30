#!/bin/sh
# mameref.sh GAME FRAMES "shots" ["presses"] : MAME 0.264 reference (fresh NVRAM): snapshots + wav in /home/claude/work/ref/GAME
# env ROMDIR (default /home/claude/roms/sc), MEXTRA extra options, KEEPNV=1 keeps the NVRAM of the previous run
G=$1; F=$2; S=$3; P=$4
R=${ROMDIR:-/home/claude/roms/sc}; O=/home/claude/work/ref/$G${TAG:+.$TAG}
rm -rf $O; [ -n "$KEEPNV" ] || rm -rf /tmp/mnv/$G; mkdir -p $O /tmp/mnv/$G
cd /home/claude/work/mame
SHOTS="$S" PRESSES="$P" FRAMES=$F timeout 1800 /usr/games/mame $G -rompath $R -nvram_directory /tmp/mnv/$G -cfg_directory /tmp/mnv/$G/cfg \
  -snapshot_directory $O -snapname "%g/%i" -snapview native -autoboot_script /home/claude/work/tools/snap.lua \
  -nothrottle -video none -sound none -samplerate 48000 -wavwrite $O/audio.wav -skip_gameinfo -nomouse $MEXTRA > $O/log.txt 2>&1
# snapshots are numbered in order: rename to the frame numbers
i=0; for f in $(echo "$S" | tr ',' ' '); do n=$(printf "%04d" $i); [ -f $O/$G/$n.png ] && mv $O/$G/$n.png $O/$(printf "f%06d" $f).png; i=$((i+1)); done
rmdir $O/$G 2>/dev/null; ls $O | tr '\n' ' '; echo
