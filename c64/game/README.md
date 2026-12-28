# Mare Nox on the C64

The game itself: an EasyFlash cartridge (`built/marenox.crt`) for a PAL C64 with a joystick in port 2. The rules are `core/`, missions included.

    python c64/game/build.py       # needs llvm-mos: MOS_BIN is its bin folder; 3 seconds
    python c64/game/test.py        # plays it by joystick on c64/test's small C64; about a minute, eight parts at a time
    python c64/game/save_test.py   # saves and continues with all three sides, including power cuts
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

White in the menu: it can be had; red: too little sand or helium; purple: another building must stand first. A unit the hive does not
make yet says "Still building" (the hive stands unfinished). When a war ends, the panel says who won and why, and the menu goes.

The Deep Hammer says why it refuses an aim: "Still charging" (its charge is not full); "Not in a shaft's line" (then it stays aimed). A hopper in the air is drawn one letter higher. The line over the menu gives news in turn, each kind for 2.5 s at least: an attack (within 3 tiles of the core: "Base under attack!",
elsewhere "Attack from ..."), a building lost, the night's power, then the hints. The panel's power reads used **of** made ("Strøm 8 af 20"),
red when more is used than made.

A task that has a place (reach the exit, burn the freighter) shows it with a light green frame on the map and a dot that blinks on the small map; a thing to be destroyed
gets its frame when it has been seen. While a box is pulled the frame is away. With a unit or a building chosen, the line shows by turns its name and numbers and what it is for.

## Saving a war

Press **Save** (**Gem**) at the right of the line above the menu during a war. The war pauses while **Saving** (**Gemmer**) is shown. Wait for **Saved** (**Gemt**). A successful save replaces the previous saved war. At the title menu, **Continue** (**Fortsæt**) shows the side and mission or free war. It restores the map and its fog, the camera, the mission clock and triggers, the difficulty and the side's music. You can select your units again after loading.

Victories, language and the free-war level are stored automatically. Picking a campaign side takes you to its first unfinished mission. A full power cycle reads progress and finds the saved war when the title menu opens.

On the **C64 Ultimate or Ultimate-II+**, EasyFlash writes live in the device's memory. Before powering off, open a writable folder in the file browser and use **F5 → C64 Machine → Save Cartridge**. Next time, open the CRT you saved. The game has an EasyAPI patch slot for the Ultimate's driver. This path still needs a hardware test. On a physical EasyFlash cartridge, the flash itself retains the writes. [Ultimate cartridge documentation](https://1541u-documentation.readthedocs.io/en/latest/howto/cartridges.html) · [EasyFlash Programmer's Guide](https://skoe.de/easyflash/files/devdocs/EasyFlash-ProgRef.pdf)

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
| $0400-$04FF, $0600-$07FF | music, interrupt variables, and selected game arrays |
| $0500-$05FF | the colour of each of the map's letters (`slot_col` in `view.c`) |
| $0800-$BFFF (up to $C33F) | program, tables, state. The cartridge shows itself at $8000 only while bytes are fetched: what the interrupt runs lies below that |
| $0200-$02EF | flash driver during a write, with its mailbox at $02F0-$02FF. The overlay holds a copy of the picture tables that live here |
| $1000-$12FF | room for a patched EasyAPI driver during writes, restored from bank 0 |
| $2800-$47FF | save overlay during save or load, restored from bank 1 |
| $C340-$C3FF | the stack of C: 192 bytes (`STACK_BYTES` in build.py; 69 at most in the tests). $C330-$C33F is a guard: test.py checks it is untouched |
| $C400, $C800 | screen, the map's letters: 14 grounds of 4, the unseen, a store of 49 pictures of 4 |
| $D000, $D800 | under the chips: the panel's letters, sprites. $D500-$D5FF: which cells of fog are drawn already (`view.c` sets $01 to $34 round each look). $D600-$D6FF: `sweep`'s table of letters in use. **$D700-$D7FF is free**: the place for the next small table that is not read often |
| $E000-$FFEF | ways, fog, signal, sand and drawing arrays. On start or Continue the cold code comes from the cartridge. The code at $F000 survives loading the ways before the late code is copied back over it |

Bank 47 holds both flash code and the overlay. The loader and interrupt run below $1000. The game link supplies addresses of the rules state, and the overlay keeps its scratch bytes inside the swapped window. The build checks that both windows in the game image hold code, that no writable section crosses either window, and that the boot image contains the linked game code byte for byte. Save and Continue copy 8 KB for the overlay. The C64 prefixes the core format with a 12-byte header and stores the core bytes complemented so that zeros need no flash programming. `build.py` reports the exact overlay and free RAM sizes.

Only banks 48–63 of ROML are written. They form two 64 KB sectors and hold roughly 10 KB per war, plus small progress records. The record layer checks complete writes and reads the newest intact record of each kind. It keeps the last committed war across an interrupted write or erase. Before erasing a sector that holds the latest progress, it commits a copy to the other sector. The high halves of banks 48–63 hold the interrupt vectors and a reset stub for the native flash driver in Ultimax mode.

In the small C64, an ordinary mission save takes around 8–12 seconds of PAL machine time and Continue around four seconds after pressing it. A cartridge that ignores writes shows an error in under a second, and a sector erase adds about one second in the test machine. For current results, run `save_test.py`. The native flash driver and the reset stub still need hardware verification.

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
