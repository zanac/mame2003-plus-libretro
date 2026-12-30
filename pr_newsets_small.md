**Title:** Twin Adventure, Honey Doll, Pop's Pop's, Power Kick and Enma Daio (from current MAME)

**Description:**

Adds five games (two of them with clones) that are in current MAME but not in mame2003-plus. All of them use hardware the core already emulates, so each one is a small addition to an existing driver.

### snowbros.c: Barko games
- **Twin Adventure** (`twinadv`), with the clones **Twin Adventure (Korea)** (`twinadvk`) and **Multi Game '96 (Italy)** (`multi96`). The board has a 68000 at 12 MHz and a Z80 at 4 MHz with an OKI M6295. The sound latch works in both directions, and the OKI bank is switched from the Z80 I/O port. The game has its own flip screen and video update.
- **Honey Doll** (`honeydol`). It has a 68000 and a Z80 with a YM3812 and an OKI M6295. The sound latch drives the Z80 NMI. It uses 4 and 8 bpp tiles, an xBBBBBGGGGGRRRRR palette and its own video update.
- Both run at 57.5 Hz with IRQs 4/3/2, as in MAME.

### afega.c
- **Pop's Pop's** (`popspops`) runs on the Bubble 2000 machine driver with the Guardian Storm code decryption (`init_grdnstrm`), as in MAME. The board has no sprite ROMs. The DIP switches come from MAME.

### toaplan2.c: GP9001 games
- **Power Kick (Japan)** (`pwrkick`, Sunwise SW931201-1, a medal game). It has a 68000 at 10 MHz, the GP9001 and an OKI M6295 at 16 MHz / 4 with banking. It also has:
  - battery-backed RAM (NVRAM)
  - a NEC uPD4992 RTC: BCD registers, a clock stop bit and a 1 s tick, started from the host time
  - a hopper (the `ticket.c` dispenser)
  - coin counters and lockouts
  - the three DIP banks from MAME
- **Enma Daio (Japan)** (`enmadaio`, Toaplan / Taito TP-031). It has a 68000, the GP9001, a YM2151 and an OKI M6295 with 96 banks of 256 KB (24 MB of samples). The sensor input is an analog dial.
- Both games run at 27 MHz / 4 / 432 / 262 = 59.637 Hz, as in MAME.

The code is C89 and safe on big endian. ROM sets follow MAME 0.264.

### Tested ROMs

| Set | Status | Core vs MAME 0.264 |
|---|---|---|
| `twinadv` | good | attract 4/4 shots identical, audio level 0.98 (corr 0.995) |
| `twinadvk` | good | shot identical, audio level 0.98 |
| `multi96` | good | shot identical, audio level 0.98 |
| `honeydol` | good | title and game screens identical. The puzzle pieces are random, so the attract demo and a played game drift apart after the first frames (CPU timing). Audio level 0.94 |
| `popspops` | good | frames identical while in sync, later small animation-phase offsets (±6 frames); audio level 0.91 |
| `pwrkick` | good | played game (medal in, start, kick buttons): 3/5 shots identical, the rest small timing offsets; audio level 1.00 |
| `enmadaio` | good | played game (coin, start, yes/no): 4/5 shots identical, the last one with a 2 frame offset; audio level 1.00 (corr 0.909) |

Save states pass for all five parents, both in the same session and when loaded in a new process.

### Non-regression
These runs compare master (335a9692) with this branch: 3900 frames of simulated play, compared byte by byte.

| Set | Frames | Audio |
|---|---|---|
| `snowbros` | 0 of 221 differ | identical |
| `dogyuun` | 0 of 221 differ | identical |
| `truxton2` | 0 of 221 differ | identical |
| `tdragon` | 0 of 221 differ | identical |

The change to `afega.c` only adds the new set (ports, ROMs, `GAME` line) and touches no shared code.

### Performance
This is CPU time for frames 1500 to 4500 (higher is faster). MAME 0.264 was run with `-video none -sound none`.

| Set | Core | MAME 0.264 |
|---|---|---|
| `twinadv` | 8308% | 2365% |
| `honeydol` | 5349% | 2985% |
| `popspops` | 7240% | 3730% |
| `pwrkick` | 8139% | 3095% |
| `enmadaio` | 4747% | 2793% |

### Builds
- C89 pedantic: no new warnings.
- Cross builds pass for aarch64, armhf, macOS and PowerPC (big endian).
- The metadata XML is updated.

### Changelog
These lines follow the rules of #2255:
- **New games:** Enma Daio (Japan), Honey Doll * Mature *, Pop's Pop's, Power Kick (Japan), Twin Adventure (World)
- **New Clones:** Multi Game '96 (Italy), Twin Adventure (Korea)
- **Misc:** one line per driver, credited [MAMEDev, vanni and claude]
