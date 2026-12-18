# Title

IGS PGM2: Oriental Legend 2, Knights of Valour 2 New Legend, DoDonPachi Dai-Ou-Jou Tamashii, Knights of Valour 3, KOF '98 Ultimate Match HERO

# Description

Adds the IGS PGM2 driver from current MAME (`pgm2.cpp`), as proposed in #2246. All five games boot from their internal ROM, run with sound and match MAME 0.264 in attract mode and in play.

Rebased on the MAME 0.95 memory system and CPU interface (#2247): the driver uses address maps, `memory_set_bankptr` and `memory_install_read32_handler`, and the new CPU type has its own `get_info`.

AI-assisted contribution (Claude), following the project rules: C89, no new warnings, one commit.

## New sets (21)

| Parent | Game | Clones |
|---|---|---|
| `orleg2` | Oriental Legend 2 (V104, Oversea) | `orleg2_103`, `orleg2_101`, `orleg2_104cn`, `orleg2_103cn`, `orleg2_101cn`, `orleg2_104jp`, `orleg2_103jp`, `orleg2_101jp` |
| `kov2nl` | Knights of Valour 2 New Legend (V302, Oversea) | `kov2nl_301`, `kov2nl_300`, `kov2nl_302cn`, `kov2nl_301cn`, `kov2nl_300cn` |
| `ddpdojt` | DoDonPachi Dai-Ou-Jou Tamashii (V201, China) | |
| `kov3` | Knights of Valour 3 (V104, China) | `kov3_102`, `kov3_101`, `kov3_100` |
| `kof98umh` | The King of Fighters '98: Ultimate Match HERO (China, V100) | |

Set names and ROMs are those of MAME 0.264 (`-verifyroms` reports all five parents as good).

## What changes

- **`cpu/arm7`**: new CPU type `ARM946ES` (ARMv5TE) for the IGS036, in the existing core as agreed in #2246. `arm946es_get_info` is the ARM7 one with its own init, reset and name.
  - Added: `BLX` (ARM and Thumb), loads of the PC that switch between ARM and Thumb, CP15, the two tightly coupled memories.
  - Fixed: the v5 DSP multiplies that were already in the core (sign extension, PC not advanced, a variable name that only compiled because of a macro). These encodings are undefined on the ARM7TDMI, so no existing game uses them.
  - Cycle counts of current MAME for the new CPU type only. The ARM7TDMI of the PGM games keeps its timing.
  - Opcode fetch straight from memory for the new CPU type only.
  - For both CPU types: the exception check after each instruction is skipped when no exception is pending (same behaviour, less work).
- **`sound/ymz770.c`**: YMZ774 (16 channels, sequencers, stereo, 44100 Hz) next to the YMZ770 of the CV1000. The YMZ770 path is not changed.
- **`machine/igs036crypt.c`** (new): decryption of the external program, table driven.
- **`drivers/pgm2.c`** (new): driver and video, Atmel AIC, MCU simulation with the IC cards, the KOV3 program module. Address maps in the MAME 0.95 format.
- `CHANGELOG.md`, `metadata/mame2003-plus.xml`, `Makefile.common`, `driver.c`, `cpuintrf`.

Not in this PR: `Makefile.split` / `driver_split.c` are not updated.

## Notes on the driver

- **IC cards**: one card per player, created from the blank card of the romset and kept in the NVRAM file. A driver switch, "IC Cards", inserts or removes them; the default is "Not inserted", like MAME without a card image.
- **Memory**: `kof98umh` only populates two of the four 128MB banks of sprite colour data. They are loaded one after the other (256MB instead of 512MB) and the sprite code maps the addresses. Its board has no background ROMs, so that region is a single blank tile.
- **Save states** are supported. The external program is decrypted in place and rebuilt after loading a state.

## Tests against MAME 0.264

Frames compared pixel by pixel at fixed points, audio by correlation over the whole run. "Play" is a scripted run: coin, start, then buttons and directions.

| Game | Attract: identical frames | Attract: audio | Play: identical frames | Play: audio |
|---|---|---|---|---|
| `orleg2` | 5 of 7 | 0.999 | 6 of 6 | 0.999 |
| `kov2nl` | 3 of 4 | 0.999 | 4 of 6 | 0.999 |
| `ddpdojt` | 3 of 4 | 1.000 | 2 of 6 | 0.999 |
| `kov3` | 3 of 4 | 0.999 | 6 of 6 | 0.999 |
| `kof98umh` | 5 of 5 | 1.000 | 6 of 6 | 1.000 |

The frames that are not identical were looked at one by one: they are one frame out of phase with MAME (shadows that are drawn every other frame, a fade, scrolling clouds, a scripted input that lands one frame later), not drawing errors.

Also checked:

- With the IC cards inserted, play matches MAME run with four card images: `kov3` 6 of 6 frames, `kov2nl` 4 of 6, audio 1.000 and 0.999.
- All the clones of `orleg2` and `kov3` and one China set of `kov2nl` boot.
- Save states during play, loaded in the same session and from a new process: pass on all five games.
- After the rebase, all five games give the same output as before it: 221 frames and the audio of a 3900-frame play run, byte for byte.

## Non-regression tests

Same scripted run (3000 frames, coin, start, buttons) on this branch and on master `d2231edb`; frames and audio compared byte by byte.

| Game | What it covers | Frames | Audio |
|---|---|---|---|
| `ddp2` | ARM7 of the PGM games | identical | identical |
| `kov2` | ARM7 of the PGM games | identical | identical |
| `martmast` | ARM7 of the PGM games | identical | identical |
| `dmnfrnt` | ARM7 of the PGM games | identical | identical |
| `mushisam` | YMZ770 (CV1000), SH-3 | identical | identical |
| `gunbird2` | SH-2 (CPU list after the new entry) | identical | identical |
| `vamphalf` | Hyperstone | identical | identical |
| `vf2` | i960 and the Model 2 DSPs | identical | identical |

One thing to know: save states of `ddp2` and `kov2` made with master crash when loaded by this build, while each build loads its own. This comes from the core, not from this change: the states hold the addresses of the timer callbacks, which move whenever code is added. The two state files differ only in those bytes and in the clock.

## Performance

x86-64, 2 cores, unthrottled, frames 1500-4500 of attract mode (loading time excluded), CPU time, best of 2 alternated runs. MAME 0.264 with `-video none -sound none`.

| Game | This PR (% of real time) | MAME 0.264 | Ratio |
|---|---|---|---|
| `orleg2` | 1815% | 1036% | 1.75x |
| `kov2nl` | 3410% | 2061% | 1.65x |
| `ddpdojt` | 1627% | 1017% | 1.60x |
| `kov3` | 2363% | 1390% | 1.70x |
| `kof98umh` | 2697% | 1431% | 1.88x |

The same runs on the version of this PR before the rebase give the same speed within the noise of the machine (between 1% and 6%).

Peak memory: `orleg2` 226 MB, `kov3` 422 MB, `kof98umh` 636 MB.

No numbers on ARM devices yet.

## Builds

- gcc, full build: no new warnings.
- `-std=c89 -pedantic` on the four main files: no warnings from them.
- `-std=gnu89`: the touched files compile.
- Cross-compiled (touched files only): aarch64 Linux, ARM hard-float Linux, x86-64 and arm64 macOS, PowerPC 64 big endian (`-DMSB_FIRST`): no errors.

## Not tested

- MSVC builds.
- Running on a big endian host (compiled only).
- The "IC Cards" switch from the RetroArch menu (tested by forcing it in the code).
- ARM devices.

Closes #2246
