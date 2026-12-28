# Mare Nox C64 view

The first C64 program of Mare Nox: a 64 x 64 tile map seen through a 40 x 20 letter window, with a panel
under it (rows 20 to 24). Stand-in world (`stand.c`) with 80 moving units and 24 buildings, a cursor moved by
joystick port 2, a scrolling view, a letter store that frees letters out of sight, and THE SHADOW as raster
lines that move north.

## Files

- `view.h`: the screen layout (VIC bank 3: sprite at $C000, screen $C400, charset $C800) and the letter slots.
- `main.c`: the start, the raster interrupt (`irq`) for THE SHADOW, the joystick, the frame loop.
- `draw.c`: the letter store (refcounted, evicted when out of sight), tiles, units, the scroll in three steps.
- `panel.c`: the panel: font, text, the small map.
- `world.h`, `stand.c`: the world API and its stand-in.
- `gen.h` and the generated `built/pack/*`: the art as letters and records, from `pack.py`.
- `build.py`: builds `built/view.prg` with llvm-mos and `built/view.crt` (EasyFlash, boot code from `c64/lib`).
- `test.py`: runs the cartridge in VICE (no window, no sound), moves the cursor with the joystick, writes
  `shots/*.png` and `shots/diag.txt` (registers, VIC values, the stage of `main` at $0340, a few variables).
- `bench/`: cycle counts in mos-sim.

## Build and test

    python c64/view/build.py          # needs MOS_BIN (the llvm-mos bin folder)
    python c64/view/bench/run.py      # cycles in mos-sim
    python c64/view/test.py           # needs x64sc and xvfb; the CI does this in c64.yml

## Measured (mos-sim, cycles)

- Usual tick, draw of the units: average 29,243, maximum 58,135 (goal 25,000 per tick: not met).
- Idle scan of the units: 868.
- Scroll step: each of the 3 pictures at most 17,950 (direction 0), 28,592 (1), 36,683 (2), 37,684 (3). The goal of
  about 19,700 per picture is met for direction 0 only.
- Start-up `draw_init`: 843,154 (once, at start).
- Minimap row: 6,316. Panel text, 8 characters: 282.

## Screen and memory

- Multicolour text: pattern 00 = background (12), 01 = black (0), 10 = 15, 11 = the colour RAM value 0 to 7.
- Letter slots: 0 to 55 ground, 56 to 183 the store (32 groups of 4), 184 to 221 font, 222 space, 223 solid,
  224 to 255 unused: the soft stack starts at $D000 and grows down into $CF00 to $CFFF.
- The start code of llvm-mos prints one character through CHROUT ($FFD2); the stand-in KERNAL in `c64/lib/vice.py`
  returns from it.
- VICE stops the machine at every monitor command: `test.py` sends the exit-and-run command after each one.

## Known gaps

- The panel words are in `texts.h` (English and Danish, one table). Danish uses AE, OE, AA for æøå: the 3 x 5 font has no
  slots for the real letters (slots 224 to 255 are the stack). The panel shows labels only; values, name and health bar are not drawn yet.
- The cycle goals above are not met (see the numbers).
- `test.py` takes pictures and prints the state; it does not check the picture content by itself.
