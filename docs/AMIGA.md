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
- `amiga/boot/boot.s` is the boot block (1024 bytes). Kickstart runs it with A1 = the trackdisk IORequest and A6 = exec.
  **One disk for both machines**: the block reads DENISEID (`$DFF07C`, low byte `$F8` on AGA) to find the chip set, takes that
  machine's entry of the table at the end of the block (disk offset, size on the disk, memory, base), does `AllocAbs` at the
  base, reads the program with `DoIO` (CMD_READ) and jumps to it. If AllocAbs fails it returns, and the Kickstart goes on.
- **The base differs by machine.** The A500 (Kickstart 1.3) takes 0x40000. The A1200 (AGA) refuses AllocAbs at 0x40000 (CI run
  52237065746: `Memory freed twice`, the program never ran; probe run 52251136553: 0x40000, 0x60000 and 0x80000 fail, 0x100000
  works). So the disk holds two programs: the A500's at 0x40000 and the A1200's at 0x100000. `make.py` has the table (`MACHINES`).
- Disk layout (`make.py`, `make_adf`): boot block (bytes 0 to 1023), directory (1024 to 2047, see below), the A500's program,
  the A1200's program, then the files. Each program is linked at its base (`amiga/boot/program.ld`, `PROGBASE` replaced by
  `make.py`): code and read-only data, then initialised data, the bss, and an 8 KB stack. `make.py` writes the disk offset, the
  file length and the memory size of each program into the table, and the checksum.
- The test disks are `bench-<part>.adf`, `view.adf`, `war-check.adf` (the war) and `campaign-test.adf`; the game is `mare-nox-amiga.adf`.
- Chip memory is not used by the bench at all (no DMA, no screen). The bench's numbers sit in the program's own data as the
  **told words**: eight marks, then `done`, the timer total, the tick count, the number count and the numbers.

## The disk: `mare-nox-amiga.adf` (`amiga/disk/`, `amiga/make.py game`)
One file for both machines, 880 KB, DD. `layout.py` says where everything is; `make.py` writes it.
- **Track 0**: bytes 0 to 1023 the boot block (`boot/boot.s`): checksum, the table of the two programs (disk offset, size on the
  disk, memory, base for the A500 and then the A1200), and the code that picks one by DENISEID (`$F8` in the low byte is AGA).
  Bytes 1024 to 5119 the **directory**: `MNX1`, the count (4 bytes), then 32 bytes a file: name (16 bytes, zero padded), disk
  offset, packed size, unpacked size, method (0 stored, 1 packed). 127 files at most. Read by the loader from byte 1024.
- Then the A500's program (0x40000), the A1200's (0x100000), then the files. Every start is a multiple of 512 bytes.
- **Sizes** (`make.py game` prints them): the two programs 296 960 bytes (the A500's 160 768 on the disk, the A1200's 136 192); the
  files 58 of them, 431 380 bytes unpacked and 160 253 bytes on the disk (pictures, parts, faces, the font, the story's scenes and
  the mission texts); 462 333 of the 901 120 bytes used in all, 61 440 kept for the sound (`SOUND_ROOM`), 438 787 bytes free for the
  unit and building pictures and whatever comes later.
