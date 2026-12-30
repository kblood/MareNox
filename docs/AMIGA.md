# The Amiga

The game boots from DF0 on an A500 with 512 KB of chip RAM and 512 KB of slow RAM at `$C00000`, or on an A1200.
The player disk also has a fallback layout for AGA with 1 MB of chip RAM. An A500 with 512 KB alone shows the memory
requirement in English and Danish. GitHub Actions uses free AROS ROMs for the
emulator tests. The disk contains no ROM.

## Toolchain
- **GCC 15.1 for m68k-amiga-elf, built by vscode-amiga-debug 1.8.2**, `-m68000 -Os -ffreestanding`. It is the one rust-amiga and
  AdventureBevy use; CI takes it from the `.vsix` (sha256 pinned).
  Why this and not the others: bebbo's `amigagcc` is for AmigaOS with a C library, and this program needs none; rust-amiga's LLVM
  path makes wrong 68k code today (its README); vbcc would be one more tool to fetch. The toolchain has **no libgcc**, so
  `amiga/boot/rt.c` gives the 32-bit helpers the core calls (`__modsi3` and the rest), written with shifts.
- The core is compiled with the same flags as the PC test: `-std=c89 -Wall -Wextra -pedantic -Werror`. It compiles on the 68000.

## Boot and memory

`amiga/boot/boot.s` is the 1024-byte boot block. It uses DENISEID (`$DFF07C`) to pick the A500 or A1200 entries. Each part's
entry gives its disk offset, padded length, RAM size, address, the address its packed bytes are read to, and its unpacked end.

| Machine | Chip data | Code, constants, BSS and stack | File buffers |
| --- | --- | --- | --- |
| A500 | `$040000` | `$C48000` | `$C10000–$C47FFF` |
| A1200 | `$100000` | `$138000` | `$170000–$1A7FFF` |
| AGA with 1 MB | `$050000` | `$088000` | `$0BC000–$0F3FFF` |

Both program parts use the same disk packing as the files (`disk/lz.py`) so the start reads less. The units' and the buildings' pictures (128 KB, 56 KB packed) are not in the program but in four files, `art-*`
(`WAR_ART_FILES`): `war_art()` reads them into their room in chip memory while the briefing stands, or at the first war. With
them in the program the title came at 26.3 s, past the limit of 26 s. The war's test disks keep them in the program. The boot block reserves the chip region with Exec, reads the packed chip part with trackdisk so that it ends just behind
its own target, and unpacks it in place. The packed CPU-only part is read behind it, into RAM the game later uses for BSS. After
the last ROM call, the boot block switches off interrupts and DMA and unpacks that part to its linked address. `make.py` unpacks
each part again as it builds, and places each so that no byte is written over before it is read. The game then clears both BSS regions and starts on its own stack.
The planes, copper, pointer, blitter art and raw track buffer live in chip RAM. The build checks both linked regions and
the temporary space needed for the two disk reads.

The A500 checks the expansion with Exec's memory map. With 512 KB, the boot block allocates a small chip buffer and reads
the four sectors that contain the message program and its text (a copy that is not packed). The message draws on its own plane and uses a copper list
to reload the plane pointer each frame.

Before the last ROM calls, the boot block turns the caches off with Exec's `CacheControl` (LVO -648). The 1 MB AGA layout does this as before. The OCS layout does it only when `lib_Version` is 37 or later, because Kickstart 1.3 (exec 34) has no `CacheControl` and must start as before. The check is in `amiga/boot/boot.s`; it has not been run on a real Kickstart 1.3 or on an accelerator with caches.

The bench, view and loader test disks use the single-part linker script. The war and campaign test disks use the same
two-part linker script as the player disk. The bench writes its results in told words after eight runtime marks.

## The disk: `mare-nox-amiga.adf` (`amiga/disk/`, `amiga/make.py game`)
One file for both machines, 880 KB, DD. `layout.py` says where everything is; `make.py` writes it.
- **Track 0** has the boot block in bytes 0–1023 and the directory in bytes 1024–5119. The directory begins with `MNX1`
  and a four-byte count. Each of up to 127 file entries holds a 16-byte name, disk offset, packed size, unpacked size and
  method (0 stored, 1 packed).
- The files follow the directory, then come the A500 and A1200 program parts. The player disk has a third program pair
  for the AGA fallback. Each part starts on a 512-byte boundary.
  `make.py game` reports the packed disk usage and the free space in each memory region.
