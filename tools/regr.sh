#!/bin/sh
# regr.sh GAME [COINPORT PLAYPORT] : both.sh for the current build, then the same attract run with the master build
G=$1; SH="300,600,900,1200,1800,2400,3000"
/home/claude/work/tools/both.sh "$@"
SO=${MASTER:-/home/claude/master/mame2003_plus_libretro.so} TAG=m /home/claude/work/tools/corerun.sh $G 3000 "$SH" >/dev/null
ln -sfn /home/claude/work/ref/$G /home/claude/work/ref/$G.m
python3 -W ignore /home/claude/work/tools/cmp.py $G m | sed 's/^/  master: /'
