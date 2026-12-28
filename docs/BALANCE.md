# Balance: what was decided and why

The roster (`rules/roster.toml`) is the truth. The two simulators propose, this page decides. Their full reports are `BALANCE-ECONOMY.md` and
`BALANCE-FIGHTS.md`; both describe the roster as it was before the changes below.

## Round 1 (2026-12-28)

| What | Was | Is | Why |
|---|---|---|---|
| mote: pace | 4 | 5 ticks a tile | the Quorum's income was far ahead after minute 4 |
| mote: carries | 8 | 6 | the same |
| hauler: carries | 48 | 56 | one lost hauler set the Mandate back too far early |
| refinery: sand | 250 | 200 | the Mandate's second refinery came two minutes late |
| borer: sand | 110 | 90 | the Remnant lives by many small diggers |
| mass driver: helium | 120 | 156 | came before the others' big weapon |
| stilt: hp | 110 | 100 | won too many duels for its price; the simulator asked for 88, which also broke it against long units |

Income at minute 4 now lies within 13 % between the three sides. Not taken: the dearer hive, the cheaper hauler and bay (they pulled against the
changes above), and the weaker bulwark (dear, slow, and meant to win duels).

**Tunnels** take time by distance (2 seconds, then 2 ticks a tile), not a fixed 4 seconds. A shaft behind the enemy's base is a plan, not a jump.

## Round 2 (2026-12-28): measured with the real rules
From now on the rules core itself is the scale: `python balance/arena.py` lets armies of the same price fight (two seconds for the whole table),
`python balance/tune.py` looks for the smallest set of changes that makes the fights fair, and `core/test/run.py` lets the computer play all pairs of
sides. The two older simulators stay as sketches; where they disagree with the core, the core is right.

| What | Was | Is | Why |
|---|---|---|---|
| `versus` heavy against fast | 150 | 160 | the triangle has to be felt |
| `versus` heavy against heavy | 100 | 70 | heavy units had no real enemy; now their duel takes time for the others to join |
| `versus` heavy against long | 80 | 40 | "long beats heavy" failed in 7 of 9 pairs |
| `versus` long against heavy | 160 | 170 | the same |
| lance, petrel, thrower: sight | 4 | 5 | they stood blind while the heavy walked in; they still reach farther than they see |
| spark | hp 32, 60 sand | 36, 50 | lost to troopers of the same price |
| stilt | damage 14, 100 sand | 17, 90 | lost to the bulwark by far |
| lance | hp 55, damage 20, reload 30, 110 sand | 56, 21, 28, 100 | |
| trooper | reload 9, 40 sand | 12, 50 | the best buy in the game, on top of the crews that come for free |
| bulwark | damage 22, 160 sand | 20, 170 | |
| rider, ox | hp 48; reload 14 | 53; 13 | |
| thrower | hp 60, damage 24, reload 34, 110 sand | 70, 25, 30, 120 | |
| helium in the comparisons | 3 or 4 sand | 2 | it comes on top of the sand from the dark fields |
| main building | - | scrapes together 19 sand a minute | a side without collectors and money sat there for ever |

