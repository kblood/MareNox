# The Mare Nox C64 story program

The C64 plays the scenes of `scenes/` (see `docs/SCENES.md`): pictures, texts, parts, effects. This is the first step: one
frame of a scene (a picture with its text) on the screen. Still to come, in this order: the text typed letter by letter,
the parts as sprites, the effects (scan, dissolve, fade, glitch, tint, shadow), the whole script of a scene, then
the title picture waiting for fire.

## Files

- `pack.py`: one frame of a scene, from `tools/scene.py` (the picture as the C64 colours it for each cell, the text drawn
  full as scene.py draws it). Writes `built/pack/pic.bin`: 10000 bytes = bitmap 8000, screen RAM 1000, colour RAM 1000.
  It also writes `built/pack/frame.png`, the expected screen.
- `main.c`: copies the three parts to $2000 (bitmap), $0400 (screen), $D800 (colour RAM); sets the VIC to bank 0; switches
  between multicolour (lines 51 to 202: the picture) and hires (lines 203 to 250: the text) by polling `$D012`.
- `boot.ld`: the linker script for the cartridge's boot code (copied from `c64/view/cart/boot.ld`, same as the view).
- `build.py`: runs `pack.py`, compiles `main.c` and `c64/lib/copy/copy.s` with llvm-mos, writes `built/story.crt`
  (EasyFlash: banks 0 to 2 are the program's image, bank 3 the picture).
- `test.py`: runs the cartridge in VICE with `-sound` (no sound), takes eight pictures (`shots/NN-12.0s.png` and so on, every 2 s) and `shots/diag.txt`.
- `shots/`: the pictures of a run (the best one is kept here).

## Where the parts come from

- `c64/lib/start/boot.s`, `c64/lib/copy/copy.s`, `c64/lib/cart.py`, `c64/lib/vice.py`, `c64/lib/mos.py`: bevy-retro's
  `c64/run/start`, `c64/run/copy`, `c64/cart`, `c64/test` (see `c64/lib/README.md`). `cart_copy` is bevy-retro's `run/copy`.
- The pictures: not yet bevy-retro's `picture` crate (`c64/picture`, `run/cells`). The colour choice per cell is
  `tools/scene.py`'s `c64_cells` (black and up to three colours per 4 x 8 cell), the same look as the previews. Switch to
  bevy-retro's chooser when it is ported (its `cells.rs` and `colours.rs` read on origin/main).
- The letters: `tools/scene.py`'s 8 x 8 font with the Danish signs (`FONT`), rendered in the picture by `pack.py` for now.

## Build and test

    python c64/story/build.py intro --lang da --say 0    # MOS_BIN = the llvm-mos bin folder
    python c64/story/test.py                             # needs x64sc and xvfb: the CI does this in c64-story.yml

`pack.py intro --say 0` is the first line of text of the intro, on the picture `title`.

## Memory and screen

- VIC bank 0. Screen $0400, bitmap $2000 (8000 bytes), program $0800 to under $2000 (the image must stay below $2000:
  build.py checks it).
- Multicolour rows 0 to 18 (lines 51 to 202). Hires rows 19 to 24 (lines 203 to 250; row 19 is black; the text lines are
  at scene y 160, 168, 176, 184 and 192, which is C64 row 20 to 24).
- Each multicolour cell: black ($D021) plus up to three colours: upper nibble of the screen RAM, lower nibble, colour RAM.
- No interrupt is used yet: the raster split is a loop on `$D012`, which is fine for a still frame.

## Not measured, not done

- Nothing has run in VICE on this PC (no emulator here: only on GitHub CI). The CI run is the first test.
- The text is not typed (25 letters a second) yet; parts, faces, effects, sound and the script are not started.
- The full frame of the intro (with the `dustfall` part and the stars) is not packed: parts and stars break the cell
  rule (4 x 8 cell, at most three colours) and need the sprite code first.
