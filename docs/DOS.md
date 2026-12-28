# DOS

The rules core (C89, `core/`) runs as a 32-bit DOS program and draws. Lane: `dos/` and `.github/workflows/dos.yml`.

## Toolchain (chosen)
- **Open Watcom v2** (C compiler `wcc386`, linker `wlink`, driver `wcl386`), host Linux on GitHub Actions and Windows on the PC.
  Snapshot tar of the Current-build release, pinned by sha256 in `dos.yml` (`OW_SHA256`). When the release moves, the check fails: bump the line on purpose.
- **DOS/32A** extender (`-l=dos32a`), flat 32-bit code, `-4r` (486 instructions, no later ones).
- Not chosen: DJGPP (its start-up stub CWSDPMI and parts of its library are GPL, more to explain for a sold program).

## Licences of what ends up in a program
- Our code (`core/`, `dos/`): the repository's licences, MIT or Apache-2.0.
- The C library code the linker takes from Open Watcom: Sybase Open Watcom Public Licence 1.0 (`license.txt` of the snapshot).
  The licence is written for commercial use too, but it asks that the Covered Code's source be available with the program (the OW source is public on GitHub).
  Not checked by a lawyer: read its section 3 before a sale.
- The DOS/32A stub: BSD-style licence (Narech K., `binw/license.d32`). Keep its notice, print "This product uses DOS/32 Advanced DOS Extender technology.",
  and do not call a product "DOS/32A".

## Build and run
- `WATCOM_ROOT=<snapshot folder> python dos/build.py bench`: DOS programs `dos/built/bench0.exe` (PART 0, fight), `bench1.exe` (walk), `bench2.exe` (game),
  and the same bench built for the host (`host0..2`) by clang or gcc with `-std=c89 -pedantic -Werror`.
- `python dos/run.py bench`: each DOS program in DOSBox-X 2024.03 (Ubuntu `dosbox-x`, under `xvfb-run`), no sound (`nosound`), `cputype=486`, `cycles=fixed 3000`.
  Its text goes to a file (DOS redirection). Every line but the last must equal the host's line. The last line is the time.
- CI: `.github/workflows/dos.yml`, Ubuntu 24.04, on push when `dos/`, `core/` or the workflow change.

## Memory
- The core is static: about 13 KB of state (see `core/README.md`), code and data in the EXE. The DOS/32A start-up takes what DPMI gives.
- `dos/built/bench*.exe` sizes (Watcom, 2026-12-28, this PC): bench0 79 444 bytes, bench1 79 436, bench2 75 248 (with the timing wrapper and the DOS C library).

## What is measured
- Checksums: the text of each part (every `T` line and the `units` line) is compared with the host build's. This is the same test as `core/test/run.py` makes on the PC, now on DOS.
- Time: `dos ms` of the three parts in DOSBox-X, divided by the ticks. **This is not a 486 time.** DOSBox-X runs fixed cycles; the number says only that the code runs.
  A real figure needs a 486 (the MiSTer 486 cores, or a real machine). The DOS clock is about 18 ticks a second: a short run is only good to about 55 ms.

## Not yet
- Step 2, `dos/view`: mode 13h, 16 x 16 tiles from `art/palette.json`, night, buildings, mouse, scrolling, the trial battle, the 35 pictures a second on a 486
  (bytes written a picture, and how it is judged), the picture taken from video memory in CI.
- Sound off for now.
