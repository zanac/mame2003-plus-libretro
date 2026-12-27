#!/bin/sh
# msutest.sh CORE.so : MSU/MD+ audio test for PicoDrive libretro. Builds a tiny MD+ ROM (enables the MD+ overlay
# and plays a CD track with command 0x12nn), cue sheets with OGG/MP3 tracks, runs 600 frames with run2 and
# prints the dominant frequency of the audio (silent = the track did not play).
# Cases: ogg as 1st track (440 Hz), mp3 as 1st track (660 Hz), ogg as 2nd track (880 Hz).
SO=$1; D=${D:-/tmp/msu}; RUN2=${RUN2:-$(dirname $0)/../run2}; H=$(dirname $(readlink -f $0))
mkdir -p $D/ogg $D/mp3 $D/two $D/out $D/sys
python3 $H/mkrom.py $D/ogg/game.md 1; cp $D/ogg/game.md $D/mp3/game.md; python3 $H/mkrom.py $D/two/game.md 2
s() { ffmpeg -loglevel error -y -f lavfi -i "sine=frequency=$1:duration=20,aformat=channel_layouts=stereo" -ar 44100 -c:a $2 $3; }
s 440 libvorbis $D/ogg/game_01.ogg; s 660 libmp3lame $D/mp3/game_01.mp3; cp $D/ogg/game_01.ogg $D/two/; s 880 libvorbis $D/two/game_02.ogg
printf 'FILE "game_01.ogg" OGG\n  TRACK 01 AUDIO\n    INDEX 01 00:00:00\n' > $D/ogg/game.cue
printf 'FILE "game_01.mp3" MP3\n  TRACK 01 AUDIO\n    INDEX 01 00:00:00\n' > $D/mp3/game.cue
printf 'FILE "game_01.ogg" OGG\n  TRACK 01 AUDIO\n    INDEX 01 00:00:00\nFILE "game_02.ogg" OGG\n  TRACK 02 AUDIO\n    INDEX 01 00:00:00\n' > $D/two/game.cue
for t in ogg mp3 two; do WAV=$D/$t.wav $RUN2 $SO $D/$t/game.cue $D/sys 600 $D/out "" "" "" >/dev/null 2>&1; python3 $H/freq.py $D/$t.wav; done
