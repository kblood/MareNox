# The films on the C64

The story between the wars: every scene of `scenes/`, in English and Danish, played by a program of its own on the game's cartridge. `c64/game/build.py` builds it in. Run `python c64/game/build.py` before `python c64/film/test.py`: the test reads the cartridge and `film.sym` that it writes to `c64/game/built/`.

    python c64/film/test.py                  # every scene on c64/test's small C64, beside what tools/scene.py draws; 8 seconds
    python c64/film/test.py intro:da         # one scene, one language

When the power comes the intro is played, then the game's choice of a side. A side leads to its first briefing and war; a victory to its film and the next briefing, up to the sixth and the side's end; a defeat to its film and the same war again. The two programs start each other: `c64/game/wish.h` says what lies at `$0334`, `c64/game/boot.s` reads it.

A short press shows the rest of a text, or goes on from a pause. Held half a second it ends the scene.

## Files
- `pack.py`: pictures, faces, moving parts and the scenes as rows of commands. The colours of a cell are those that `tools/scene.py` chooses.
- `film.c`: the commands: changes of picture, stars, faces that speak, parts, effects, words, choices.
- `low.s`: copying, colours through a table, and the raster interrupt.
- `test.py`: a picture every two seconds; at most 4 % of its dots may differ (they differ by less than 1 %).

## How it is done
| | |
|---|---|
| picture | bitmap, 160 x 152 dots, black and three colours a cell. Changes go cell by cell in sight; no second picture is kept |
| fade, tint, shadow, flash | the picture's own colours stay in memory; what is shown went through a table of 16 |
| shadow | the paper turns blue at a line, the rows' colours follow |
| glitch | every line has its own scroll; shake: the scroll of the whole picture |
| stars | dots in black cells: 120 still, 60 that blink, 30 that drift |
| faces | 64 x 64 pixels (32 dots wide, 64 lines) in the picture itself; four looks side by side make a 256 x 64 px PNG |
| parts | sprites in three colours; those seen together share two of them |
| words | letters, not dots, from line 203 on |
| title | the game's name (`art/logo/c64`, 32 x 5 cells) is drawn into the title picture by `tools/scene.py` (`c64_logo`, on for this film only): centred, its foot on line 88, the cells around it black |

Not done: `effect scanlines` (a cell has no darker colours for every other line). A line with an odd number of letters stands four dots to the left of the middle.

Room: 14 banks of 16 KB for all scenes in both languages, 12 KB of program.
