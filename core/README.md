# The rules core

C89, whole numbers of 8 and 16 bits, no library, no malloc, no recursion, no floats. The same orders give the same state after every tick on
every machine; `nox_checksum()` tells it. A tick is a tenth of a second. `nox.h` is all a view, a menu or a test needs.

| File | What |
|---|---|
| `nox.h` | the public face: start, tick, orders, building, the state a view may read, the events of the last tick |
| `nox_int.h` | what the core's files share, and the numbers that are not in the roster |
| `nox.c` | start, tick, checksum, making and removing units |
| `see.c` | fog, the night, the Quorum's signal |
| `way.c`, `move.c` | the way round what stands still; one step of a unit |
| `fight.c` | targets, shots, damage, turrets, big weapons |
| `work.c` | buildings, production, power, sand and helium |
| `ai.c` | the computer player |
| `mission.c`, `mission.h` | wars with a task (`-DNOX_MISSIONS`): goals, timetable, named things |
| `save.c`, `save.h` | saved games (`-DNOX_SAVE`): the whole war as a file of bytes, and back |
| `missions.py` -> `missions.h` | from `missions/*.toml`; it also plays them (`missions/README.md`) |
| `tables.py` -> `tables.h`, `tables.c` | from `rules/roster.toml` |
| `maps/*.txt`, `maps/mapgen.py` -> `maps/maps.h` | maps of 16 x 16 letters, a letter is 2 x 2 tiles |
| `test/run.py` | the whole test, about 2.5 minutes (2 min 23 s on 2026-12-29): `rules.c` (rule by rule), `bench.c` (cycles, PC against 6502), `game.c` (computer games), `save.c` (saved games), `junk.py` (a million orders for things that do not exist: `junk.c`, PC, sanitizers, WebAssembly) |

See a game: `core/built/game.exe 0 1 0 1 20000 500` (sides 0 Quorum, 1 Mandate, 2 Remnant; map; seed; most ticks; a line every 500).

Levels: `nox_level(slot, 0..2)` after the start. Easy looks an eighth as often, pays 2 eighths of the sand a load brings home on every side, its Remnant diggers dig at a third of normal's pace (26 ticks a grain, normal 8), and its waves stop growing at 7 fighters (normal and hard 15). Against a human, the first wave waits 6.8 minutes on easy, 3.2 on normal and 2 on hard (`FIRSTT`, 16 ticks a step). Normal pays 7 eighths on the Quorum, 6 on the Mandate and 8 on the Remnant, and its computer also sends the first wave with 12 fighters from 3 minutes. Hard pays 8 eighths on every side and starts its waves at 3; it favours seen, weakened buildings. The computer's big weapons fire at seen buildings at every level; normal and hard also send moles and whispers through shafts, and every level lays mines. The table is at the top of `ai.c`, by level and side. `test/levels.c` plays the levels against one another.

## How it stays cheap
- **Nothing happens, nothing costs.** A unit has a wake time (`u_wake`); the tick only compares a byte. At most 6 units of a side act in one
  tick, the rest a tick later.
- **Whose a thing is, its number says.** Units 0-39 and buildings 0-23 are slot 0's.
- **Fog in 16 x 16 cells** on every map size. A unit marks its cells when it enters a new one; a mark fades by itself. No picture is rebuilt.
- **Straight on, until it is blocked.** Then the unit asks for a way field: from the goal outwards, for every tile, which way to go. All units
  with the same goal share it. It is made 20 tiles a tick, less when many units act. Six fields are kept.
- **At most 3 target searches** a side, a tick.
- **Buildings work every fourth tick**, so their times count in steps of 0.4 s.

## Measured on the 6502 (mos-sim, -Os, 32 x 32 tiles)

The figures are `core/test/run.py`'s bench lines on 2026-12-29 (commit 8732b3c). Limits there: 62 000 for the fight and the walk, 20 000 for the game.

| | Cycles a tick, mean | Worst |
|---|---|---|
| a computer game, first 2.5 minutes (1500 ticks) | 18 100 | 68 400 |
| 80 units in a fight, 40 buildings | 60 700 | 101 900 |
| 80 units walking | 58 700 | 112 100 |

