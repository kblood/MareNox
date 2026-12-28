# Windows, Linux and DOS: one program

320 x 200 dots, 256 colours, C89, whole numbers only. On Windows and Linux the picture stands in a window (SDL2), each dot made 2, 3 or 4 times as large, never smoothed;
under DOS it is VGA mode 13h on a 486 with 8 MB. Same look, same data file, same rules (`core/`, with missions). The pictures are the **fine** set halved (every 2 x 2
block has one colour, so nothing is lost): tiles of 16 x 16.

`pc/pc.h` is the contract: read it first. Nobody but the coordinator changes it, `pc/base.c`, `pc/head.c`, `pc/pack.py`, `pc/words.py`; wishes go in the report.
`pc/words.toml` is everybody's: append only, add your keys at the end and commit at once.

| Lane | Owns |
|---|---|
| platform | `pc/sdl.c`, `pc/build.py`, `pc/package.py`, `.github/workflows/pc.yml` |
| DOS | `dos/`, `docs/DOS.md`, `.github/workflows/dos.yml` |
| view | `pc/view.c`, `pc/pack_art.py`, `pc/test/view.c` |
| hand | `pc/hand.c`, `pc/test/hand.c` |
| sound | `pc/snd.c`, `pc/pack_sound.py`, `pc/test/snd.c` |
| story | `pc/story.c`, `pc/pack_story.py`, `pc/test/story.c` |
| joiner (after them) | `pc/game.c`, then all of `pc/` |

## Build and look, on any machine, without a window
    python pc/pack.py                              # pc/built/MARENOX.DAT
    python pc/build.py test view                   # pc/built/test-view(.exe): one part with the core and head.c
    ./pc/built/test-view test-results/my.txt       # plays a script: wait, move, click, key, shot FILE.png (pc/head.c)
    python pc/build.py head                        # the whole game without a window
Run from the repository's root. A picture is 20 ms on `head.c`'s clock whatever the machine, so every run is the same. Look at your pictures (PNG) enlarged.

## The screen
| | |
|---|---|
| 0,0 320 x 8 | strip: sand, helium, power made and used, the mission's clock |
| 0,8 240 x 192 | the map: 15 x 12 tiles, scrolls dot by dot |
| 240,8 80 x 192 | panel: small map 64 x 64 at 248,10; below it what is chosen, and what can be built or made as pictures (2 beside each other), with price; whatever does not fit scrolls |

Units glide: a unit that made its step at tick t stands `alpha` of the way between its old and its new tile (event `NOX_EV_STEP`; until `u_wake`, at most 40 ticks).
What stands in `docs/WEB.md` about view, hand and sound (fog, night, buildings that grow, damage, choice, groups, keys, messages, near and far) holds here too, and `web/*.js` shows
how it was done. Colours: the view draws ground and buildings in 1..32, adds 32 at night (ground only) and 64 where nobody looks now; `team0`-`team3` become `C_TEAM + 4 * side`.

## The budget on a 486 (66 MHz, VGA on the local bus)
The picture is 64 000 bytes; 25 pictures a second must hold with 80 units, 35 is the wish. So: ground is copied row by row in whole tiles (memcpy of 16, no test a dot); only
sprites test for the transparent dot, and pack_art.py stores them as runs (skip, count, dots); panel and strip are drawn again only where something changed... but `scr`
is the whole truth: whoever changes a part draws it whole. No division a dot, no floats. A tick of the core takes about 5 ms there.
Data: at most 4 MB together, all of it in memory.
The sound: 11 025 samples a second under DOS, 44 100 in the window; `snd_mix` may use a tenth of a 486 at 11 025.

## Who draws the pointer
`hand.c`, last of all, in the war; `story.c` and the menus their own.
