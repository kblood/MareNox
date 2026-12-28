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
| `missions.py` -> `missions.h` | from `missions/*.toml`; it also plays them (`missions/README.md`) |
| `tables.py` -> `tables.h`, `tables.c` | from `rules/roster.toml` |
| `maps/*.txt`, `maps/mapgen.py` -> `maps/maps.h` | maps of 16 x 16 letters, a letter is 2 x 2 tiles |
| `test/run.py` | the whole test, about 5 s: `rules.c` (rule by rule), `bench.c` (cycles, PC against 6502), `game.c` (computer games) |

See a game: `core/built/game.exe 0 1 0 1 20000 500` (sides 0 Quorum, 1 Mandate, 2 Remnant; map; seed; most ticks; a line every 500).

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

| | Cycles a tick, mean | Worst |
|---|---|---|
| a computer game, first 2.5 minutes | 9 400 | 28 300 |
| 80 units in a fight, 40 buildings | 50 200 | 82 300 |
| 80 units walking | 54 300 | 91 700 |

A PAL C64 has 98 000 cycles in a tick (5 pictures). The rules may use 45 000 on average; a full fight is still a little over. The view must
let a tick last over a picture when it has to: the game then slows down a little, it does not go wrong.
Memory: about 13 KB of state (way fields 6 KB, map 3 KB, the rest units, buildings and fog). Code about 20 KB, for a cartridge bank.

## Rules as built, where the plan left them open
- Range is a circle: `dx*dx + dy*dy <= r*r + r`. Long units cannot hit nearer than 2 tiles.
- Building on sand is forbidden. A building's queue holds one kind.
- A veteran (3 kills) heals 1 hp every 16 ticks. A pad heals units beside it.
- Units who were sent to the same place rest beside those who got there first.

## Not in the core yet
Tunnels and the mole's digging, ambush, the Whisper's take-over, mines, the hopper's flight, the Deep Hammer's shot, boulders that break and
block the view, the kettle's use of helium, the player's saved games.
