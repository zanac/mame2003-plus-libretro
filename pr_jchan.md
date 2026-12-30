**Title:** Jackie Chan - The Kung-Fu Master and Jackie Chan in Fists of Fire (driver of MAME 0.264)

**Description:**

> Built on top of the Gals Panic 3 / S3 PR (branch `newsets-kaneko`), because it reuses its Super Kaneko Nova sprite code (`skns_drawsprites_ex`). Please merge that one first. This PR's own changes are the last commit.

Replaces the old Jackie Chan stub (not working, no sound) with the driver of MAME 0.264.

### Hardware
- **CPUs:** two 68000s at 16 MHz. They talk through shared RAM and IRQs (main → sub on IRQ 4, sub → main on IRQ 3). The interrupt order is MAME's: main IRQ 1/2 and sub IRQ 1/2/3 on lines 240, 11 and 249. `MDRV_INTERLEAVE(261)` synchronizes the CPUs every line, like MAME's scanline timer.
- **Tilemaps:** VIEW2 tilemaps (`kaneko_tmap.cpp`), with line scroll, flip and 8 tile categories. Each category is drawn with its own priority bit, and the highest bit gives MAME's tile priority.
- **Sprites:** two Super Kaneko Nova sprite chips (the suprnova sprite code), one per CPU. Each is drawn into its own bitmap with its 2 priority bits and mixed with the tiles as in MAME. The sprite RAM is converted to 32-bit at line 240 (one frame of delay).
- **MCU:** the ToyBox MCU simulation (EEPROM, DSW, data ROM table copies). It now lives in `machine/kaneko_toybox.c` and is shared with Gals Panic 3; `galpani3.c` uses it with no change in output.
- **Sound:** YMZ280B at 16 MHz, stereo, at MAME's level.
- **Inputs:** the "Buttons Layout" DIP switch (3+1 or 2+2) moves buttons 3 and 4 like the `PORT_CONDITION`s of MAME. Unmapped bits read as 0.

### Sets
- `jchan` is now rev 4, as in current MAME.
- The rev 3 set, which was `jchan` in 0.78, is now its clone `jchana`.
- `jchan2` (Jackie Chan in Fists of Fire) is new.

The code is C89 and safe on big endian.

### Tested ROMs (core vs MAME 0.264)

| Set | Result |
|---|---|
| `jchan` | attract identical up to frame 1800 (2-frame offset). Played game (coin, start, moves): identical frames apart from small timing offsets. Audio level 0.85 |
| `jchana` | boot shot identical |
| `jchan2` | attract identical up to frame 700 (boot checks, Kaneko logo, title). The attract demo then picks other fighters than MAME: it depends on CPU timing. Graphics and sound are correct |

Save states pass for `jchan` and `jchan2`, both in the same session and when loaded in a new process.

### Non-regression
These runs compare the Gals Panic 3 branch with this branch: 3900 frames of simulated play, compared byte by byte.

| Set | Frames | Audio |
|---|---|---|
| `galpani3` | 0 of 221 differ | identical |
| `galpans3` | 0 of 221 differ | identical |
| `sengekis` | 0 of 221 differ | identical |
| `cyvern` | 0 of 221 differ | different, but it already changes from run to run on master |

`galpani3` save states also still pass.

### Performance
This is CPU time for frames 1500 to 4500 (higher is faster).

| Set | Core | MAME 0.264 |
|---|---|---|
| `jchan` | 1365% | 697% |
| `jchan2` | 1121% | 790% |

### Builds
- C89 pedantic: no new warnings.
- Cross builds pass for aarch64, armhf, macOS and PowerPC (big endian).
- The metadata XML and catver are updated.

### Changelog
These lines follow the rules of #2255:
- **New games:** Jackie Chan in Fists of Fire
- **New Clones:** Jackie Chan - The Kung-Fu Master (rev 3?)
- **Games fixed and now working:** Jackie Chan - The Kung-Fu Master (rev 4?) - Romset `jchan`
- **Misc:** one line on the new driver and the `jchan` / `jchana` sets
