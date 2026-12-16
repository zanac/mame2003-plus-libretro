#!/bin/sh
# both.sh GAME COINPORT PLAYPORT : attract and simulated-play comparison of one game, core vs MAME 0.264
G=$1; CP=${2:-COIN}; PP=${3:-P1_P2}
SH="300,600,900,1200,1800,2400,3000"
CP=":$CP"; PP=":$PP"; MP="400:$CP:Coin 1:6;520:$PP:1 Player Start:6"; KP="400:2:6;520:3:6"
f=700; while [ $f -lt 2950 ]; do
  MP="$MP;$f:$PP:P1 Button 1:5;$((f+20)):$PP:P1 Right:12;$((f+40)):$PP:P1 Down:8"
  KP="$KP;$f:0:5;$((f+20)):7:12;$((f+40)):5:8"; f=$((f+67)); done
/home/claude/work/tools/mameref.sh $G 3000 "$SH" >/dev/null
/home/claude/work/tools/corerun.sh $G 3000 "$SH" >/dev/null
python3 -W ignore /home/claude/work/tools/cmp.py $G
TAG=play /home/claude/work/tools/mameref.sh $G 3000 "$SH" "$MP" >/dev/null
TAG=play /home/claude/work/tools/corerun.sh $G 3000 "$SH" "$KP" >/dev/null
python3 -W ignore /home/claude/work/tools/cmp.py $G play
grep -h "no field" /home/claude/work/ref/$G.play/log.txt | sort -u | head -3