- **Files** (`disk/assets.py`, from `pc/pack_story.py`, so the PC and the Amiga have the same story): `palette` (16 colours as OCS
  words `$0RGB`), `pic-00`..`pic-19` (film and story pictures: 160 x 152 dots of the 16 colours, four planes, a row 20 bytes, two
  words of width and height first), `part-NN` (count, width, height, then each frame as a mask and four planes), `face-NN` (4 frames of
  64 x 64, each four planes), `font` (101 glyphs of 8 rows), `scenes` (the timelines and strings in both languages, as the PC reads them), `m-<name>`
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
- **PC saves** (`disk/test/save_test.c`, `war_save_test.py`, both with sanitizers in CI): `save_test` checks the progress records, the counter, and the first-attempt and forced rules. A record sector that does not read is not written over without `force`. `war_save_test.py` checks the war saves (see *War saves*).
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
- **The clock** (`amiga/bench/cia_clock.h`) reads CIA-A's timers a byte at a time while they run, so a reading is taken again when
  a byte moved meanwhile. Until 30 December 2026 it was not: about one reading in seventy was 256 counts ahead, the next was then
  earlier, and the save's wait for the drive gave up at once ("Could not save your progress" on the A1200, in the test).
  `amiga/bench/clock_test.c` holds both readings against a model of the timers (run by `amiga/test-panel/run.py`).
- **The rules clock** counts physical video fields with CIA-A. One tick is due every five PAL fields at normal speed. The
  renderer can carry up to three late ticks and runs at most one per picture so the hand still handles clicks between ticks.
  Speed 2 and 4 give 20 and 40 ticks a second (2.5 and 1.25 fields between ticks; `amiga/game/pace.h`, tested by
  `amiga/test-panel/pace_test.c`).
- **PAL only.** The timing is fixed to 50 fields a second: the scene clock (`FIELD_MS` 20 in `scene.c`), the rules clock
  (five fields a tick) and the sound timing. The build does not detect the video standard. On an NTSC machine (60 fields a
  second) the war would tick 12 times a second and the scenes would run 20% fast. Not tried on NTSC.
- **The long war** (`war-long.adf`, `war-long.orders`, `make.py check war-long`, A500 only) runs 3000 ticks. It checks all 30
  PC checksums and moves the pointer while the war runs. The end picture follows the pointer script. The benchmark uses
  the elapsed CIA time from tick 1 to the last tick, so any script time after the war is excluded.
- **Redraw only what changed**: the picture scans its tiles only after a tick, a click, a move of the window or a turn of the unit
  step. A one-tile scroll copies the overlap with the blitter and keeps the keys of those tiles. The profile disks check the
  copy's eight directions, including every screen word outside the playfield. The Copper reloads the mouse sprite each field.

### A500 war profile

