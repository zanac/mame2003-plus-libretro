**Title:** Pac-Carnival, Koro Koro Quest (cave) and Dragon World II (pgm, IGS025 protection of MAME 0.264)

**Description:**

Adds three games from MAME, plus the clones of Dragon World II. All three use hardware the core already emulates.

### cave.c
- **Koro Koro Quest (Japan)** (`korokoro`, Takumi), from current MAME:
  - one VIEW2 layer and 4 bpp sprites, mapped through a colortable: sprites at $3c00, the layer at $400
  - a hopper (`ticket.c`), the LEDs and the 93C46 EEPROM
  - its interrupt causes go to IRQ level 2, so the level is now a per-game setting. Every other cave init sets it back to 1.
- **Pac-Carnival** (`paccarn`, Namco medal game on the Cave hardware), from current MAME:
  - 68000 at 14 MHz, the screen 0x200 wide with the visible area starting at 0x80, and an OKI M6295
  - battery-backed RAM, saved as big endian words so the NVRAM file is the same on every host
  - EEPROM with sequential reads and a busy time after a write (the board test waits for DO low, then high)
  - hopper, bet inputs and a 3 s watchdog that runs from power on
  - sprites use 10-bit coordinates, because video register 5 bits 12-13 are 0 (as the sprite013 code of current MAME decides)
  - only sprite banks 0-1 are used
  - fixed: the board probe at boot found the wrong address for the layer control, because that range was readable. It is now write-only, as in MAME.

On first boot from an empty NVRAM, Pac-Carnival behaves as in MAME and on the real board. It writes its defaults and shows "DIP SW READ ERROR / POWER OFF & POWER ON TO RESTART". The next boot shows "BACKUP MEMORY ERROR", then the game runs. MAME 0.264 goes through the same steps.

### pgm.c
- **Dragon World II** (`drgw2` and its clones), with the IGS025 simulation of MAME 0.264:
  - the hold/hilo state machine, with its per-region tables and game ID
  - the three `jmp (a0)` → `jmp (a3)` patches per set, as in 0.264 (current MAME dropped them and marks the game not working)
  - IGS012 writes ignored
- The 0.78 set `dragwld2` (ver. 100C, China) is now the clone `drgw2100c`, as in current MAME. Its catver and cheat lines are renamed with it. The old patch-only `DRIVER_INIT( dragwld2 )` is replaced.
- `drgw2100hk` is not working, as in MAME 0.264.

The code is C89 and safe on big endian.

### Tested ROMs (core vs MAME 0.264)

| Set | Result |
|---|---|
| `korokoro` | attract identical (offsets of a few frames). Played game: medals in, then the buttons; the first shots are identical, later the cards drift (random). Audio level 1.02 |
| `paccarn` | same boot steps as MAME from an empty NVRAM. Attract from the same NVRAM: identical, then animation-phase drift. Played game: medals, bets, start; it plays, with different random results. Audio level 0.91–0.96 |
| `drgw2` | attract identical (only the clock differs). Played game: coin, start, moves; it plays, and the boards are random. Audio level 1.44 |
| `drgw2100x`, `drgw2101c`, `drgw2100c`, `drgw2100j`, `drgw2100hk` | boot shot identical to MAME |

Save states pass for `korokoro`, `paccarn` and `drgw2`, both in the same session and when loaded in a new process.

### Non-regression
These runs compare master (335a9692) with this branch: 3900 frames of simulated play, compared byte by byte.

| Set | Frames | Audio |
|---|---|---|
| `ddonpach`, `esprade` (cave) | 0 of 221 differ | identical |
| `kov2`, `ddp2`, `martmast`, `dmnfrnt` (pgm) | 0 of 221 differ | identical |

### Performance
This is CPU time for frames 1500 to 4500 (higher is faster). MAME 0.264 was run with `-video none -sound none`.

| Set | Core | MAME 0.264 |
|---|---|---|
| `korokoro` | 3687% | 2939% |
| `paccarn` | 6098% | 4361% |
| `drgw2` | 1283% | 778% |

### Builds
- C89 pedantic: no new warnings.
- Cross builds pass for aarch64, armhf, macOS and PowerPC (big endian).
- The metadata XML is updated.

### Changelog
These lines follow the rules of #2255:
- **New games:** Dragon World II (ver. 110X, Export), Koro Koro Quest (Japan), Pac-Carnival
- **New Clones:** Chuugokuryuu II (ver. 100J, Japan), Dragon World II (ver. 100X, Export), Zhongguo Long II (ver. 101C, China)
- **Misc:** the cave additions, and Dragon World II with the `dragwld2` → `drgw2100c` rename

Once #2263 is merged, the line `dragwld2` in `tools/changelog_mame078.txt` should become `drgw2100c`.
