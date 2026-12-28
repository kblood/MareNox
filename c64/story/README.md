# The Mare Nox C64 story program

The C64 plays a scene of `scenes/` (see `docs/SCENES.md`): its pictures, cuts, texts, parts, effects, sound. The steps,
in order: (1) two pictures and a cut, (2) texts typed, (3) dissolve and fade, (4) sprites, (5) music, (6) the whole intro,
(7) all 27 scenes with a start page. Status of each step is in the lane report, not here.

## Step 1 (now): pictures and cuts

`cut2.scene` (here, not in `scenes/`): the picture `title`, then after 3 s a cut to `earthgrid`, then the end.

- `pack.py SCENE --lang da`: from `tools/scene.py`'s timeline, one bank per picture (bank 3 on; 10000 bytes each, the bitmap,
  screen RAM and colour RAM) and the schedule: frame (50 a second), bank, four bytes an entry, at bank 3 offset $2800.
  Writes `built/pack/bank-N.bin` and `built/pack/layout.json`. Takes `pic` (cut only) and `end`; other lines stop it.
- `main.c`: no interrupts. `frame()` splits the screen (multicolour at line 51, hires for the text rows at line 203) and
  returns at line 0 of the next frame, counting it in `$0334` (u16). The scene starts at `$0336` (its frame), the picture
  shown is in `$0338`. A cut: the screen goes off 17 frames before; the picture is copied in pieces of 768 bytes, one piece a
  frame (15 frames); the screen goes on at the scheduled frame. The schedule is copied to RAM at `$0340`.
  Why no interrupts: the boot code's vectors (c64/lib/start/boot.s) all point at its reset, so an interrupt while the
  cartridge is in sight (`$01` = $37, needed to copy) would restart the program.
- `build.py SCENE --lang da`: runs `pack.py`, compiles `main.c` and `c64/lib/copy/copy.s` with llvm-mos, writes
  `built/story.crt` (EasyFlash: banks 0 to 2 the program, banks 3 and up the pictures).
- `test.py`: runs the cartridge in VICE with `-sound`. Each sample (24, 0.4 s apart) is taken with the machine stopped:
  frame, start, picture, VIC control, then the screen. The expected screen is `tools/scene.py`'s `render` at
  (frame - start) / 50 s. The VICE colours must map one to one to the scene's 16 colours, and every dot must agree. Exit 1
  when a picture is missing or a sample that is on differs. The CI job's result is the verdict; the pictures are an artifact.

## Files

- `pack.py`, `build.py`, `test.py`, `main.c`, `cut2.scene`: as above.
- `shots/`: pictures of an earlier run (the first picture in VICE), kept for reference.
- `boot.ld`: the linker script for the cartridge's boot code (copied from `c64/view/cart/boot.ld`).

## Where the parts come from

- `c64/lib/start/boot.s`, `c64/lib/copy/copy.s`, `c64/lib/cart.py`, `c64/lib/vice.py`, `c64/lib/mos.py`: bevy-retro's
  `c64/run/start`, `c64/run/copy`, `c64/cart`, `c64/test` (see `c64/lib/README.md`). `cart_copy` is bevy-retro's `run/copy`.
- The pictures: `tools/scene.py`'s `c64_cells` (black and up to three colours per 4 x 8 cell). Not yet bevy-retro's
  `picture` crate (`c64/picture`, `run/cells`).

## Build and test

    python c64/story/build.py c64/story/cut2.scene --lang da    # MOS_BIN = the llvm-mos bin folder
    python c64/story/test.py                                    # needs x64sc and xvfb: the CI does this in c64-story.yml

## Memory and screen

- VIC bank 0. Screen $0400, bitmap $2000 (8000 bytes), program $0800 to under $2000 (build.py checks it).
- Multicolour rows 0 to 18 (lines 51 to 202). Hires rows 19 to 24 (lines 203 to 250; the text rows are black for now).
- `$01` = $37 all the time: the cartridge is in sight at $8000 and $A000 (the copies need it), the I/O at $D000.

## Not measured, not done

- Nothing has run in VICE on this PC (no emulator here: only on GitHub CI). The CI run is the verdict.
- Typing, dissolve, fade, parts, faces, effects, sound and the whole script are not started.
- The cut is a blank of 17 frames before each picture (the copy of 10000 bytes takes 15 frames, 768 bytes a frame).
