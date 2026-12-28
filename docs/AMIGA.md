# The Amiga

The rules core (C89 in `core/`) on an Amiga without its operating system: a bootable disk for the A500 (Kickstart 1.3, 512 KB)
and the A1200. The lane is `amiga/` and `.github/workflows/amiga.yml`. Nothing here ships a Kickstart; the test uses AROS, a
free ROM, fetched on GitHub Actions only.

## Toolchain
- **GCC 15.1 for m68k-amiga-elf, built by vscode-amiga-debug 1.8.2**, `-m68000 -Os -ffreestanding`. It is the one rust-amiga and
  AdventureBevy use; here it is already on the PC (`~/.cargo/amiga/gcc/bin`), and CI takes it from the same `.vsix` (sha256 pinned).
  Why this and not the others: bebbo's `amigagcc` is for AmigaOS with a C library, and this program needs none; rust-amiga's LLVM
  path makes wrong 68k code today (its README); vbcc would be one more tool to fetch. The toolchain has **no libgcc**, so
  `amiga/boot/rt.c` gives the 32-bit helpers the core calls (`__modsi3` and the rest), written with shifts.
- The core is compiled with the same flags as the PC test: `-std=c89 -Wall -Wextra -pedantic -Werror`. It compiles on the 68000.

## Boot and memory
- `amiga/boot/boot.s` is the boot block (1024 bytes). Kickstart runs it with A1 = the trackdisk IORequest and A6 = exec. It does
  `AllocAbs(memory, 0x40000)`, reads the program from the disk after the boot block with `DoIO` (CMD_READ), and jumps to 0x40000.
  If AllocAbs fails it returns, and the Kickstart goes on. Nothing depends on the machine model.
- The program is linked at **0x40000** (`amiga/boot/program.ld`): code and read-only data, then initialised data, the bss, and a
  16 KB stack. The image is in the disk file; `make.py` writes the file length and the memory size into the last eight bytes of
  the boot block, and the checksum.
- Chip memory is not used by the bench at all (no DMA, no screen). The bench's numbers sit in the program's own data as the
  **told words**: eight marks, then `done`, the timer total, the tick count, the number count and the numbers.

## The bench (step 1)
`amiga/bench/main.c` includes `core/test/bench.c` unchanged. Its `printf` becomes `tell_printf` (numbers into the told words) and its
`nox_tick` becomes `amiga_tick`, which counts CIA-A timer A (E-clock, 709 379 Hz on PAL) around each tick. Before the bench the
program switches off interrupts and DMA (`INTENA`, `DMACON` = `$7FFF`), so that the operating system takes no time.
Timer A wraps every 92 ms, so timer B counts its wraps (CRB input = timer A underflows) and a tick is timed as 32 bits; a tick
longer than 92 ms was miscounted before.

Findings from CI (all on the A500, the fight bench):
- Run 52218094259: `told 8 1 3000` waited 60 s of Amiga time (the test counts pictures, 50 a second). Not the cause: the bench had not
  been seen to finish in that time.
- Run 52219864450, with the wait at 60 000 pictures: still no end after 1208 s of Amiga time (125 s on the PC's clock).
- Run 52222932126, a probe (`probe-fight.orders`: the processor's place in pictures and a watch of 500 pictures): the processor
  was in `tell_hold`, the loop after `bench_main` returns, so the bench had finished. The test read the marks at 0x2eea, a copy the
  system's disk buffers kept of the disk's bytes; the real table (`told`) is at 0x45904. The marks are now written at run time by
  `tell_start` (commit e133dbe), so no copy on the disk matches. Not yet run in CI.
The orders wait for the table (`told 0 19069`) before they start, and then up to 60 000 pictures for the end.

### Measured
Not yet with the fix. Before it: the bench ran to its end on the A500 (probe) and the test could not see it.

## The picture (step 2): `amiga/view/`
- **Pictures** (`convert.py`, PC side): every 2 x 2 block of a fine tile has one colour, so the top left dot is the block's colour and
  the half is exact. Checked: all blocks uniform, every colour on the palette (distance 0), and the planes decode back to the halved art
  for all 1536 dots of the six grounds. Ground sheets are sheets of 32 x 32 tiles (`docs/GROUND.md`); the demo takes tile 0 of
  dust, sand, dark, rock, rim and ice. Boulder, scorch and wall are overlays with transparent parts, so the demo leaves them out.
  Units: column 0 of the 160 x 128 unit sheets, move a and move b, halved to 16 x 16, 18 sheets (quorum, mandate, remnant).
- **Screen**: 320 x 256, lowres, 5 planes, 32 colours in OCS (12 bits). Each plane is 40 bytes a line, planes one after the other,
  so the blitter's modulo is 38 after one word. Single buffer: a unit may be seen half drawn (no double buffer yet).
- **Tiles and units by the blitter**: a tile is one word wide, 16 lines, one blit a plane (`A` to `D`, `$09F0`). A unit is the cookie
  cut, five blits a unit (`$0FCA`: D = A and B or not A and C, A the mask, B the dots, C and D the screen). Units stand on tiles.
  Each frame: restore the cells of last frame's units from the ground, move (every 8 frames), draw. When the camera moves (every 6 frames,
  one tile) the screen is drawn again from the map, 320 cells, five blits each.
- **Night**: the copper switches the 32 colours to a half-bright set between two waits; the band is 102 lines and rises two lines a
  frame. The waits are the only copper words that change. Limit: the copper's wait is 8 bits, so lines beyond 255 (the last 44) do not
  change colour.
- **Memory**: the program is at 0x40000 with its screen (51 200 bytes), copper, units and the map. The image is 15 KB on the disk and 87 KB
  in memory with the stack; all in chip memory, as the blitter and the copper need.
- **Counts** in the test: the view holds after 600 frames and leaves D0 frames, D1 all work, D2 the camera redraws, D3 camera moves and
  D4 the units, in CIA counts; `make.py check view` turns them into milliseconds per frame on a 68000 at 7.09 MHz.

### Measured
Not yet. The view has not been run on an emulated Amiga; on this PC it builds with `-Werror` and its data is checked as above.
The run and its counts come from the CI job `amiga` (A500 and A1200, pictures with at least 20 colours).