**Now:** in all 18 pairs between the sides the right role wins at the same price. Mixed armies of 500 and 1000 sand end within 18 % of even
(mean of battles with and without the Quorum's signal); at 1500 sand the Mandate is far ahead, see below. Computer against computer, 72 games: Quorum 13 - 10 Mandate, Quorum 11 - 12 Remnant,
Mandate 13 - 11 Remnant, 2 without a winner after 33 minutes. (Most of what looked like a weak Quorum was a fault in the computer player.)

## Round 3 (2026-12-28): the Remnant gives something back
With tunnels, ambush, mines and whispers in the core, and played on all eight maps instead of two, the Remnant won 64 of 100 games against the Quorum
and 74 against the Mandate. A search over prices and times (144 games for each set and level, all three computer levels) gave the smallest set that helps:

| What | Was | Is | Why |
|---|---|---|---|
| borer | 90 sand, 14 s | 100, 18 s | its income ran away in long games |
| rider | 50 sand | 60 | the same price as a trooper for more hp, pace and two mines |
| burrow | 100 sand | 150 | riders at the enemy's door after 90 seconds |
| hive | 160 sand | 150 | the Quorum was a little behind |
| refinery | 200 sand | 180 | the Mandate lives with one hauler for very long |

**Now**, 96 games a pair on eight maps, normal level: Quorum 48 - Mandate 52, Quorum 52 - Remnant 48, Mandate 33 - Remnant 67; with the three seeds
of `core/test/run.py` 26 - 20, 26 - 20 and 25 - 23 games. Hard: 26 - 74, 39 - 61,
58 - 42. Easy computers are not even (the Remnant wins nine of ten): its borers need no orders, and an easy computer gives few. It does not matter much,
for the easy computer plays against people. All 18 missions can still be won.

## Round 4 (2026-12-28): made-up people

`core/test/person.c` is a made-up player in slot 0. It uses only the order calls and sees only what the fog lets slot 0 see. Three kinds:
beginner (one order every 6 s, builds the panel top-down, learns no counters, attacks with 6, never repairs), ordinary (one order every
2.5 s, power before houses, two or three collectors, a mixed group of 10, brings it home at half loss, defends first) and good (one order a
second, scouts once, picks the counter role from what it sees). `python core/test/person.py` plays each kind against each computer level,
all six pairs of sides, eight maps and two seeds (864 games, 8 at a time, at most 20 000 ticks each).

**Now**, two seeds, `-O2`:

| made-up person | against | wins | games | wins % | war minutes (median, low to high) | goal |
|---|---|---|---|---|---|---|
| beginner | easy | 77 | 96 | 80 | 5.2 (2.6 to 33.3) | 60-85: met |
| beginner | normal | 39 | 96 | 41 | 8.3 (3.3 to 33.3) | |
| beginner | hard | 35 | 96 | 36 | 6.6 (2.5 to 21.9) | |
| ordinary | easy | 81 | 96 | 84 | 7.6 (3.4 to 33.3) | over 90: missed |
| ordinary | normal | 52 | 96 | 54 | 8.7 (3.4 to 33.3) | 45-65: met |
| ordinary | hard | 42 | 96 | 44 | 7.6 (2.2 to 33.3) | 10-30: missed |
| good | easy | 91 | 96 | 95 | 4.6 (2.7 to 33.3) | |
| good | normal | 57 | 96 | 59 | 7.1 (2.6 to 33.3) | |
| good | hard | 38 | 96 | 40 | 6.2 (2.2 to 25.5) | 40-70: met |

Games with no winner after 33 minutes: 21 of 864. Wins by pair of sides are spread from 0 to 100 in a row (for example beginner against
easy: 44 to 100), so the 15-point check fails for most rows. Sixteen games a pair are too few for that check; it is reported, not hidden.
The war length check (8 to 25 minutes) fails for most rows: the medians run from 4.6 to 8.7 minutes, and only beginner against normal
(8.3) and ordinary against normal (8.7) are at the 8-minute floor.

**What changed.** The good person now waits for eight idle fighters, not six, when the enemy shows two fighters or fewer. With six it sent
small groups into the hard computer (good against hard 36 in the four-seed run); with eight it is 40.
No other number in `core/ai.c` changed. Tried, with four seeds: the easy look-rate mask 0xF0 and 0xF8 (the one in `core/ai.c` is 0xE0; 0xF8 lifts ordinary
easy to 94 but beginner easy to 99), easy wave 5 and 8 (no difference), normal wave 5 and 7, hard wave 1, 2 and 3, hard idle 5 and 10,
and building on every look for all levels. None of them moved more than one goal, and the easy-rate change trades the beginner goal for
the ordinary one. Left as it was: the levels' numbers match the original, so `core/ai.c` is unchanged.

**What is left.** Ordinary against easy needs more than 90 and beginner against easy must stay under 85: the same easy pace moved both
in these tests, so one level number could not meet both. Ordinary against hard needs 10 to 30, but it wins 40 to 45 against hard; hard does not respond to
the wave and idle knobs. Good against hard is at 40, which is the bottom of its goal. Pair spread is too big for a 2-seed check.

Checks: `python core/test/run.py` passed (rules 46 hold on the PC and on the 6502, fight, walk and game checksums same, missions 18,
computer games 144 with 4 without a winner, levels hard beats normal in 71 of 100, normal beats easy in 79 of 100, saves). The checksums
in `core/test/run.py` did not change: `ai.c` is the same as before. `python core/missions.py test`: 18 missions ok, checksums same.
`c64/game/build.py` built: the game is 37692 bytes, the title tune has 1768 bytes free, the films fit.

### Round 4 check (2026-12-28, lane check-fair)

A second reader found one fog leak in the made-up people, now fixed. `put()` chose a spot with `nox_can_build` and `street()`, and both read
the occupancy of tiles in the fog, so a spot next to a hidden enemy building was refused or skipped without the person seeing it. Now a
spot is used only when every tile of its house and street is in sight (`area_seen()`). Nothing else reads a hidden enemy thing: enemy
units and buildings are read only when `seen()` is true; the rest is own state, public terrain and sand. Each act gives at most one order;
a group command to up to 10 fighters is one act.

The fix costs the person about 10 points on most rows. Eight seeds, eight maps, 3456 games, wins in percent:

| made-up person against | before the fix | after the fix | goal |
|---|---|---|---|
| beginner vs easy | 75 | 59 | 60-85: out by one point |
| beginner vs normal | 38 | 28 | |
| beginner vs hard | 31 | 22 | |
| ordinary vs easy | 86 | 76 | over 90: out |
| ordinary vs normal | 50 | 42 | 45-65: out |
| ordinary vs hard | 42 | 37 | 10-30: out |
| good vs easy | 92 | 82 | |
| good vs normal | 53 | 43 | |
| good vs hard | 39 | 34 | 40-70: out |

Two seeds after the fix (864 games): beginner vs easy 64, ordinary vs normal 56 and good vs hard 41 meet their goals; ordinary vs easy 76
and ordinary vs hard 40 miss. Games without a winner: 32 of 864 (21 before); 136 of 3456 at eight seeds (111 before). Median war lengths at
eight seeds run from 5.4 to 9.2 minutes. So the two-seed table above was too kind: at eight seeds, after the fix, no goal is met. The goals
were set on the two-seed table and are not changed here.

**Not changed: the far corner.** When it knows no enemy building, the person sends its army, and its scout, to the far corner of the map
from its main building. `person.c` and `game.c` start the computer's main at the opposite corner, so this is where the enemy starts: the
person knows the start, not the buildings. A player on a two-start map might guess the same, but that is more than a player knows. Sending
the army to the map centre instead (the scout still goes to the far corner) drops the person to beginner vs easy 36, ordinary vs easy 62,
and 268 games without a winner at eight seeds. A fair way to scout needs its own design, so it is left open.

Checks after the fix: `python core/test/run.py` exit 0 (rules 46 hold on the PC and on the 6502; fight, walk and game checksums the same;
missions 18; levels and saves ok); `python core/missions.py test` 18 ok; `c64/game/build.py` game 37692 bytes, title tune 1768 bytes free,
47 of 64 banks. Re-run the table with `python core/test/person.py --seeds 8`.

## Open
1. The hopper (130 sand, 30 helium) loses to everything but long units; its flight is in the core now, but these fights were run without it, so it is not judged.
2. Mandate against Remnant swings with the seeds at the normal level (33 to 67 in one set of 96 games, 25 to 23 in another), Quorum against Mandate 26 to 74 at the hard one.
3. Outside its signal the Quorum loses mixed fights by about 50 %, inside it wins by about 40 %. That is the idea, but the swing may be too big.
4. The computer player has three levels but always builds in the same order.
5. In big battles (1500 sand and more, 25-40 units a side) the Mandate keeps about half its army against either enemy: its range pays more the
   thicker the crowd. Computer games are even all the same, for such armies are rare on a map of 32 x 32.
6. The duel lines ("beats", "beaten by") in `UNITS.md` were computed from the numbers of round 1.
