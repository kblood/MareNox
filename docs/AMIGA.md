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

`python amiga/make.py bench` builds three disks, `bench-fight`, `bench-walk` (300 ticks) and `bench-game` (1500 ticks), and their
orders. The orders are made from the PC's own output for the same bench: `word` orders for every number, `told` until done, then
`picture time 99`, which prints the registers (the time is in D0; it asks for more colours than the screen has, so the order only prints).

CI (`amiga.yml`) builds vAmiga 6691bdd8 and `look` from rust-amiga `bare/test` at a pinned commit, runs each disk on an
A500 and an A1200 with AROS (no window, no sound), and `make.py check` fails unless every `word` order matches and the time is printed.

### Measured
Not yet measured on the Amiga. On this PC: the three disks build; the boot block checksum sums to all ones; `_start` is at 0x40000;
the program is 22 to 23 KB on the disk and 52 KB in memory with its stack. The emulator run is in CI (see the workflow's log).

## Layout of the picture (step 2, not yet built)
Planned: a 320 x 256 screen with 5 bitplanes (32 colours), 16 x 16 ground tiles halved from the fine set (a fine tile is 32 x 32
drawn on a 2 x 2 grid, so halving loses nothing), 20 x 16 tiles on the screen, scrolling in whole tiles, 80 units with blitter masks,
and the night as a copper band that changes the colours.