Baseline on the PAL A500 with 512 KB chip and 512 KB slow RAM. The two fixtures start with 20 or 40 units a side and
send them into combat. They retain the panel and minimap. Both ran 600 ticks with the PC's checksums.
[GitHub Actions run 52395417468](https://github.com/kblood/MareNox/actions/runs/52395417468).

| Part | 20 a side (E-clock counts per tick) | 40 a side (E-clock counts per tick) |
| --- | ---: | ---: |
| VBlank wait | 57,992.1 | 57,008.9 |
| Small map | 30,732.3 | 36,479.3 |
| Tile check | 14,953.6 | 15,025.0 |
| Panel | 12,666.3 | 12,724.9 |
| Terrain blits | 8,271.4 | 9,359.1 |
| Rules | 4,549.3 | 8,890.5 |
| Input | 1,735.6 | 1,734.3 |
| Units and overlays | 1,265.3 | 1,777.8 |
| Top bar | 887.0 | 887.2 |
| Blitter wait | 471.2 | 568.4 |
| Night | 126.9 | 131.8 |
| Instrumented ticks per second | 3.93 | 3.70 |

The top bar is measured separately from the panel. Blitter wait is included in the draw times.
The instrumentation reads CIA-A around each measured part and adds work to the test disks.
The baseline short and long wars printed 5.38 and 4.74 ticks per second on the A500. That run timed the first and last
pictures. The old long-war number includes the time left in the pointer script after the last tick.

After the clock, scroll and renderer changes, the A500 ran the short war at 10.02 ticks per second and the long war at 9.99.
The A1200 ran the short war at 10.05. Every checksum matched the PC. The two load tests use the same starting armies and
orders as the profile disks without reading the timer around each part of the renderer.
[GitHub Actions run 52399945530](https://github.com/kblood/MareNox/actions/runs/52399945530).

| Units a side at the start | Full war, ticks/s | Opening 99 ticks, ticks/s | Full war with instrumentation, ticks/s |
| ---: | ---: | ---: | ---: |
| 20 | 10.03 | 10.25 | 8.55 |
| 40 | 9.90 | 9.20 | 7.96 |

## Saving to the game disk

Use a writable copy of the player disk in DF0. A mission win saves progress. Language and sound changes save together
when you leave the title menu for another screen or press Esc. A restart restores these settings and the won missions.
**Continue** opens a saved war or **Continue campaign**. With both slots empty it goes directly to the campaign if
a mission has been won and another is available. The campaign uses the side with the longest run of wins in order,
skips completed sides and breaks ties in campaign order.

The title's **Continue** is grey when no mission is open and no save place opens a war (`main.c`: `war_ready`, `any_war`).
A place opens when its copy reads (SAVE_OK) or is damaged (SAVE_DAMAGED, the player is told). A missing place, a wrong disk
and an unreadable copy are grey, and the title reads the disk for them only when no mission is open.

Track 159 holds campaign progress and settings. Sectors 1 and 7 hold the two records. A format mark in sectors 0 and 5 guards
against writing to another disk. The writer reads the track first and checks the mark and the drive's protection signal.
Each write replaces the invalid or older record. The counter wraps from $FFFFFFFF to 1. The newest valid record wins
at startup, even when other sectors on the track have a bad MFM checksum.

A record sector that does not read is not written over at the first attempt. The writer reads the track again up to three times (`PROGRESS_TRIES`). If a record sector still does not read, the save stops with a disk error and writes nothing. Only the player's **Try again** may write over it, and then the record that can still be read is kept. The track is written as a whole, so when both records do not read, the forced write replaces the second record too, and both records can be lost. A record that reads but fails its check is replaced as before.

The 68000 writes a revolution of MFM with 140 ns precompensation. The writer starts at the index gap for the first copy
or at the gap before sector 5 for the second copy. It reaches the replacement before it reaches the previous good copy.
The write gate is closed after DMA or timeout. All eleven decoded sectors are then compared with the data sent. The host
check applies cuts at every MFM word in both directions. The check models track lengths and splice offsets. It does not
establish crash behavior for every physical drive, disk, or power-off timing.

### War saves

In a mission or free war, press Esc to open the war menu, choose **Save**, then choose either numbered slot. Esc
first clears any active selection or placement. The game freezes the rules during the menu and disk operations.
After a restart, **Continue** opens the same slots. A resumed war restores its camera, speed and pause state, unit
counts, and calm or battle music. The music starts that tune from the beginning. A resumed mission goes directly
to the battlefield and still counts toward campaign progress when won.

Tracks 151–158 hold two slots, with two copies of up to two tracks per slot. Each copy stores the core's byte
stream, war display settings, a generation and a CRC32. Repeated-byte runs usually fit in one track. If the
stream needs two tracks, the writer verifies the raw tail before writing the header track. The reader selects
the newest valid generation and falls back to the other copy after damage or an interrupted write. The writer
touches only the older or invalid copy's tracks. Track 150 has the war format mark in sectors 0 and 5. The writer checks it and the drive's disk change and
write-protection signals before writing. Asset, boot and campaign tracks are outside the war save area.

A copy that does not read on the first attempt is not written over either. The writer reads it up to three times (`WAR_SAVE_TRIES`). If it still does not read, the save returns a disk error and writes nothing. Only the player's **Try again** may write over it. The writer then keeps the copy that can still be read and writes the other one; when neither copy reads, it writes copy 0, and copy 1 is left as it was.

The serialized war (`war_bytes`, 11,232 bytes) stays in chip memory. In the A500's slow memory it would leave 1,104 bytes above the program, below make.py's 12 KB floor, so `make.py game` would stop. With it in chip memory, the arrow keys and the Continue rule took the slow part below the 12 KB floor (by 556 bytes), so the loader's directory (`dir_data`, 4,096 bytes, read only by the CPU) is in chip memory too (`amiga/boot/program2.ld`). `make.py game` then reports 34,092 bytes of chip and 15,828 bytes of slow memory free above the program.

A disk error offers **Try again** and a way back in English or Danish. After a failed save, choose **Go on without
saving** to return to the same war. A retry rereads the disk, so the player can put the game disk back in DF0.

When the place's old copy does not read, the box says so under "Could not save the war.": "The old save in this place could
not be read. Try again may write over it." (`campaign_files.py`, `war_old_read`; the Danish line is in the same table). The old
text, "Could not read the saved war.", stays for a read in **Continue**.

Selection and control groups are not restored. The save holds the war's state (the core's world, and the camera, speed and
battle state that the host test checks), not the player's choices: the selection, the control groups and a chosen building
are panel state and are not written. A resumed war starts with nothing chosen and the groups empty.

Run `python amiga/disk/test/war_save_test.py` for the host test. It writes and reopens an ADF with a free war and a
mission, checks their camera, speed and battle state, and compares the rules checksums immediately after loading and
after another 200 ticks. It also checks the previous generation after each sector cut in both write directions, an
unreadable sector, a damaged tail, and write protection. It checks that the other slot and campaign track are intact.

The cases for the retry and force rule and for the write targets:
- Cuts at every sector of a raw write and of a packed write, in both slots. A packed record fits in sector 0, so the new save reads back once sector 0 is written; the test checks that the packed record fits.
- An unreadable newer copy (packed or raw) and an unreadable raw tail are not written over without **Try again**. A transient read error is retried; `WAR_SAVE_TRIES` failed reads give a disk error and write nothing.
- A write that reports success but stores nothing, or other bytes, gives SAVE_VERIFY.
- A damaged copy and a blank copy give SAVE_DAMAGED and SAVE_MISSING, and the write goes to that copy.

The program takes one case name as its second argument (`cuts`, `cut_raw_slot2`, `cut_packed`, `unreadable`, `unreadable_tail`, `retries`, `verify`, `damaged_missing`) and runs only that case. Without one it runs them all.

The emulator case for a war saved in the middle (`test_emulator.py`, `save_war_reboot`, A500 with 1 MB, GitHub only, three
runs): Esc, then Save and Save 1 in the first mission of Quorum in English, and the disk is exported. The checksum on that
disk is read from the newer copy's head (`MNW1`, the generation in bytes 4 to 7, the core checksum in bytes 25 and 26). A
second run saves again on a fresh copy and waits for told word 99 (`TELL_WAR_SAVED`) to be that checksum. A third run starts
from the exported disk, takes the title's **Continue** and then **Save 1**, and waits for told word 100 (`TELL_WAR_LOADED`) to
be the same checksum. The emulator case was not run on this PC (the emulator is for GitHub only).

### On the machine

1. Build with `python amiga/make.py game`. Boot a writable copy of `amiga/built/mare-nox-amiga.adf` in DF0 on the
   1 MB A500 and the AGA system. Use a separate writable copy for each machine.
2. In English, start **Free war**. Make some orders, move the camera away from the starting base, press `=` to
   raise the speed, then press `P` to pause. Open Esc → **Save** → **Save 1**. Wait for the confirmation.
   Power off, boot the same disk, and choose **Continue** → **Save 1**. Check the camera, game clock, units,
   pause and music. Press `P` to resume and check the previous speed. With a hardware monitor, read the
   16-bit big-endian word at `told + 198` before power-off and at `told + 200` after Continue. The values
   must match. Find `told` in the matching player ELF with `m68k-amiga-elf-nm`.
3. Return to the title, switch to Danish, and start an unlocked mission. Move the camera, change speed and
   save to **Plads 2**. If the music is in its battle section, save then to check that section on reload.
   Power off, boot, and use **Fortsæt** → **Plads 2**. Check that the briefing is skipped, the objective and
   speed are right, and the same slot can still be saved. If possible, finish the mission and check its won
   status after another boot. Confirm that slot 1 still opens the free war.
4. Use a write-protected copy in DF0 and try to replace either slot during a war in each language.
   Check the write-protected message and choose to go on without saving. Check that orders and ticks still run.
   Repeat with DF0 empty so the read fails. Reinsert the game disk before retrying or loading more files.
5. On an expendable copy, save the same slot twice at visibly different game times. Start a third save to that
   slot and interrupt the write by cutting power or ejecting the image during the drive's write. After boot,
   check the selected slot is the last verified war or the complete replacement. Check the other slot and
   campaign progress too. Repeat when the alternate copy is the next target.

## The game (step 3): title, campaign, free war (`amiga/game/`, campaign)
- Three disks from `make.py game`: `war-check.adf` (the war test of the section above, `-DWAR_TEST`), `campaign-test.adf`
  (`-DCAMP_TEST`: the key Help wins a war, for the test) and `mare-nox-amiga.adf` (the game). All carry the same files.
- **The files** (`disk/campaign_files.py`, `disk/assets.py`): `words` (the menus' words, English and Danish, in the order of
  `pc/words.toml`; `words_ids.h` gives `AW_*` ids), `mission-00` .. `mission-17` (the rules, the map, the words and the goal of
  each mission, as `core/missions.py` has them), `logo` and `logo-palette`, and the story (`scenes`, `pic-NN`, `palette`, `font`).
- **The data area** (`game/disk.c`): the files are loaded into slow memory at `$C10000` on the A500 (224 KB room; `make.py` adds up all that the game can hold at once: 204 KB) and into the
  chip memory at `$170000` on the A1200. The campaign's files are read once and kept.
- **The screen** (`game/screen.c`): one 320 x 256 screen, five planes; the picture (160 x 152, doubled) at the top, the text
  below. **Input** (`game/input.c`): the mouse, the buttons and the keys, read once a picture; the hand takes the pointer from it.
- **The flow** (`game/main.c`, `game/campaign.c`): the title (picture, logo, Campaign / Free war / How to play / Language), the
  sides, six missions each (won ones marked, the next one open after a win), each mission: its story, the task and goal pages, the war
  (`core/mission.c`), the win or the defeat, the win's story; the last one of a side plays its end. Free war: the sides, the
  map, the computer's level, Start. Esc leaves a war (nothing counted).
- **The war's boxes and lines** (`game/war.c`, `game/box.c`, `game/panel.c`, `game/campaign.c`, `game/mission_blob.c`): the goal
  is the top line of the message area and the goal's places are green frames on the map and green dots on the minimap (a place
  to keep is red). The mission's say words come in a box (T gives them again; a click or a key closes it). An attack from a side
  gives "Attack from <dir>!", a blinking red dot on the map, and Space looks at it. Power short, night, queue full and sand
  lines are on the message area. Esc asks "Leave the war?" (Go on is the first choice). A war ends in a box with Victory or
  Defeat, the time, the units made and lost, the reason (a lost one), and Next, Try again, To missions or Go on. A free war
  gives its tips for two minutes (the first free war only). Shots that hit and blasts flash the tile (at most six at a time).
  Most words come from `pc/words.toml`. Disk-specific words are in `disk/campaign_files.py`. The building steps and the won mission's say are pending.
