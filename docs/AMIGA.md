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
  `AllocAbs(memory, base)`, reads the program from the disk after the boot block with `DoIO` (CMD_READ), and jumps to base.
  If AllocAbs fails it returns, and the Kickstart goes on.
- **The base differs by machine.** The A500 (Kickstart 1.3) takes 0x40000. The A1200 (AGA) refuses AllocAbs at 0x40000 (CI run
  52237065746: `Memory freed twice`, the program never ran; probe run 52251136553: 0x40000, 0x60000 and 0x80000 fail, 0x100000
  works). So the A1200 disk is linked at **0x100000** and its boot block carries that address. `make.py` has the table
  (`MACHINES`) and writes one disk per machine: `name.adf` (A500) and `name-a1200.adf`.
- The program is linked at that base (`amiga/boot/program.ld`, `PROGBASE` replaced by `make.py`): code and read-only data, then
  initialised data, the bss, and a 16 KB stack. The image is in the disk file; `make.py` writes the file length and the memory size
  into the last eight bytes of the boot block, and the checksum.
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

### Measured (CI run 52237065746, A500 with 512 KB chip and 512 KB slow, AROS 20260820)
Every number of the bench equals the PC's. A tick is timed by CIA-A (709 379 Hz):

| part | ticks | E-clock units per tick | time per tick on a 68000 at 7.09 MHz |
|------|------:|-----------------------:|--------------------------------------:|
| fight | 300 | 11 320 | 15.96 ms |
| walk | 300 | 11 393 | 16.06 ms |
| game | 1 500 | 2 860 | 4.03 ms |

### Measured on the A1200 (CI run 52260028949, AGA, A1200 disks at 0x100000)
Every number equals the PC's. Per tick, from the same CIA timer:

| part | ticks | E-clock units per tick | time per tick on a 68000 at 7.09 MHz |
|------|------:|-----------------------:|--------------------------------------:|
| fight | 300 | 4 854 | 6.84 ms |
| walk | 300 | 5 043 | 7.11 ms |
| game | 1 500 | 1 127 | 1.59 ms |

The A500 figures above are the same in run 52260028949 as in run 52237065746 (the A500 is 2.3 times slower per tick on the fight
and walk parts). Against the goal of 10 ticks a second, the fight and walk parts are fast enough on both machines by this count. The war's own time readout
is read in the hold now (see the war below).

## The war (steps 1 and 2): `amiga/game/`
- `war.c` shows the war on 320 x 256 with a 20 x 16 tile window over the map, the rules run in the main loop (one tick every
  five frames), the window moves at the screen's edge (`hand.c`), and the pointer is a hardware sprite. Tiles are redrawn only
  when their key changed (fog, ground, building, unit, selection).
- The **checksums**: 600 ticks, the checksum of the rules every 100 ticks, equal to the PC's (`ref.c`, a host build of the same
  core and `setup.c`). The test checks each one as a told word, so a mismatch stops the run with its number.
- CI run 52237065746: `war: 600 ticks, all checksums equal the PC's` on the A500 and on the A500 with one megabyte.
- Step 2 (the pointer, clicks, orders, the edge scroll): `war-input.orders` waits for tick 183, when the computer's first unit
  of slot 0 stands on tile (7, 7) (the PC's run; the rules are the same on both), clicks it, orders it to tile (12, 9), clicks the
  ground, and scrolls at the edge. The counts are told words (19 the orders, 20 the clicks that chose) and are printed in D1 and
  D2 at the end. CI run 52268649156: `orders 1, clicks that chose 2` on the A500 and the A1200.
- **The 512 KB question**: the program is 146 432 bytes on the disk and 226 584 bytes in memory (image, data, bss, 16 KB stack),
  linked at 0x40000. Alone in a 512 KB chip RAM it would sit at 0x40000 to 0x77A58 and fit, but `AllocAbs` at 0x40000 needs
  the operating system to leave that block free, and on 512 KB alone the Kickstart may take it. Not tested on 512 KB alone.
  The 1 MB test here is 512 KB chip plus 512 KB slow (the slow memory is not used by the program).
- **A1200** (run 52260028949): the war runs on the AGA with the A1200 disk at 0x100000 and its 600 checksums equal the PC's; the
  pointer and orders run to the end too (`input:` line, both machines).
- **The time readout** (fixed): it gave 0 because the test read the registers while the processor was still in the last redraw
  of the loop, not in the hold (the PC of `main`). Now the last tick is drawn, then the time is final and the processor holds at
  once. D0 is the time of the rules, D1 the orders, D2 the clicks that chose. A500: a tick takes 2414 E-clock units (3.40 ms) over
  the war's 600 ticks; A1200: 868 (1.23 ms) (run 52268649156).
- **The frame sync** (fixed): the frame waited for line 1 on `VHPOSR` alone, which has only the low 8 bits of the line, so it also
  matched line 257 and ran twice a picture. The line is 9 bits now (`VPOSR` bit 0 gives bit 8). The `view` has the same loop
  (`amiga/view/view.c`, `wait_frame`): not changed here.
- **Ticks a second** (the goal is 10): run 52268649156, the first and last tick's pictures: A500 **7.56** (79.2 s for 599 ticks),
  A1200 **9.82** (61.0 s). The A500 does not hold 10 yet. A/B on the same code with the redraw scan every picture (run 52270308422):
  7.54 on the A500, so the scan was not the cost; the redraws of the tick and of the unit step every 8 pictures are. The war in the
  test has about 4 units a side; the 40-unit war is **not measured** yet.
- **Redraw only what changed**: the picture scans its tiles only after a tick, a click, a move of the window or a turn of the unit
  step (fog, ground, buildings, units and selection are the only things a key holds). A picture with none of them costs a few
  dozen instructions.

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
- **Memory**: the program is at the machine's base (0x40000 on the A500, 0x100000 on the A1200) with its screen (51 200 bytes), copper, units and the map. The image is 15 KB on the disk and 87 KB
  in memory with the stack; all in chip memory, as the blitter and the copper need.
- **Counts** in the test: after 600 frames the view writes told word 8 (1 = done) and holds, with D0 frames, D1 all work, D2 the
  camera redraws, D3 camera moves and D4 the units, in CIA counts. `make.py check view` turns them into milliseconds per frame on a
  68000 at 7.09 MHz. The test waits for word 8, not for a fixed number of pictures: a frame takes longer than one field (20 ms).
- **Told marks**: the view writes the eight marks of the bench's table at the start (`told`, global and volatile, so the stores are
  kept; a static array that is never read lost them and the test waited 20 minutes). The orders wait for them before the pictures.
- **DMA**: the blitter's DMA is switched on before the first blit. Before, `draw_all` ran with DMA off and `blit_wait` spun for ever.
- **Pictures in the test**: day (at least 20 colours), night (12: the band is 16 on the A1200), held (20), counts (the registers).

### Measured (CI run 52260028949, A500 and A1200)
- A500: `view: 600 frames, a frame took 22.61 ms of work on a 68000 at 7.09 MHz (units 10.90 ms, camera moves 100: 54.97 ms each)`.
- A1200: `view: 600 frames, a frame took 15.42 ms of work on a 68000 at 7.09 MHz (units 4.84 ms, camera moves 100: 58.73 ms each)`.
  Its pictures had 38 (day), 16 (night) and 40 (held) colours.
- A frame needs 22.6 ms of work on the A500 and 15.4 ms on the A1200, both more than or near one field (20 ms), so the view does not
  hold 50 frames a second. Most of the work is the 80 units: a restore and a redraw of five blits each, every frame.
