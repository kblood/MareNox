# Mare Nox on the C64

The game itself: an EasyFlash cartridge (`built/marenox.crt`, 47 of 64 banks of 16 KB) for a PAL C64 with a joystick in port 2. The rules are `core/`, missions included.

    python c64/game/build.py       # needs llvm-mos: MOS_BIN is its bin folder; 3 seconds
    python c64/game/test.py        # plays it by joystick on c64/test's small C64; about 20 seconds
    python c64/game/vice_test.py   # the same in VICE, on Linux; the CI does it (c64.yml)

## How it is played
The intro comes first (`c64/film`). Two computers fight in the background until a side is chosen; then come its six wars, each with a story before it and a task of its own
(`missions/`). The menu's fifth place changes between that campaign and a war without a task. The task stands on the panel when the war begins, as do the words that come over
the radio: a press on them leads to the menu. A mission with a time limit shows its clock below the small map; a press on it shows the task again. One pointer, one button:

| | |
|---|---|
| press a unit | choose it; press again at once: all of its kind in sight |
| hold and pull | choose all fighters in the box (others when there are none) |
| press the ground, an enemy | the chosen go there and fight on the way; attack it |
| nothing chosen | the menu shows what can be built: press one, then its place (green: yes, red: no) |
| press an own building | its menu shows what it makes |
| push against the edge, press the small map | the window moves |

White in the menu: it can be had; red: too little sand or helium; purple: another building must stand first.

The Deep Hammer says why it refuses an aim: "Still charging" (its charge is not full); "Not in a shaft's line" (then it stays aimed). A hopper in the air is drawn one letter higher.

## Files
- `low.s`: the raster interrupt (picture, edge of the night, panel), joystick, sound, bytes from the cartridge and under the chips.
- `view.c`: the map in letters, units, buildings, fog, flashes, scrolling. `panel.c`: small map, words, numbers. `hand.c`: what the button does. `main.c`: wars, tunes, the loop.
- `pack.py`: art, names (`rules/roster.toml`, `texts.toml`), alphabet, maps and missions as the banks want them (a mission that is not written yet: quorum-1 stands in, and it says so). `build.py`: all of it into the cartridge.
- `boot.s`, `wish.h`: which of the two programs starts, and with what.
- `link.ld` and the other `.ld`: the memory.

## Memory
| | |
|---|---|
| $0022-$00DE, $00E0-$00FC | the program's zero page, the music's |
| $0200-$0313, $0344-$03FF | tables of the picture |
| $0334-$033F | what the cartridge starts next (`wish.h`) |
| $0400-$05FF, $0600-$07FF | the music's variables, the interrupt's: never under the cartridge |
| $0800-$BFFF (up to $C33F) | program, tables, state. The cartridge shows itself at $8000 only while bytes are fetched: what the interrupt runs lies below that |
| $0200-$02EF | the flash driver while it writes (`flash.c`); its mailbox at $02F0-$02FA. Its code is bank 47 (`flashdrv.s`), copied in for the time of a write. $C000-$C0FF keeps the picture tables of $0200-$02FF meanwhile |
| $C340-$C3FF | the stack of C: 192 bytes (`STACK_BYTES` in build.py; 69 at most in the tests). $C330-$C33F is a guard: test.py checks it is untouched |
| $C400, $C800 | screen, the map's letters: 14 grounds of 4, the unseen, a store of 49 pictures of 4 |
| $D000, $D800 | under the chips: the panel's letters, sprites |
| $E000-$FFEF | fog, signal, ways. While a war is made, the ways' 6 KB hold the code that makes it (`COLD`, section `.cold`), fetched from the cartridge |

Saves: banks 48-63 (sectors 6 and 7 of the low chip) are only for save records (`store.c`); `build.py` fails if game data lies there. The record layer is not linked into the game yet: its code (about 3.6 KB at -Oz, `store.c`, and about 0.5 KB of flash code) does not fit the 902 bytes free above.
The high halves of the save banks hold what the CPU reads from the upper window while a write runs (Ultimax, `save_bank` in `build.py`): the NMI (RESTORE) and IRQ vectors at $0200, where the driver starts with an rti, and the reset vector at $FF00, a stub that selects bank 0 and goes to the boot code. The high chips are never written, so these stay.
Measured in the test C64 (`store_test.py`): about 0.7 ms of machine time a byte, so a 3 KB save takes about 2 s, and a sector erase about 1 s (up to 8 s on the chip). The game is frozen meanwhile: a save needs a message on the screen.
On a cartridge that cannot write, a write fails after about 16 s (the driver's limit): the store returns 0; nothing is said on the screen yet.
**For the player with a C64 Ultimate or Ultimate-II+:** their EasyFlash writes live in the device's memory, and they are lost at power-off unless the cartridge is saved. In the file browser press F5 in a writable folder and choose "C64 Machine" then "Save Cartridge" (a new .crt file); do this after each play session and before switching off. The docs do not say whether a reset keeps unsaved writes; save before a reset too. Source: [1541 Ultimate docs, cartridge emulation](https://1541u-documentation.readthedocs.io/en/latest/howto/cartridges.html). On a real EasyFlash cartridge the writes are kept.
Not checked on any hardware: the reset stub (the emulator resets the bank to 0 at a reset), the EasyFlash's own reset behaviour, VICE with the save banks.

Banks: 0-3 the program (copied to memory at the start), 4-7 pictures (822 of 2 x 2 letters), 8 words, letters, maps and sprites, 9 scrolling written out, 10-21 the tunes, each with the player, 22 the film player, its pictures and scenes after it, then nine for the 18 missions (8 KB each: map, rules, words in both languages) and one for the code
that makes a war.

## On a MiSTer (first try, 28 December 2026): not started
The cartridge did not start on the FPGA core: BASIC "READY." each time (three ways of loading, the owner's plain 8 KB cartridge the same).
Not reached: the intro, the menu, a war, the speed. Pictures and the suspected causes (no reset after the cartridge, slot index, EasyFlash in Ultimax mode):
`mister/log.md` in the test-results folder (git-ignored, not in the repository).
- The same `marenox.crt` runs in VICE in CI (`vice_test.py`: intro, menu, war), and its header and 90 chip packets read back as written
  (type 32, 47 banks). So the fault is in the core or in how the file is loaded, not in the file as far as the emulator shows.
- The reference picture is the intro film line "Mare Nox. Et hav uden van" (`built/shots/campaign-intro.png`). The MiSTer pictures show BASIC.
- Caution: two pairs of the MiSTer pictures are byte-identical (cartridge tries 1 and 3, 2 and 4), so one of each pair may be an older
  picture. The screenshot helper takes the newest PNG and does not check that it is new. Compare the file time on the core's screenshot folder before trusting a picture.
- To try by hand: start the core, put the cartridge in its slot from the core's own menu (not only from a load list), reset the core after
  the insert, and look for the cartridge entry in the OSD. Note the index the OSD uses.

## What was learnt
- A tick is five pictures. With up to 20 units in play about three quarters of the time is used, the small map (drawn in what is left) included. The largest fights
  (80 units) have not been played here: the rules alone take half the time then. When a tick is late the war goes slower; pointer and music do not.
- The window scrolls a whole letter within one picture: 800 letters and 800 colours, begun when the raster has passed the map.
- Six sprites on a line take 17 cycles at its beginning: colours are changed in the right border of the line before, and never on or before a line where the VIC reads letters.
