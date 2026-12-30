# DOS

The rules core (C89, `core/`) runs as a 32-bit DOS program and draws. Lane: `dos/` and `.github/workflows/dos.yml`.

## Toolchain (chosen)
- **Open Watcom v2** (C compiler `wcc386`, linker `wlink`, driver `wcl386`), host Linux on GitHub Actions and Windows on the PC.
  Snapshot tar of the dated release 2026-12-05-Build (not the moving Current-build), pinned by sha256 in `dos.yml` (`OW_SHA256`). When a release changes, the check fails: bump the line on purpose.
- **DOS/32A** extender (`-l=dos32a`), flat 32-bit code, `-4r` (486 instructions, no later ones).
- Not chosen: DJGPP (its start-up stub CWSDPMI and parts of its library are GPL, more to explain for a sold program).

## Licences of what ends up in a program
- Our code (`core/`, `dos/`): the repository's licences, MIT or Apache-2.0.
- The C library code the linker takes from Open Watcom: Sybase Open Watcom Public Licence 1.0 (`license.txt` of the snapshot).
  The licence is written for commercial use too, but it asks that the Covered Code's source be available with the program (the OW source is public on GitHub).
  Not checked by a lawyer: read its section 3 before a sale.
- The DOS/32A stub: BSD-style licence (Narech K., `binw/license.d32`). Keep its notice, print "This product uses DOS/32 Advanced DOS Extender technology.",
  and do not call a product "DOS/32A".