- **Progress and wars** are saved to the game disk. Continue can open either saved war or the next campaign mission.
- **Keys in a war** (`game/hand.c`, `game/input.c`): the arrow keys move the map one tile a press, and on while the key is held
  (after `ARROW_FIRST` 12 pictures, then a tile every `ARROW_STEP` 4). `in_held` is set by a key's press and cleared by its
  key-up code; it does not read the key queue, so a key still down stays down after a box has taken the queued presses. The
  map moves while the war is paused too. Up and Down move the panel's list instead while the pointer is off the map, since
  the list has no other keys. The play test keeps the keys as they were: its replay does not move the camera for them.
  The digits 1 to 9 call a control group, and Ctrl held with a digit makes one from the chosen units, as on the PC: hand.c
  passes `in_held(KEY_CTRL)` (raw code $63) to `pnl_key`. The host panel test checks that group 1 keeps and calls the
  chosen troopers; the emulator's orders cannot hold Ctrl, so the key itself is checked only by reading the code.
- **The story** (`game/scene.c`): pictures, words, waits, the choices and the music call; the parts, faces, stars and effects (see below).
- **Sound**: `game/sfx.c` has the three calls (tune, effect, frame); the tunes are named at their places
  (`title`, `briefing`, `calm`, `battle`, `victory`, `defeat`).