A PAL C64 has 98 000 cycles in a tick (5 pictures). The rules may use 45 000 on average; a full fight of 80 is over. The view must
let a tick last over a picture when it has to: the game then slows down a little, it does not go wrong.
Memory: about 10 KB of state (way fields 3 KB: half a byte a tile; map 3 KB; the rest units, buildings and fog). The bench program for the game part (`run.py` prints it) has 36 108 bytes of text, with the test's own printf, and 1 897 bytes of rodata.
What is marked `NOX_LATE` is never called while a war is being set up: the C64 puts it where the start code was. What is
marked `NOX_HIGH` is never called directly by the computer player: the C64 puts it above $A000, out of sight of that code.

## Saved games (`-DNOX_SAVE`)
`save.h` has the API. A save is a head (the letters `MNOX`, a version, the sizes of the war, the mission's number), every variable of
the war, and a 2-byte check. A 32 x 32 war with 40 units and 24 buildings a side takes 10 402 bytes; the smaller one on the 6502 takes
9 170. Numbers wider than a byte are written low byte first, so a file reads on every machine. `nox_state`, `way_state`, `ai_state` and
`mission_state` hand their variables over, one list for saving and loading alike. A load checks the head first and refuses a wrong one
without touching the war; a file that is cut, damaged or longer ends in an empty war. A mission is given again by its number and its
rows (`nox_save_mission`); the rows are not in the file. `test/save.c` plays the round trips and the damaged files.
`nox_checksum32()` (`save.c`) is a 32-bit sum over the same list, without the events (`g_nev`, `g_ev`): two machines that play one war compare it.
`nox_checksum()` keeps its 16 bits. `test/coverage.py` finds every variable of `core/*.c` and fails when one is neither in that list nor named in its
`EXCEPT` with a reason (scratch of a call, the caller's callbacks, the mission data the caller gave).

## Orders as bytes (`-DNOX_LINK`)
`link.c` (`link.h`) reads and writes the orders of one bundle (codes 0 to 7 are the core's; 8 to 14 are the engine's and are refused),
checks each order and carries out the ones that pass: `link_do`. A refused order changes nothing, and `link_apply` returns how many it did not do.
`nox_end(slot)` (`nox.c`) ends a war for one slot or agrees a draw. `test/link.c` plays the round trips of every code, one refusal
for each check with an allowed twin that does change the war, the mission refusals, every single byte of the sum list, and a million
random bytes into running wars (all three pairs of sides, a free war and missions); `test/run.py` runs it on the PC at -O0 and -O2, under
the address and undefined-behaviour sanitizers, and as WebAssembly, and wants the same sum everywhere. Without `NOX_LINK` none of it is built.
The rules print (`tools/rules_print.py`, a CRC-32 over `core/*.c`, `core/*.h`, `core/maps/*.txt` and `missions/*.toml`; `--header` writes
`NOX_RULES`) is checked by `test/rules_print.py`.

## Rules as built, where the plan left them open
- Range is a circle: `dx*dx + dy*dy <= r*r + r`. Long units cannot hit a unit nearer than 2 tiles. A long unit beside a building (its
  edge, 1 tile off) does hit it: the attack order it stood beside could not be carried out otherwise (`test/attack.c`).
- **The goal for a view** (`nox_goal`, `mission.c`): the place of the first "at" win line (radius 2), or, for a "gone" line, the thing named
  there, once slot 0 has seen it. It is only for drawing the way to a win; the rules do not read it (`test/goal.c`).
- Building on sand is forbidden, a mine or not on it. A building's queue holds one kind.
- A Mandate veteran (5 kills) heals 1 hp every 16 ticks, as `see.c` does. A pad heals units beside it.
- **Signal** is drawn in fog cells: the core's radius is 10 tiles, the mast's 8, a relay's 6, rounded to the nearest cell (on the
  64 x 64 map, where a cell is 4 tiles, these come to 12, 8 and 8 tiles).
- Units who were sent to the same place rest beside those who got there first.
- When somebody is under fire, idle fighters of the same side within 7 tiles of the shooter come to help.
- **Tunnels:** a Remnant unit sent to a shaft of its own walks to the nearest one and comes up there, when that is quicker. 4 seconds and 2
  ticks a tile. If the shaft it goes to falls, it comes up at the next one.
- **The mole** digs 10 ticks a tile, straight, under everything, with up to 2 riders, oxen or throwers who stand beside it and have the same
  order. It comes up after 2 more seconds, 20 damage to all on 3 x 3 tiles.
- **The hopper** flies when it is sent more than 3 tiles, 3 ticks a tile, with up to 2 troopers in the same way; then it rests 10 looks of 8 ticks, 8 s
  (faster while its side holds any pad: about 3 s) and walks meanwhile.
- **Hiding:** a Remnant fighter that stood still for 3 seconds is seen from 2 tiles only; its first shot does half as much again. A Quorum
  watcher finds it within 5 tiles.
- **The whisper** needs six looks, 8 ticks apart (40 ticks), at a machine below half its hp within 3 tiles; then it is ours, with its hp, and its load is paid in.
- **Mines:** a rider sent to its own tile lays one, 2 in its life; 30 damage to who walks or drives there and is not of the Remnant. A mine on sand or dark ground leaves that ground unbuildable (the ground type is bits 0 to 2 of the ground byte).
- **Boulders** break after 7 blows of a trooper or 1 of an ox sent there with `NOX_ATTACK`; 30 sand are left.
- **The Deep Hammer** hits every enemy house once, 120, on 8 tiles straight from one of our shafts through the tile that was named.
- **Riders** die with the mole or hopper they ride: when the carrier leaves the map, they leave with it, before its number can be given to
  another unit.

## Refusals and the end of a war
- **Orders at the door.** `nox_order` does nothing for a unit that is not there or is under or in the air, for an order above attack (the
  codes 3 and 4 are the core's own modes), and for a goal on the wall (x or y 0 or 31): nothing can stand or drive there. A stop needs no
  goal. `nox_field` refuses a goal on the wall too. A mission's own orders and the computer go through the same paths; the computer's goals
  are buildings and units, which are inside. `nox_hit` does nothing for a target that is not a unit or building that stands,
  `nox_can_build` says no for a kind that does not exist, and `nox_level` ignores a level above 2 (`test/rules.c`, `refusals`).
- **A draw.** When both sides lose their last building in the same tick, `nox_winner()` is `NOX_DRAW` (0xFE). A mission cannot draw (its
  end comes from its lines), and in a mission a draw counts as a loss in every view. Every view words it: "Draw" / "Nobody holds this
  ground." on the PC and the Amiga, "Draw" on the web, "DRAW: nobody holds it." on the C64 (23 letters at most on the panel).
- **The junk test** (`test/junk.c`, `test/junk.py`): a million calls of every entry point with numbers that do not exist, from a fixed
  seed. A refused call must leave the checksum as it was; the sum is the same on the PC and as WebAssembly; the PC run is also clean under
  the address and undefined-behaviour sanitizers.
- **C64 cost, this branch (2026-12-30).** `NOX_LINK` is not built for the C64. `c64/game/build.py` builds and prints 658 bytes free for the program, the same as before the link and the sum (measured in this worktree). The start code (`.cold`, 4 KB before `.resume`) fits; `mission.c` keeps the head with a flag instead of reading it twice, which kept it inside.
- **C64 cost.** When these checks were added, the C64 build measured about 110 bytes of program code (the free bytes went from 212 to 102).
  On 2026-12-29 `c64/game/build.py` printed 1254 bytes free. On 2026-12-30 it printed 658 both on `next` and on the lane branch (a build of `next` made from `git archive`), so the 1254 figure does not reproduce. Nothing was left out for the C64: its program can send every one of them, and the checks are in every build.
  The draw's decision is a plain statement in `nox_tick`: moving it to a helper marked `NOX_LATE` overflowed the `.late` section.

## Not in the core yet
Boulders that block the view, the kettle's use of helium, a watcher that shows mines.
