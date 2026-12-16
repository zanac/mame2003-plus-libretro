# Test tools for mame2003-plus work

Headless comparison of the core with a reference MAME (0.264 here).

- `run2.c`: libretro frontend without video or audio output. Runs N frames, writes PPM shots and a WAV,
  takes scripted joypad presses, answers core options with their defaults, does save state round trips.
  Build: `gcc -O2 -I<dir of libretro.h> -o run2 run2.c -ldl`
- `corerun.sh GAME FRAMES "shots" ["presses"]`: core run (each shot with the 8 frames around it).
- `mameref.sh GAME FRAMES "shots" ["presses"]` + `snap.lua`: the same run in MAME.
- `cmp.py GAME [TAG]`: frames (best core frame within 8 frames, offset reported) and audio.
- `both.sh GAME [COINPORT PLAYPORT]`: attract and simulated play, core and MAME, then `cmp.py`.
- `sstest.sh GAME`: save states, in the same session and loaded by a new process.
- `regr.sh GAME [COINPORT PLAYPORT]`: `both.sh`, then the same attract run with a build of master.
- `perf.sh GAME...`: unthrottled speed of the core and of MAME.
- `side.py GAME[.TAG] FRAME...`: core, MAME and difference side by side.
- `m2c.py FILE.cpp ports|roms NAME...`: MAME INPUT_PORTS / ROM_START blocks to MAME 0.78 syntax.

Paths are those of the container they were written in (`/home/claude/...`): adjust them.