- **The start** (run 52422668554, from power on): the program is read, unpacked and running at 20.6 s on the A500 with 1 MB and
  11.2 s on the A1200; the title stands at 23.8 s and 13.7 s. The goal is 25 s; `TITLE_LIMIT` in `make.py` (26 s) fails a slower start.
  The first read of the disk comes at 10.2 s on that A500 (its older AROS ROM), 5.9 s with the newer AROS and 3.0 s on the
  A1200: that part is the ROM's. What made it slow before: a delay loop that was 13 times too long, tracks read twice, the
  screen cleared twice by bytes, half a second for a motor that ran already, and a part that began within a track: the older
  AROS then takes 0.7 s for each track of the read, not 0.32 s, so `make_adf` lets each part begin a track.
- **Loading** shows stripes as the title files arrive. The first mission loads the scene table, and the scene player
  reads pictures as it needs them.
- **The boxes test** (`make.py warui`, `warui.orders`, `campaign-test.adf`): the say box, the leave box, and the end boxes of a loss
  and a win, in English and Danish (F1 is the test's loss, F2 its win, both with their end box).
- **CI** writes the screen state to told word 60, the language to 61 and the disk busy flag to 62. The campaign test waits
  for the screens and pages to be ready before it sends keys. After a save the title is drawn again (the disk reads of the
  war places come first), and `ui_menu` flushes the queued keys before it sets word 60; so the save-restart orders wait for
  the title state (word 60 = 2) before their Up presses. Help wins the war only on the campaign test disk. The 512 KB
  check waits for the memory message's own told state. It uses a test-only bootstrap ROM that reads the player disk
  in DF0 on a vAmiga A500 with 512 KB of chip RAM and no expansion. AROS probes on the same memory setting are
  included for comparison. The artifact includes the pictures and logs.

## On a MiSTer (29 December 2026)
The Minimig core of a MiSTer FPGA, with real Kickstart ROMs (CI has only the free AROS), the disk in DF0 at true floppy speed,
driven through a virtual mouse and keyboard, looked at in the core's own screenshots:
- **A500, 68000, 512 KB chip and 512 KB slow, Kickstart 1.3**: title, campaign menu, story, briefing and the war of mission 1. The
  first disk did not start: Kickstart 1.3 has its own stack in the last 6 KB of slow memory, where the boot block looked for
  memory. Since commit 7887534 it looks lower. The language was changed; only track 159 of the disk had changed after it, and
  the next start from that disk was in that language.
- **A1200, 68020, AGA, Kickstart 3.1**: about 25 minutes of the campaign, building, leaving a war and the free war, no freeze.

Version 0.2.0 on 30 December 2026, on the same two machines, from a cold start each time:
- **A500**: the title after about 20 seconds, Danish, a free war lost, Mandate 1 lost and then won by hand, and mission 2 opened.
  A war saved in place 2 changed only tracks 155 and 159 of the disk.
- **A1200**, from the disk the A500 had written: the language, the won mission and the saved war were there; the war went on with
  its time, camera and speed. Building, a drag box, Ctrl+1 and 1, and orders to the group work.
- Found there and mended: a free war after a mission showed the mission's clock (`nox_start` left `g_limit`), and the free-war menu
  let a side fight itself, which `nox_start` refuses.
- Changed, not yet seen on a real A500 or in an emulator: on the A500 a speaking face flickered, as `sp_image` painted it plane by
  plane after the background was put back on the picture in sight. Now a face whose frame alone changes is copied over its old frame
  row by row (`sp_face_swap` in `scene_pic.c`), with no background put back; `face_test.c` (run by `amiga/test-scene/run.py`) checks
  that at most one row is ever neither frame. On the 68000 the copy is estimated at about three lines a row (not measured), so near the bottom of a face a seam
  of old rows may still show for one frame.

## The play test (`amiga/test-play/`, `amiga/game/play.h`, disk `play-test.adf`)
The war is played through the screen with the mouse and keys only, as a player does: the title's Free war, Mandate against
Remnant on easy with a fixed seed (`PLAY_SEED`), then the BUILD tab and the power building (Panels) on a green square, the
producer (Barracks) the same way, the MAKE tab and two troopers, the two chosen by a double click, the attack key, the minimap
to the enemy's main building, a right click on it, and the fight. The host's replay (`amiga/test-play/play_test.c`, run.py
writes `built/play-replay.txt`) makes the same calls with the panel's own helpers and records the tick of each step; the orders
(`make.py play_orders`, run by `test_emulator.py`) do not wait for those ticks: a tick word lasts five frames and a click takes
longer, so an equal-value wait would miss it. Each step waits for the state the replay has before it: a picture is taken after
the told word that follows it, and the told words 91 to 95 (`bench/tell.h`, written each tick by `play_tell` in `panel.c` under
`PLAY_TEST`) must show the host's values. The made and attack counts keep their highest value, so the waits for 2 stay true.
They say the power building and the producer stand, two troopers were made, the attack order was given to both, and an own
unit fired. Pictures have at least eight colours. Under `PLAY_TEST` the window's edge scroll is off (`game/hand.c`): the
pointer's path crosses the edge strips and the host does not move the camera for them.
- The host check (`amiga/test-play/run.py`) passes; the Amiga run is only on GitHub (`amiga` workflow, step "Run the game,
  loader, bench and view in vAmiga"), and until it has run its result is not known.
- Not done: a drag box (the orders have no button hold), a second side, the scroll of a list (the cells are on the first page).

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

## Side colours, the top bar and How to play (amiga-look)
- **Side colours** (`amiga/view/convert.py`, `side_palette`): the team dots of each side's pictures (units, buildings, panel
  icons) take the side's four colours from `pc/pack.py` TEAM: the nearest palette colour within 60 in RGB, else a free team
  entry (palette 28..31). Mandate: amber, amber, amber and a free light orange; Remnant: green, a free mid green, green1 and a
  free light green; Quorum: cyan0, cyan1, cyan2, white. The ground sheets do not change.
- **Top bar** (`panel.c`): sand, power, the clock and the speed each have a column (2, 76, 180, right edge); the bar's letters
  step 7 dots (the glyphs are 5 dots wide), so the widest values keep a letter of space.
- **How to play** (`ui.c` `ui_help`, `main.c`): seven pages on the whole screen, 36 glyphs a line, a mark for each page, the
  keys on two lines, Left goes back a page. The title picture is painted again afterwards.
- `python amiga/game/layout_test.py` checks the top bar's widest values and every page in both languages on the host.

## The scene player (`amiga/game/scene.c`, `scene_pic.c`)
The story between the missions (the intro, each mission's story, the win, the defeat, the end) is played from the `scenes` file
of the disk, the same timelines as `pc/story.c` reads. A key or a click finishes a line and the next one goes on; Esc leaves the
scene (the PC does the same; the emulator's orders leave the scenes with the right button, a click that the PC does too, see below). The key line (`STORY_KEYS`) stands on the first line for six seconds, and not at a choice.

- **Pictures** (`scene_pic.c`): three buffers of 12 KB. The shown picture and the one before it stay; the next one, the next
  face and the parts are read ahead (`read_ahead` in `scene.c`): once before a scene's clock starts, then while the words stand.
  A cut, a fade, a wipe, a dissolve and a scan change only what their time moved, a shake or a glitch only the rows that moved.
  Parts, faces and stars are overlays on a saved ground; when none of them moved and the picture stands, nothing is drawn.
- **Speed**: everything goes by bytes and words of the planes. The first version set dot by dot: a face took about 0.3 s, the
  stars 0.15 s a frame, so a scene ran at three frames a second and a short press of a button was lost. Faces and parts are
  therefore made into planes on the disk, and the disk's reader looks at the mouse and the keys while a track is read
  (`nox_floppy_poll`).
- **Colours**: the palette holds the picture's 16 colours (faded for a fade), the text's four, and the stars' three (entries 20 to
  22, not faded, as the PC draws them after the fade). A shadow is the night palette in a band of lines.
- **Clock**: 20 ms a field, the PC's time. It runs on while something is read ahead (at most 2 s a frame), and stands while a
  change has to wait for the disk.
- **The test on the PC** (`amiga/test-scene/run.py`): the real `pc/story.c` and the real `scene.c`, `scene_pic.c`, `text.c` run
  on the same fake clock, each with a player that answers a choice and presses Enter at a wait after one second. For all 28
  scenes in both languages the lengths agree to 0.00 %, the words, pictures, parts and faces come in the same order, and the
  text's lit dots agree frame by frame. Stand-ins: the screen, the disk (the files of
  `disk/assets.py`), the keys and the clock. With `SCENE_SHOTS=<file>` it also writes a number for all the points and colours of
  each frame's picture, so that two versions of the drawing can be compared: the fast one gives the same 86 138 frames as the
  first one.
- **The emulator**: `scenes.orders` (`make.py game`) plays the intro (five moments) and the first story of each side (three
  moments each) on the player's disk, in Danish; `amiga-player.yml` runs it on the A500 with one megabyte. The told word 70
  (`TELL_SCENE_GAP`) keeps the longest time of a scene's frame with no disk read in it, in fields.
- **Not done, with the reasons**:
  - `OP_SCAN` (every other line darker): the story has one scan, in `remnant-3`. Darkening every other line needs a second copper
    palette per line (152 lines of 16 colour writes, about 10 KB of chip memory). The copper list is fixed in `screen.c`, and
    this cannot be tested on the PC, so it waits.
  - More than one shadow band at a time: the story never has two shadows at once (measured on the timelines: one shadow in each
    of four scenes, never two at once). The player takes the first band that is on.
  - Esc in the emulator: in the A500 run, Esc at 80 s of the intro did not leave it (the intro went on to a wait for a key),
    while the host test leaves on Esc at 60 s. The emulator orders leave the scenes with the right button until this is found.
  - Parts or faces during a fade: none in the story (measured: a fade only meets the stars, in `intro`, two one-second fades).

## The war's picture (amiga-warart): `amiga/game/war.c`, `screen.c`, `panel.c`, `amiga/view/convert.py`
- **Night**: the band reaches the last screen line (display line 299). The copper's wait takes 8 bits of the line and is over as
  soon as the beam's low byte is the wait's **or more**. So a pair before each of the band's two waits is `$FFDF,$FFFE` (the end
  of line 255) when that wait is the first past 255, and a MOVE of BPLCON2 to its own value otherwise. Without the bottom's pair a
  band across line 255 was over after one line: a thin dark line instead of the night. `amiga/test-copper/run.py` reads the list
  of all 32 896 bands on the PC as the copper does.
  The copper changes whole lines, so the panel and the pointer are in the night too. The night palette (`night_of`, convert.py)
  keeps the colours of the panel's letters, marks and ground and the pointer's as by day; the map's ground gets dark and a little
  blue, and a unit's lamps shine. The band ends above the message line.
