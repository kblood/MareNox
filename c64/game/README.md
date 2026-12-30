# Mare Nox on the C64

The game itself: an EasyFlash cartridge (`built/marenox.crt`) for a PAL C64, played by a joystick in port 2, a 1351 mouse in port 1 or the keyboard. The rules are `core/`, missions included.

    python c64/game/build.py       # needs llvm-mos: MOS_BIN is its bin folder; 3 seconds
    python c64/game/test.py        # plays it by joystick, mouse and keys on c64/test's small C64; 29 parts, about 2 minutes, eight parts at a time
    python c64/game/save_test.py   # saves and continues with all three sides, including power cuts
    python c64/game/vice_test.py   # by joystick in VICE, on Linux; the CI does it (c64.yml)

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

The hand is a joystick in port 2, a 1351 mouse in port 1, or the keyboard, all at the same time:

| | |
|---|---|
| mouse | left button: the button. Right button: let go. The pointer left at an edge for a sixth of a second: the window moves (0.6 s at the lower one, where the menu's last row lies) |
| cursor keys, Space or Return | the pointer, the button |
| W A S D | the window moves |
| 1 to 9 | the places of the menu |
| F1, F7 | the task again, save |
| X, RUN/STOP | let go: what is chosen, or a building that has no place yet |

A joystick in port 1 works too, until a mouse has moved; its up and the mouse's right button are the same line. A key that shares a wire with
the direction in which port 2's stick is pushed is not read until the stick is back (up: F1, F7, the cursor keys, Return; down: 3, 4, W, A, S; left: 5, 6, D, X; right: 7, 8). In the films Space and the left button are the
button, and the keys 1 and 2 or the mouse make a choice.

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
- `low.s`: the raster interrupt (picture, edge of the night, panel), sound, bytes from the cartridge and under the chips.
- `hand.s`, `handrom.ld`: joystick, mouse, keys and the pointer, once a picture. The code runs in the cartridge at $A000, in the scrolling's bank; it is linked after the program, with the program's addresses.
- `view.c`: the map in letters, units, buildings, fog, flashes, scrolling. `panel.c`: small map, words, numbers. `hand.c`: what the button does. `main.c`: wars, tunes, the loop.
- `pack.py`: art, names (`rules/roster.toml`, `texts.toml`), alphabet, maps and missions as the banks want them (a mission that is not written yet: quorum-1 stands in, and it says so). `build.py`: all of it into the cartridge.
- `boot.s`, `wish.h`: which of the two programs starts, and with what.
- `link.ld` and the other `.ld`: the memory.

## Memory
| | |
|---|---|
| $0022-$00DE, $00E0-$00FC | the program's zero page, the music's |
| $0200-$02FF, $0344-$03FF | tables of the picture |
| $0300-$0312, $0320-$0327 | the bytes of `hand.s` |
| $0334-$033F | what the cartridge starts next (`wish.h`) |
| $0400-$04FF, $0600-$07FF | music, interrupt variables, and selected game arrays |
| $0500-$05FF | the colour of each of the map's letters (`slot_col` in `view.c`) |
| $0800-$BFFF (up to $C33F) | program, tables, state. The cartridge shows itself at $8000 only while bytes are fetched: what the interrupt runs lies below that, but for the tunes' players and `hand.s`: it shows their banks and puts the program's back (`bank_now`) |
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

Banks: 0-3 the program (copied to memory at the start), 4-7 pictures (822 of 2 x 2 letters), 8 words, letters, maps and sprites, 9 scrolling written out and the hand, 10-21 the tunes, each with the player, 22 the film player, its pictures and scenes after it, then nine for the 18 missions (8 KB each: map, rules, words in both languages) and one for the code
that makes a war.

## On a MiSTer (29 December 2026): it runs
The cartridge starts on the C64 core and was played with a joystick: the intro film, the title menu with its demo war and the
night, the change to English, the Mandate's briefing with its face, and the start of mission 1. The mission clock went from
11:57 to 11:52 in about five seconds, so the speed is right. Later the same day the mouse and the keys played it too, and a war was
saved (**Gemt**), ended and continued with its map, sand and clock. Not tried there: a mission to its end, a save after a power-off, the sound.
Version 0.2.0 was played on 30 December 2026 with the keys and the mouse: a save during mission 1, a free war after it (no clock),
Continue with the mission's clock, and a refinery built. The panel broke up while the chip was written, as the interrupt that gives
it its letters came late and waited a whole picture for its line; it now sets them at once (`low.s`), and `save_test.py` counts it.
- A USB mouse is a 1351 when the core's menu has Hardware, Pot 1/2 at Mouse (bits 26 and 27 of its settings at 1).
- What the load file (MGL) needs: the core as `_Computer/C64`, and the cartridge as `type="f" index="1"`. Our first tries, on
  28 December, used index 0 and ended at BASIC's READY; that was the load file and not the cartridge.
- The first pad of the MiSTer is in port 1. There it plays until a mouse has moved; the core's option that swaps the joysticks puts it in port 2.

## What was learnt
- A tick is five pictures. With up to 20 units in play about three quarters of the time is used, the small map (drawn in what is left) included. The largest fights
  (80 units) have not been played here: the rules alone take half the time then. When a tick is late the war goes slower; pointer and music do not.
- The window scrolls a whole letter within one picture: 800 letters and 800 colours, begun when the raster has passed the map.
- Six sprites on a line take 17 cycles at its beginning: colours are changed in the right border of the line before, and never on or before a line where the VIC reads letters.
