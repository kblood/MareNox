# Mare Nox on the C64

The game itself: an EasyFlash cartridge (`built/marenox.crt`, 37 of 64 banks of 16 KB) for a PAL C64 with a joystick in port 2. The rules are `core/`, unchanged.

    python c64/game/build.py       # needs llvm-mos: MOS_BIN is its bin folder; 3 seconds
    python c64/game/test.py        # plays it by joystick on c64/test's small C64; about 20 seconds
    python c64/game/vice_test.py   # the same in VICE, on Linux; the CI does it (c64.yml)

## How it is played
The intro comes first (`c64/film`). Two computers fight in the background until a side is chosen; then come its six wars, each with a story before it. For now the six differ in map and enemy: what the stories ask for is not in the rules yet. One pointer, one button:

| | |
|---|---|
| press a unit | choose it; press again at once: all of its kind in sight |
| hold and pull | choose all fighters in the box (others when there are none) |
| press the ground, an enemy | the chosen go there and fight on the way; attack it |
| nothing chosen | the menu shows what can be built: press one, then its place (green: yes, red: no) |
| press an own building | its menu shows what it makes |
| push against the edge, press the small map | the window moves |

White in the menu: it can be had; red: too little sand or helium; purple: another building must stand first.

## Files
- `low.s`: the raster interrupt (picture, edge of the night, panel), joystick, sound, bytes from the cartridge and under the chips.
- `view.c`: the map in letters, units, buildings, fog, flashes, scrolling. `panel.c`: small map, words, numbers. `hand.c`: what the button does. `main.c`: wars, tunes, the loop.
- `pack.py`: art, names (`rules/roster.toml`, `texts.toml`), alphabet and maps as the banks want them. `build.py`: all of it into the cartridge.
- `boot.s`, `wish.h`: which of the two programs starts, and with what.
- `link.ld` and the other `.ld`: the memory.

## Memory
| | |
|---|---|
| $0022-$00DE, $00E0-$00FC | the program's zero page, the music's |
| $0200-$0313, $0344-$03FF | tables of the picture |
| $0334-$033F | what the cartridge starts next (`wish.h`) |
| $0400-$05FF, $0600-$07FF | the music's variables, the interrupt's: never under the cartridge |
| $0800-$BFFF | program, tables, state. The cartridge shows itself at $8000 only while bytes are fetched: what the interrupt runs lies below that |
| $C000-$C3FF | the stack of C |
| $C400, $C800 | screen, the map's letters: 14 grounds of 4, the unseen, a store of 49 pictures of 4 |
| $D000, $D800 | under the chips: the panel's letters, sprites |
| $E000-$FFEF | fog, signal, ways |

Banks: 0-3 the program (copied to memory at the start), 4-7 pictures (822 of 2 x 2 letters), 8 words, letters, maps and sprites, 9 scrolling written out, 10-21 the tunes, each with the player, 22 the film player, 23-36 its pictures and scenes.

## What was learnt
- A tick is five pictures. With up to 20 units in play about three quarters of the time is used, the small map (drawn in what is left) included. The largest fights
  (80 units) have not been played here: the rules alone take half the time then. When a tick is late the war goes slower; pointer and music do not.
- The window scrolls a whole letter within one picture: 800 letters and 800 colours, begun when the raster has passed the map.
- Six sprites on a line take 17 cycles at its beginning: colours are changed in the right border of the line before, and never on or before a line where the VIC reads letters.
