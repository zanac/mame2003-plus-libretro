**Title:** Gals Panic 3 (new driver) and Gals Panic S3 (Super Kaneko Nova), from current MAME

**Description:**

Two Kaneko games that MAME 2003-Plus did not have, both from current MAME.

### Gals Panic 3 (1995) - new driver `galpani3.c`
Ported from current MAME (`kaneko/galpani3.cpp`, `kaneko_grap2.cpp`, `kaneko_toybox.cpp`):
- 68000 + YMZ280B, interrupts on scanlines 0, 128 and 240 as in current MAME.
- The three GRAP2 chips: 512x512 8bpp framebuffers filled by the RLE blitter from the background ROMs, each with its own palette, background colour and two brightness registers (alpha blending).
- The priority / mask layer and the mixing of the three framebuffers with the four sprite priorities, as current MAME does it.
- Sprites: the same chip as the Super Kaneko Nova, so `suprnova_vidhrdw.c` now has `skns_drawsprites_ex()` (sprite RAM, registers and ROM region as parameters, optional priority bits in the pen); `skns_drawsprites()` calls it exactly as before.
- The ToyBox MCU simulation (EEPROM read/write, DSW, the protection table copies from the decrypted data ROM), with the 93C46 in NVRAM. The data ROM byte swap and decryption are done in code, so the result does not depend on the host byte order.
- RGB direct output; save states with a post-load refresh of the colour tables.
- Sets: `galpani3` (Euro), `galpani3j`, `galpani3k`, `galpani3hk`. Like current MAME, flagged imperfect graphics.

### Gals Panic S3 (2002) - `suprnova.c`
- The `galpans3` set (Japan BIOS), sprite offset as in current MAME.
- An idle loop speedup on its wait loop (`04107D52`, flag at `0x60f6f80`), like the other Super Kaneko Nova games. Without it the save states drift: the game counts the loop turns, and that count is not the same after a load.

C89, no new dependencies. 7 files changed, +1123 / -22.

### Tests (MAME 0.264 as reference)

| Set | Test | Result |
|---|---|---|
| galpani3 | attract, 3 points | identical frames to MAME (MAME boots 19 frames later: core frame N = MAME frame N+19); the rest only differs by the 1-frame phase of the spinning logos |
| galpani3 | play (coin, start, 2400 frames of moves) | same screens and game flow as MAME, sprites, HUD, the reveal of the girl and the priority layer right; the timing drifts by a few frames during play (68000 cycle timing of the old core), so the play frames are not byte identical |
| galpani3 | audio | level 1.016 of MAME, envelope correlation 0.72 |
| galpani3j / galpani3hk / galpani3k | boot to attract | j and hk identical to MAME at the same point, k differs only by the logo animation phase |
| galpans3 | attract, 13 points over 3600 frames | 9 identical to MAME, 3 within 0.6-2.8% (sprite animation phase, the palette fade rounding of the existing driver), 1 frame phase difference (MAME boots 992 frames later: it runs the BIOS memory test that this driver skips) |
| galpani3, galpans3 | save states (same session and new process) | OK |
| cyvern, sengekis | non-regression vs master 335a969 (3900 frames of simulated play, byte compare) | 221 of 221 frames identical; save states OK |

Notes:
- The Super Kaneko Nova games are about 2x louder than MAME already on master (cyvern measured 2.01x, galpans3 the same); that is not changed here. Gals Panic 3 uses the level of MAME.
- cyvern audio differs between two runs of the same build already on master, so audio can't be byte compared for it.
- Builds: gcc (linux x86_64), `-std=c89 -pedantic` clean for the new/changed files; zig cross syntax check for aarch64, armhf, macOS x86_64/arm64 and big endian PowerPC.

### Performance (CPU time, frames 1500-4500 of attract, best of 2; MAME 0.264 with -video none -sound none)

| Set | MAME 2003-Plus | MAME 0.264 |
|---|---|---|
| galpani3 | 1954% | 1053% |
| galpans3 | 2458% | 976% (SH-2 DRC) |