- **Files** (`disk/assets.py`, from `pc/pack_story.py`, so the PC and the Amiga have the same story): `palette` (16 colours as OCS
  words `$0RGB`), `pic-00`..`pic-19` (film and story pictures: 160 x 152 dots of the 16 colours, four planes, a row 20 bytes, two
  words of width and height first), `part-NN` (count, width, height, then one byte a dot, 255 transparent), `face-NN` (4 frames of
  64 x 64), `font` (101 glyphs of 8 rows), `scenes` (the timelines and strings in both languages, as the PC reads them), `m-<name>`
  (the missions' TOML texts, Danish and English as they are written). The pictures are checked: their planes decode back to the
  story's dots (all 20).
- **Packing** (`disk/lz.py`, the packer; `disk/unpack.c`, the unpacker): a control byte below 128 gives 1 to 128 literal bytes;
  from 128 it gives a copy of 3 to 130 bytes from 1 to 65536 bytes back (two bytes, big endian, minus one). No header, no end: the
  size is in the directory. A file is stored when packing does not make it smaller.
- **Track format** (`disk/mfm.py` writes it, `disk/floppy.c` reads it): AmigaDOS: 160 tracks (cylinder t / 2, head t % 2, 0 the lower
  head), 11 sectors of 512 bytes, each sector `$4489 $4489`, then the info long (`$FF`, track, sector, sectors left), the label
  (4 longs, zero), the header checksum, the data checksum and the data; a long is coded as its odd bits then its even bits, each
  block in its own run of odd then even parts; clock bits are MFM's. A checksum is the XOR of the raw (coded) longs of its block,
  odd and even parts alike, masked with `$55555555`: the header's covers the info and the label (10 longs), the data's the 256 data
  longs. (The first version XORed the decoded values; the emulator's drive showed the rule above, the PC's tests did not.)

### The calls (`disk/loader.h`)
The game calls `nox_load_use(nox_floppy_track)` once, then:
- `int nox_file_size(const char *name, unsigned long *size)`: the unpacked size of a file.
- `int nox_file_load(const char *name, void *dest, unsigned long room, unsigned long *size)`: loads it into dest; `room` is
  the memory given (an error when the file is bigger).
Both return an error code: `NOX_LOAD_OK` 0, `NOX_LOAD_NO_FILE` 1, `NOX_LOAD_NO_ROOM` 2, `NOX_LOAD_NO_DISK` 3 (a track could not
be read after its tries), `NOX_LOAD_BAD_DISK` 4 (no directory), `NOX_LOAD_BAD_PACKED` 5. The file names are at most 15 characters.
The loader keeps the last track it read (5632 bytes), so a packed file is unpacked as it is read, with no copy of it in memory.

### The floppy (`disk/floppy_hw.c`)
No operating system: the drive is DF0 only. CIA-B's port B selects the motor (bit 7, active low), the drive (bit 3, active low),
the side (bit 2, 0 = upper head) and the step (bit 0, a pulse); CIA-A's port A reads ready (bit 5) and track 0 (bit 4). The head
goes back to track 0 when its place is not known, then to the cylinder. The read is by the disk DMA: `DSKSYNC` `$4489`, WORDSYNC
on, 0x1900 words from the first sync, polled on DSKBLK in INTREQR. A track that does not decode with all eleven sectors good is
read again, four tries in all. A read covers one turn of the track, so a sector cut at the edge of the buffer is missed; the
good sectors of the tries are kept together (`got` in `nox_floppy_decode`), so the tries add up. The motor and the select are off after each call. The interrupts and the DMA of the system must
be off first (the programs do `INTENA` and `DMACON` = `$7FFF`, as tell.c does).

### Tests
- **PC** (`disk/test/`, with sanitizers, plain C89 with -Werror): `make_floppy_test.py` writes an ADF with four files, its raw MFM and
  the sums; `floppy_test` decodes all 160 tracks (11 sectors each, the bytes equal the ADF) and rejects a damaged sector;
  `loader_test` loads the files by name (sizes, sums and bytes), reads a damaged track again, and gives NO_FILE, NO_ROOM and NO_DISK
  where they belong; `unpack_test` checks the unpacker on a packed file.
- **Amiga** (`make.py loader`, `amiga/disk/loadtest.c`, the workflow step "Run the loader in vAmiga"): `loadtest.adf` holds four
  files (`disk/testfiles.py`); the program loads each and tells its status, size and sum (high and low word) as told words 13 to
  28; `make.py check loader` compares them with the PC's, on the A500 and the A1200.
- **Result** (CI run 52276264091, commit 809f935): the loader passes on the A500 and on the A1200 (AGA): the four files load with the
  PC's sizes and sums, and the PC's tests pass (`floppy: all 160 tracks decode, equal to the ADF`, `loader: all checks pass (7 reads)`,
  `unpack: OK, 30000 bytes`). Two faults were found on the way: the checksums are the XOR of the coded longs, not of the decoded values
  (`mfm.py` and `floppy.c` now agree with the drive's rule); and one read of a track misses the sector cut at the edge of its buffer,
  so the tries keep their good sectors together (`got` in `nox_floppy_decode`).
- What the emulator does not show: the drive's real timing (the delays are generous busy loops), a disk with bad sectors, and a
  second drive. Not tested: DF1.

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
  ground, and scrolls at the edge. The counts are told words (43 the orders, 44 the clicks that chose; the checksums take 13 to 42) and are printed in D1 and
  D2 at the end. CI run 52268649156: `orders 1, clicks that chose 2` on the A500 and the A1200.
- **The 512 KB question**: the war program (`war-check.adf`) is 148 480 bytes on the disk and 220 884 bytes in memory (image, data,
  bss, 8 KB stack), linked at 0x40000. Alone in a 512 KB chip RAM it would sit at 0x40000 to 0x75ED4 and fit, but `AllocAbs` at
  0x40000 needs the operating system to leave that block free, and on 512 KB alone the Kickstart may take it. Not tested on 512 KB
  alone: the test harness gives every A500 512 KB of slow memory. The 1 MB test here is 512 KB chip plus 512 KB slow (the war loads
  no files, so it does not use the slow memory; the campaign does).
- **A1200** (run 52260028949): the war runs on the AGA with the A1200 disk at 0x100000 and its 600 checksums equal the PC's; the
  pointer and orders run to the end too (`input:` line, both machines).
- **The time readout** (fixed): it gave 0 because the test read the registers while the processor was still in the last redraw
  of the loop, not in the hold (the PC of `main`). Now the last tick is drawn, then the time is final and the processor holds at
  once. D0 is the time of the rules, D1 the orders, D2 the clicks that chose. A500: a tick takes 2414 E-clock units (3.40 ms) over
  the war's 600 ticks; A1200: 868 (1.23 ms) (run 52268649156).
- **The frame sync** (fixed): the frame waited for line 1 on `VHPOSR` alone, which has only the low 8 bits of the line, so it also
  matched line 257 and ran twice a picture. The line is 9 bits now (`VPOSR` bit 0 gives bit 8). The `view` has the same loop
  (`amiga/view/view.c`, `wait_frame`): changed the same way (9 bits, `vline()`), so a frame of the view is counted once. The
  view's numbers per frame are the work in `frame()` and are not changed by the wait; the frames a second are.
- **Ticks a second** (the goal is 10): run 52268649156, the first and last tick's pictures: A500 **7.56** (79.2 s for 599 ticks),
  A1200 **9.82** (61.0 s). The A500 does not hold 10 yet. A/B on the same code with the redraw scan every picture (run 52270308422):
  7.54 on the A500, so the scan was not the cost; the redraws of the tick and of the unit step every 8 pictures are. The war in the
  test has about 4 units a side; the 40-unit war is **not measured** yet.
- **The long war** (`war-long.adf`, `war-long.orders`, `make.py check war-long`; CI run 52300784914, A500 only): 3000 ticks,
  the 30 checksums equal the PC's (`ref.c` built with `WAR_CHECK_TICKS` 3000), and the pointer goes round the window all the
  time (no clicks, so the rules do not change). Result: `war: 3000 ticks, all checksums equal the PC's; a tick took 3296
  E-clock units, 4647 us on a 68000 at 7.09 MHz; 2999 ticks took 594.0 s of Amiga time, 5.05 ticks a second (10 is the goal)`.
  The moving pointer and the scrolls cost about a third of a tick (600 ticks with no pointer: 8.25 a second on the same A500).
  Not run on the A1200 or with a 40-unit war.
- **Redraw only what changed**: the picture scans its tiles only after a tick, a click, a move of the window or a turn of the unit
  step (fog, ground, buildings, units and selection are the only things a key holds). A picture with none of them costs a few
  dozen instructions.

## The game (step 3): title, campaign, free war (`amiga/game/`, lane amiga-campaign)
- Three disks from `make.py game`: `war-check.adf` (the war test of the section above, `-DWAR_TEST`), `campaign-test.adf`
  (`-DCAMP_TEST`: the key Help wins a war, for the test) and `mare-nox-amiga.adf` (the game). All carry the same files.
- **The files** (`disk/campaign_files.py`, `disk/assets.py`): `words` (the menus' words, English and Danish, in the order of
  `pc/words.toml`; `words_ids.h` gives `AW_*` ids), `mission-00` .. `mission-17` (the rules, the map, the words and the goal of
  each mission, as `core/missions.py` has them), `logo` and `logo-palette`, and the story (`scenes`, `pic-NN`, `palette`, `font`).
- **The data area** (`game/disk.c`): the files are loaded into slow memory at `$C00000` on the A500 (256 KB room) and into the
  chip memory at `$160000` on the A1200. The campaign's files are read once and kept.
- **The screen** (`game/screen.c`): one 320 x 256 screen, five planes; the picture (160 x 152, doubled) at the top, the text
  below. **Input** (`game/input.c`): the mouse, the buttons and the keys, read once a picture; the hand takes the pointer from it.
- **The flow** (`game/main.c`, `game/campaign.c`): the title (picture, logo, Campaign / Free war / How to play / Language), the
  sides, six missions each (won ones marked, the next one open after a win), each mission: its story, the goal page, the war
  (`core/mission.c`), the win or the defeat, the win's story; the last one of a side plays its end. Free war: the sides, the
  map, the computer's level, Start. Esc leaves a war (nothing counted).
- **Progress** is kept while the machine is on. It is not written to a disk yet.
- **The story** (`game/scene.c`): pictures, words, waits, the choices and the music call; the parts, faces and effects are not drawn.
- **Sound**: `game/sfx.c` has the three calls (tune, effect, frame) and no sound yet; the tunes are named at their places
  (`title`, `briefing`, `calm`, `battle`, `victory`, `defeat`).
- **Loading** shows stripes: a white screen with one more stripe for each file that came; a red one is a missing file, and a
  stripe that stops is the place. The A500 takes about 100 s to load everything (68000, unpacking): the stripes come at 60 s and
  90 s in CI (run 52293489526, A500 with one megabyte).
- **Memory** (`make.py`, printed by `game`): the game's program (`mare-nox-amiga.adf`) is 259 768 bytes in memory (image, bss, an
  8 KB stack), linked at `$40000`; the A500's chip memory above `$40000` is 262 144 bytes, so there are 2 376 bytes to spare. The
  build refuses a program that does not fit. Sound's chip data (about 11.5 KB) does not fit there, so it has to go to slow memory.
- **What 512 KB of chip alone lacks**: the data area. Without slow memory at `$C00000` there is nowhere for the words, the
  missions, the scenes, the logo and the title picture (102 624 bytes unpacked, plus a 12 164-byte buffer for one story picture),
  so the campaign cannot run; the war can (`war-check.adf` loads nothing).
  Every A500 test in CI has 512 KB of slow memory at `$C00000` (`look.h`, `MEM_SLOW_RAM` 512), and the one-megabyte test has no
  fast memory. The campaign runs on the one-megabyte setting and on the A1200.
- **CI** (`.github/workflows/amiga.yml`): the campaign test (`campaign.orders`, `make.py check campaign`): the title, the sides,
  Mandate's mission 1 (story, goal, war), Help wins, the win's story and the next mission's, Esc back to the missions and the
  title. The pictures are in the artifact (`test-results/amiga/campaign-*`).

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