- The texts of both are in `dos/licences/` (`OPEN-WATCOM-LICENSE.txt`, `DOS32A-LICENSE.txt`). `dos/build.py` puts them in the zip's
  `licences/` folder, under 8.3 names (`WATCOM.TXT`, `DOS32A.TXT`, and the repository's `MIT.TXT` and `APACHE.TXT`), and stops without
  them; the release check (`release.yml`) fails when the zip has no licences.

## Build and run
- `WATCOM_ROOT=<snapshot folder> python dos/build.py bench`: DOS programs `dos/built/bench0.exe` (PART 0, fight), `bench1.exe` (walk), `bench2.exe` (game),
  and the same bench built for the host (`host0..2`) by clang or gcc with `-std=c89 -pedantic -Werror`.
- `python dos/run.py bench`: each DOS program in DOSBox-X 2024.03 (Ubuntu `dosbox-x`, under `xvfb-run`), no sound (`nosound`), `cputype=486`, `cycles=fixed 3000`.
  Its text goes to a file (DOS redirection). Every line but the last must equal the host's line. The last line is the time.

## Memory
- The core is static: about 13 KB of state (see `core/README.md`), code and data in the EXE. The DOS/32A start-up takes what DPMI gives.
- `MARENOX.DAT` is read whole into memory by `pak_start` (601 936 bytes in the build of 2026-12-28: 67 files; the CI run below had 608 840 bytes, another build). The pictures and the tunes are in it. The size of the current build is what `pc/pack.py` writes now; it has not been measured for this text.
- The figures of `MARENOX.MAP` (Watcom map, CI run 52228284581, the whole game): code `_TEXT` 112 095 bytes; `DGROUP` 861 104 bytes
  (`_BSS` 748 486, constants about 45 KB, stack 65 536). With the data file of that run (608 840 bytes) that is about 1.6 MB, plus the DOS/32A
  runtime. So the plan of at most 4 MB holds on paper. It has not been measured while the program runs, neither in DOSBox-X nor on a 486.
- `dos/built/bench*.exe` sizes (Watcom, 2026-12-28, this PC): bench0 79 444 bytes, bench1 79 436, bench2 75 248 (with the timing wrapper and the DOS C library).

## What is measured
- Checksums: the text of each part (every `T` line and the `units` line) is compared with the host build's. This is the same test as `core/test/run.py` makes on the PC, now on DOS.
- Time: `dos ms` of the three parts in DOSBox-X, divided by the ticks. **This is not a 486 time.** DOSBox-X runs fixed cycles; the number says only that the code runs.
  A real figure needs a 486 (the MiSTer 486 cores, or a real machine). The DOS clock is about 18 ticks a second: a short run is only good to about 55 ms.

## The platform: `dos/dos.c` (the contract of `pc/pc.h`)
- **Picture**: VGA mode 13h. `plat_frame` waits for the vertical retrace (polling port 3DA, bounded so a bad card cannot hang), then copies `scr` whole
  (64 000 bytes, `memcpy`) to 0xA0000, then reads the input. Only a whole copy is made: a copy of the changed rows only is not built, so it is not measured.
- **Palette**: `plat_palette` writes the DAC (ports 0x3C8, 0x3C9) with 6-bit values (`v >> 2`) and keeps the 8-bit values for the PNG files.
- **Mouse**: int 33h. The driver's range is set to 0..319 x 0..199, so the position is in picture dots; its speed is the driver's own (no mickey scaling).
  The driver's pointer is hidden: `hand.c` draws the pointer.
- **Keyboard**: own interrupt on IRQ 1, the scan codes of set 1 (US positions; Danish letters are at the same places, the game uses no others). Keys are
  written to `in.held` by the interrupt; the presses since the last picture are copied under `cli`. E0 prefixes are ignored: the arrows work from the
  keypad too. Not tested in CI (no keys there): it is for the MiSTer and a real 486.
- **Clock**: timer 0 at 200 Hz (divisor 5966), the interrupt adds 5 ms; every 11th interrupt chains to the BIOS handler, so the BIOS clock still runs
  (18.2 a second). `plat_end` puts back the divisor 0 and the old vectors.
- **Sound**: Sound Blaster from `BLASTER` (A, I, D; the 8 bit DMA channel 0..3 only), DSP 2.x and up. 8 bit mono, auto-init DMA, two blocks of 512
  bytes in one 64 KB page; the card's interrupt fills the block that has just played through `snd_mix`. DSP 4.x and up is set to 11 025 exactly
  (`0x41`); the older cards take the nearest time constant, 10 989 Hz, and `snd_start` gets that rate. No card, or `-mute`: silent, `snd_start(11025)`
  still called so that `snd.c` has its state. `plat_sound(0)` stops the mixing while `snd.c` changes its state (the interrupt cannot be in the
  middle of `snd_mix` then: one processor, and it does not mix while the flag is set).
- **Memory and locks**: static arrays only (the only allocation is `pak_start`'s, as in `base.c`). DOS/32A does not page: linear addresses are physical,
  so VGA and the DMA buffer need no DPMI locking. The interrupt code touches the program's own data only and calls `snd_mix`, which uses the stack the
  program has; nothing in it calls DOS.
- **Exit**: `atexit` puts back everything (sound card reset and its interrupt masks, keyboard, timer, mouse pointer and range, mode 3). `plat_end` is safe to call twice.
- **Options**: `-mute`; `-script FILE` (pc/head.c's script line for line; the pictures are read from video memory and written as PNG with the same
  encoder as `head.c`; the clock is fake, 20 ms a picture; no timer, keyboard or mouse interrupts); `-bench N` (N pictures without the retrace wait,
  then `dos bench pictures N ms T a picture X.Y ms`; the time covers the program's drawing too, and runs on the real clock).

## Building the game and the data
- `WATCOM_ROOT=<snapshot> python dos/build.py game`: runs `pc/words.py` and `pc/pack.py` (both need numpy and Pillow), then compiles `core/` (with
  `-DNOX_MISSIONS`), `pc/base.c`, the parts of `pc/` (`view hand snd story game`) and `dos/dos.c`: the whole game, no stand-in. Output:
  `dos/built/MARENOX.EXE`, `MARENOX.DAT`, `marenox-dos.zip`, and `MARENOX.MAP` (the Watcom map: the segments, see Memory).
- Timing in CI: the picture script took about 15 minutes in DOSBox-X (run 52228284581; `cycles=max`, the pictures do not depend on it).
- `python dos/run.py game`: plays `dos/picture.txt` (`MARENOX.EXE -mute -script SCRIPT.TXT`) in DOSBox-X and compares `P1.PNG` .. `P5.PNG`
  with the pictures of `pc/built/head-alone` (the host's headless build of the whole game, `NOX_REF` to choose another) played with the same script
  in its own folder: width, height, palette and dots must be equal. Both runs start from the same save file (`lang 0`, `intro 1`, English).
  The script: the title menu; a free war, Quorum against the Mandate, Start; the war menu given up (the defeat summary); Go on, Back to
  the title; campaign, the sides; mission 1 (its briefing). Then `MARENOX.EXE -bench 20` prints the time of a picture (20 pictures: the
  emulator is slow on the game, see the next lines).
- CI: `.github/workflows/dos.yml` (one job, Ubuntu 24.04): Open Watcom from the pinned snapshot, the bench (as above), the game, the host reference
  (`CC=gcc python3 pc/build.py head`), `dos/run.py game`. Runs on push or pull request when `dos/`, `core/`, `pc/`, `art/`, `tools/`, `rules/`,
  `scenes/`, `music/` or the workflow change (not `web/` nor `c64/`). One run at a time per branch, and a run past its build is never cancelled.
  Artifacts: the EXE, the zip, the map, the TXT logs, the pictures.

## MiSTer ao486: the zip
`dos/built/marenox-dos.zip` holds `MARENOX.EXE`, `MARENOX.DAT` and `README.TXT` (8.3 names), and four licence texts in `licences/`,
all with 8.3 names: `WATCOM.TXT` (Open Watcom), `DOS32A.TXT` (DOS/32A), `MIT.TXT` and `APACHE.TXT` (the repository's own). The texts are
the same as the long-named files (see Licences above); `dos/README.TXT` names the four. A zip is enough (no image is made):
1. Unzip it into a folder of the MiSTer's SD card that the ao486 core can use as a hard disk image: copy the files into a FAT image of 64 MB or more
   (`mkfs.fat`, `mcopy -i image.img MARENOX.* ::`), or into a DOS boot disk made with FreeDOS, whichever the core's manual names.
2. Boot the core, `cd` to the folder, run `MARENOX`. Use `MARENOX -bench 300` to time a picture on the real 486 (see below).
The image is not in the repository.

**On the MiSTer (29 December 2026).** The public ao486 core, booted from a FreeDOS floppy with our own 32 MB disk image: the title,
the language, the intro story, the free war and mission 1 run, with the pointer moved by a script. `MARENOX -bench 300` said
`pictures 300 ms 3500 a picture 11.6 ms` (one run; the core's clock was not read). Not tried there: a real mouse (no driver was
loaded: `mouse none`), a Sound Blaster (`sound none`), the keys by hand, the memory in use.
- The zip alone is not a boot disk: with a hard disk image in the core, the core starts that image first, so the floppy must be
  mounted and booted from the core's menu before the power-up.
- Without a mouse driver the program still starts and prints `mouse none` (`dos/dos.c`); the README asks for int 33h. Try both by hand.

## Judging speed
- The budget (`docs/PC.md`): 25 pictures a second is 40 ms a picture, the wish of 35 is 28.6 ms. `-bench N` prints the mean.
- DOSBox-X with `cycles=fixed 3000` is **not** a 486: the number is a regression signal between two commits, nothing more. Nothing here is calibrated
  to a DX2-66.
- The 486 number is the ao486 core on the MiSTer (a 486 core, measured with `MARENOX -bench 300`), with the clock the core runs at written next to the
  figure. A figure over 40 ms a picture with the bench (which has no units) fails 25 pictures a second; under 28.6 passes 35.

## Watcom refusals (kept here for the part owners)
- Two found and fixed on the first CI run (run 52220605456): `union REGS` is `DWORDREGS` in 32-bit mode (`r.x.eax`, not `r.x.ax`), and the game build
  needs `-i=pc` because `pc/test/*.c` say `#include "pc.h"` (clang finds it with `-I pc`). Both are in `dos/dos.c` and `dos/build.py` now.
- Since then Watcom (`-w3`) prints no warning for `dos/dos.c`, `pc/base.c`, `pc/test/ground.c`, `pc/test/quiet.c` or the core (run 52220852833).
  The file `pc/test/quiet.c` (coordinator's) has no `#include` trouble now.

## Not measured, not done
- The dirty-rows copy: not built; the whole copy is what runs. A measurement would be a 486 run (ao486), not DOSBox-X.
- The keyboard, the mouse and the Sound Blaster IRQ on real hardware: CI runs the script (no keys, mouse off, sound only as DOSBox-X offers it). The
  bench exercises the timer, the keyboard and mouse handlers' installation, and the sound card if DOSBox-X offers one; their behaviour on a 486 is open.
- The script's `sound` lines make no file under DOS (they are skipped with a message).
- The game's pictures under DOS are checked by CI against the host's `pc/build.py head` (see above). Green in run 52231706120 (2026-12-28):
  the five pictures equal the host's dot for dot and colour for colour; the bench in DOSBox-X (fixed 3000 cycles, 20 pictures, Sound Blaster
  found there) gave 149.5 ms a picture. That number is for DOSBox-X, not a 486.