- **Building steps**: foundation, walls, nearly done, done (4 frames: `BLD_FRAMES` (0, 2, 3, 4) of the PC's eight). The tables
  hold each kind's own size (1520 words a plane), not 24 x 96. Chip memory: the steps cost 17 664 bytes; the A1200's chip part is
  16 KB larger for them (`CHIP_LEN`), its slow part 16 KB smaller (`SLOW_BASE`, `SLOW_LEN`). The computer's code then made the A1200's slow part pass `$166000`, so
  the A1200's data area moved up to `$170000` (`DATA_BASE`); `make.py` checks it stays inside the 2 MB.
- **Health bars**: a unit's 14 dots on its top two lines when hurt or chosen; a building's along the top row of its tiles, 4 dots
  shorter than its width, when hurt or chosen. Words, not blits; the tile is drawn again from the ground when its bar changes.
- **Fog edge**: a Bayer dither on a tile that a neighbour sees more of (fog 0 edge: half black, fog 1 edge: a quarter). Only
  in the tile's key: no work for a tile whose fog does not change.
- **Marks** (`mark_tile`, one byte a tile): burnt ground from a death or a big weapon (a round spot of dark dither, two depths; a
  building burns its footprint) and the wreck of a unit. `mark_put` forgets the tiles it marks, so they are drawn again. A shot's
  flash and a death's boom are the short list `fx_add` keeps, in the tile's key.
- **Fog values**: the core says 3 for a tile that has just been looked at again; to the picture that is 2 (in sight). Before this
  was known, a unit blinked out for one tick each time its fog was made anew.
- **The scan** (`redraw`): each tick every tile of the window gets a key (ground, building, unit, fog, marks) and only a tile with
  another key is drawn. The fog's keys are kept until the fog changes, a walk's step looks at the moving units only, and the
  functions that run for each tile are compiled for speed (`HOT`); all of the core or all of `war.c` at `-O2` does not fit the
  slow memory. The dithers and masks are drawn by the blitter, so they must be in chip memory (`CHIP_SYMS`): a mask in slow
  memory gives a wrong picture on a real A500 with slow RAM.
- **Speed**, A500 with one megabyte, 600 ticks, the goal is 10 a second: 20 units a side 10.04 silent and 10.03 with sound, 40
  units a side 9.77 and 9.65 (9.71 and 9.57 before the marks, the bars and the new scan).
- **Helium** is on the top bar where the clock is, when the mission has no time limit: a swatch in the helium colour and the number.
  The word does not fit beside "Game speed 4" in English. `amiga/test-panel/run.py` checks the panel.
- **The wall ground** (the PC's S_WALL, `wall.png`): under a building's tiles, one of 16 frames by the neighbours that hold the same
  building (`wall_frame`, bits 19..22 of the tile's key, as the PC's `nb_mask` mode 2). It is cut by the CPU (`cpu_cookie`) from
  `wall_planes` and `wall_mask` in the slow memory: the chip memory of the A1200 is full (the frames would take 3 KB of it). Only
  in sight: a tile seen before (fog 1) has no wall, since its dim picture would take 2.5 KB more.
- **The smoke of a hurt building** (under half its health, as pc/view.c): a puff every 8 ticks (`SMOKE_EVERY`, the PC's phase per
  building), drawn in the building's top middle tile: frame 1 while the puff is young, 3 when it is old (`smoke_tick`, in `mark_tile`
  bits 3..4). `cpu_colour` cuts it in the steel colour. Differences from the PC: one tile shows only the newest puff (the PC keeps
  about three in the air for 25 ticks), and the puff does not rise.
- **The shot's line**: a shot the player sees (one end in sight) keeps the tiles of its line from the shooter's tile to the
  target's (Bresenham, the window's only, 32 at most): for 2 ticks they are flashes (K_FX), so the line is dots in those tiles'
  middles, and when they end the tiles are drawn again from the ground (nothing left). One new line a tick, two at most at once.
  The PC moves a sprite along the line; the Amiga does not (dots in tile middles, not a line between them).
- **Not done**: wrecks and scorch from the art (the PC's sheets; the Amiga draws its own). The art would need chip memory the A1200
  does not have (15.5 KB free after the steps). Not measured: whether the 40-unit CI scenarios (war-load-40, war-sound-40) hit any smoke
  or shot line, so their speed (9.66 ticks a second silent, 9.52 with sound, CI run 52440419960) is not known to include them.
  Not done: a pixel reference. No test compares the war's pixels with a PC drawing (ref.c has only the rule checksums), so the wall,
  smoke and line are checked by eye only, and that is not done either (the CI pictures are too small to show them).
