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

## Round 5 (2026-12-28): the levels get strength, the made-up people get fair

**The made-up person** (`core/test/person.c`) no longer knows where the enemy's main building stood. A scout (the cheapest fast unit) searches the corners and edge middles it has not seen, nearest first, and the person keeps every enemy building it has seen. The army goes to the nearest remembered building, else to where the last attackers were seen, else waits at home for the scout. A beginner builds another house when nothing on its panel can be made, instead of sitting on sand. The good person keeps a second gathering house and saves sand for it. A retreat goes to a point beside the main building, not onto it. An army that has waited 1200 ticks sends the group it has (four or more). The person found the enemy's buildings in 88 to 90 % of the games, at a median minute of 2.1.

**Fog fix (found in the check of this round).** The person read the sand of every tile for its hive and refinery spots, also ground the fog had never shown. The screen draws never-seen ground black, so the person now reads sand only where the fog has shown it (`sand_at` in `person.c`). The effect is small (ordinary against normal 45 to 42 on seeds 9 to 16, ordinary against easy 87 to 86 on seeds 1 to 8). The table below is after the fix.

**The computer levels** (`core/ai.c`, `core/work.c`) change two numbers. The sand a load brings home is paid in eighths: easy 3 (a little over a third of normal), normal 8 (as before), hard 14 (about 1.75 times normal). Hard has more income than normal on purpose: the level is meant to press the ordinary person. Easy's waves stop growing at 7 fighters, where normal's stop at 15. Easy still looks an eighth as often, and hard starts its waves at 3, as before. Normal is unchanged: 216 normal-level games (all pairs of sides, eight maps, seeds 1 to 3) give the same checksums as Round 4. The level code costs 102 bytes of the 150 allowed on the C64 (game 37794 bytes; Round 4 was 37692; 800 bytes free of 902). The saved-game format did not change.

**What each level does, in plain words**

- Easy: looks at the map one time in eight. Its sand is worth 3 eighths (a little over a third) of what its collectors bring home, and of what its Remnant diggers dig, so it builds slowly (Round 6: the diggers paid in full before). Its waves stop growing at seven fighters; normal's stop at fifteen.
- Normal: as in Round 4. Nothing changed.
- Hard: its sand is worth 10 eighths for Quorum and Mandate (a quarter more than normal; Round 5 had 14), and the Remnant's diggers keep normal's pace (Round 6). It starts its waves at three fighters, and its big weapon hits the first building on its list. Good people win least against it.

**Before and after.** Before is Round 4 (the code as it was, measured in the Round 4 check and again on seeds 9 to 16). After is this round. Wins in percent of games, all three kinds, all six pairs of sides, eight maps.

Seeds 1-8 and 9-16 were used for the tuning; seeds 17-24 and 25-32 are holdouts, run once with the final numbers.

| made-up person against | Round 4, seeds 1-8 | Round 5, seeds 1-8 | Round 4, seeds 9-16 | Round 5, seeds 9-16 | Round 5, seeds 17-24 (holdout) | Round 5, seeds 25-32 (holdout) | goal | result |
|---|---|---|---|---|---|---|---|---|
| beginner vs easy | 59 | 66 | 53 | 61 | 64 | 67 | 60-85 | met on all four |
| beginner vs normal | 28 | 17 | 27 | 19 | 20 | 15 | none | |
| beginner vs hard | 22 | 3 | 16 | 2 | 1 | 1 | none | |
| ordinary vs easy | 76 | 86 | 75 | 83 | 81 | 83 | over 90 | missed on all four |
| ordinary vs normal | 42 | 45 | 46 | 42 | 40 | 38 | 45-65 | met on seeds 1-8 only; missed on the other three sets |
| ordinary vs hard | 37 | 14 | 29 | 11 | 10 | 15 | 10-30 | met on all four (10 on seeds 17-24 is the bottom) |
| good vs easy | 82 | 86 | 86 | 85 | 83 | 83 | none | |
| good vs normal | 43 | 44 | 49 | 48 | 45 | 41 | none | |
| good vs hard | 34 | 13 | 35 | 14 | 13 | 12 | 40-70 | missed on all four |

Games without a winner after 33 minutes: 136 of 3456 in Round 4; in Round 5 41 (seeds 1-8), 62 (9-16), 59 (17-24) and 54 (25-32), about 1.5 to 2 %. On seeds 1-8, 35 of the 41 have the Quorum as the person's side and 21 are on the crater and rims maps. In one trace (beginner, Quorum against Mandate, crater, seed 1) both sides starve: the beginner keeps two collectors and holds under 50 sand for 20 000 ticks. Median war length against normal over all kinds: 7.7 (seeds 1-8), 7.5 (9-16), 7.8 (17-24) and 7.6 (25-32). The ordinary person's median war against normal fell from 9.1 (Round 4, seeds 9-16) to 7.3; this round did not isolate the cause.

**Sides, for a person, on easy.** The pairs under 30 % in every seed set: beginner Quorum against Remnant (5 to 11 %) and beginner Mandate against Remnant (12 to 25 %). The Remnant computer beats both people almost always. No ordinary or good pair is under 30 % on easy. A Remnant person beats easy almost always (98 to 100 %). In computer games the Remnant side is also strongest: normal against easy on seeds 17-24, the normal computer wins 254 of 768 games with the Remnant, 218 with the Quorum and 178 with the Mandate.

**Computer sight.** The computer (`core/ai.c`) is not fogged. Its army goes to any building of the enemy from the enemy's whole list (`army`), its big weapon fires at any enemy building, and it puts its turret houses next to the enemy's main building. This was so before Round 5 and is not changed here: changing it would change normal's games. The made-up person is the only fair player in these checks. A fair computer is an owner decision.

**Missed goals, honestly.**

- Ordinary against normal is 45 on seeds 1-8, which was tuned, and 38 to 42 on the three other sets, which were not. The goal of 45 to 65 is missed on three of the four sets. Not moved here: the levels were tuned on seeds 1-16, so the holdouts are the honest number.
- Ordinary against easy stays at 81 to 86, under the 90 floor. Easy's look rate is the only knob that moves it, and the look rate that is fast enough also breaks beginner against easy (Round 4). Easy's income and wave cap make little difference to it.
- Good against hard is 12 to 14, under the 40 floor. Hard's income moves ordinary against hard and good against hard together. On seeds 9 to 16, hard at Round 4 income (8) gives ordinary against hard 31 and good against hard 34; hard at 14 gives 11 and 15. No income meets both bands. Good's own strength is a person change, not a level change, and that is not done here.
- The war length goal (8 to 25 minutes on normal) is missed: the median is 7.5 to 7.8 on all four sets. The person's fairness made normal wars a little shorter. Normal cannot change, so this is reported, not moved.
- Beginner against easy is met on all four sets, but two sides are under 30 % (see "Sides" above). Not moved here.

**Computer levels on the holdouts.** Computer against computer, seeds 17-24 (768 games a pair of levels): hard beats normal 681 times (88.7 %, goal 60 or more) and normal beats easy 650 (84.6 %, goal 75 or more). Both goals are met on the holdout.

**How it was tuned.** About a dozen level and person settings were run on seeds 1 to 8, and the final numbers on seeds 9 to 16. That is fewer than the 20 to 40 settings asked for: most of the time went into eight-seed runs, which the decisions rest on, not two-seed runs. Seeds 9 to 16 were looked at for easy 4 and easy 3 before 3 was chosen, so they are a check, not a clean holdout for the easy number. Seeds 17 to 32 were run once, with the final numbers, and were not used to choose anything.

**Five tips for a new player**, from what the losing made-up people did wrong:

1. Scout before you commit. The person that sat at home with no scout did not know where the enemy was. Send one fast unit to the corners and edges first, nearest first, and keep what you have seen.
2. Do not sit on sand. When nothing on your panel can be made, build another house. The beginner that waited let its sand lie idle.
3. Grow the collectors with the mine. The ordinary person kept three collectors and ran short as its houses went on making units.
4. Keep the hive, or save sand for a second one. The good person lost its gathering hive, could not pay for another, and did not recover.
5. Do not wait for a full group. An army that waits for ten fighters while sand sits idle loses. After about 1200 ticks, send the four or more it has.

**Checks.** `python core/test/run.py`: exit 0. Rules 46 hold on the PC and on the 6502; fight, walk and game checksums the same; missions 18, checksums the same; computer games 144 with 4 without a winner; hard beats normal in 85 of 100 (at least 60), normal beats easy in 84 of 100 (at least 75); saved games ok, 10 402 bytes on the PC and 9 170 on the 6502. `python core/missions.py test`: 18 ok, exit 0. `python web/build.py` and `python web/scenes-build.py`, then `node --test` on `web/test/*.test.mjs` with `PC_CLANG` set: 126 tests, 126 pass. `python c64/game/test.py`: all well; the normal rich war never under 8.5 ticks a second of 10. `python c64/film/test.py`: all well, 29 films. The stored checksums did not change: the normal games are identical to Round 4, and easy and hard games change as they must.

**The audit of this round (a second reader, same day).** The save test (`core/test/save.c`) played normal computers only; its wars now take easy, normal and hard in turn, so the saves of each level are tried mid-war. A save written by the build before this round loads in this build and continues with the same checksums (normal wars). 144 normal games of `game.c` give the same checksums as before this round. The sand counter is 16 bits: the highest sand a computer held in the 18 hard games tried was 1918, far from 65 535; the longest of these games ended within about 6 000 ticks, so a much longer war is not measured. The C64 game is 37 794 bytes with 800 free; the C64 test and the film test are all well on the simulator. The made-up person's fog fix is described above; its numbers were re-run on all four seed sets.

**Not checked.** `c64/game/vice_test.py` (the VICE emulator) was not run, since no emulator runs on this PC. No browser test was run. The person sweeps were not run on the other two machines.

## Round 6 (2026-12-28, lane sides): the levels depend on the side; the made-up people are fairer

**Why the Remnant wins on easy.** Ten lost wars of the beginner (Quorum against the easy Remnant, maps 0 to 4, seeds 1 and 2, traced in the code of Round 5): the first computer attack came between minute 2.9 and 4.4, with 1 to 5 fighters. By then the Remnant had four borers, a minehead, a burrow and a nailer (a turret). The beginner had 5 or 6 buildings, two motes, under 220 sand, 4 or 5 fighters and no turret in any of the ten (its thorn was never built). By minute 8 to 10 the Remnant had 7 to 9 fighters and 6 to 8 borers, and its sand stood at 500 to 3500, while the beginner had no collectors left and no hive to rebuild. Two reasons, in plain words:
1. A borer digs a grain every 8 ticks straight into the treasury (`borer()` in `core/work.c`). It is not paid by the level's eighths as a load is, so the easy Remnant had its full income whatever the level said.
2. The beginner kept two motes all game and spent its sand on fighters whenever the next house was not yet affordable, so its turret (80 sand) never came: it bought fighters at 40 to 50 sand before it could save for the turret.

**What changed.**
- The beginner stands its turret before it makes a fighter (`units()` in `core/test/person.c`). This is a change of the made-up person: a beginner with no turret is not a real beginner.
- The level numbers are a small table by level and by side in `core/ai.c` (`PAY` by level and side, `DIG`, `MAXW`, `FIRSTW` by level). `PAY` is sand paid in eighths for a load; `DIG` is the ticks a Remnant digger waits between two grains (the pace it always had is 8; easy is 21, a third of normal's rate).
- `ai_dig()` (new) sets the digger's wait. `core/work.c` changes one line in `borer()` to use it. This is outside `ai_pay`, and it is the only change outside `core/ai.c` and `ai_pay`. Normal stays 8, so normal games are the same.
- Hard: Quorum and Mandate pay 10 eighths (was 14); Remnant diggers keep the pace of Round 5 (8). Hard's ordinary people win 21 % instead of 7 % on seeds 1 to 8 once the diggers' pace was shortened (see below).
- The good person: it stands its turret at home once its fighter house stands; it goes first for an enemy building with no turret within 6 tiles of it; it keeps six fighters before its houses (the ordinary keeps four). The ordinary person is unchanged.
- The made-up person's checks now use this round's goals (`core/test/person.py`): beginner 60 to 90 % against easy, every pair of sides at least 40 %; ordinary over 90 % against easy, every pair at least 70 %; ordinary 10 to 30 % against hard, no pair under 3 %; good at least 65 % against normal; good 40 to 70 % against hard. The old check (every pair within 15 points of its row mean) is still printed, as it was.

**Before and after** (made-up people, wins in percent, all six pairs of sides, eight maps; before is Round 5's code, after is this round). Seeds 1-8 were used for the choices.

| made-up person | against | before (seeds 1-8) | after (seeds 1-8) | after, holdout seeds 33-40 (one run) | goal | result |
|---|---|---|---|---|---|---|
| beginner | easy | 66 | 81 | 85 | 60-90 | met on both sets; pairs at least 50 (holdout 56) |
| beginner | normal | 17 | 18 | 14 | none | |
| beginner | hard | 3 | 5 | 5 | none | |
| ordinary | easy | 86 | 98 | 99 | over 90 | met; every pair at least 95 (holdout 97) |
| ordinary | normal | 45 | 45 | 42 | 45-65 | met on seeds 1-8; missed on 33-40 |
| ordinary | hard | 14 | 21 | 23 | 10-30 | met; no pair under 6 (holdout 3, the lowest pair) |
| good | easy | 86 | 100 | 99 | none | |
| good | normal | 44 | 47 | 52 | 65 or more | missed |
| good | hard | 13 | 24 | 28 | 40-70 | missed |

Pairs (person's side against the computer's side), seeds 1-8, before to after:
- beginner against easy: Quorum-Remnant 9 to 86 (the goal is 40), Mandate-Remnant 25 to 50, Remnant-Quorum 100 to 100.
- ordinary against easy: Quorum-Remnant 62 to 97, Mandate-Remnant 58 to 95.
- ordinary against hard: Remnant-Mandate 0 to 6, Remnant-Quorum 2 to 6, Mandate-Quorum 3 to 22.
- good against normal: Mandate-Mandate 48 to 42 (Quorum-Mandate 69 to 70, Remnant-Mandate 17 to 25; the spread is still large).

**Computer levels, computer against computer, the checks of `core/test/run.py`**: hard beats normal in 79 of 100 (at least 60; Round 5 had 85), normal beats easy in 98 of 100 (at least 75; Round 5 had 84). Normal games (144 computer games, `game.c`, levels, saves) have the same checksums as in Round 5, and the fight, walk and game checksums are the same.

**Missed goals, honestly.**
- Good against normal is 47 on seeds 1-8 and 52 on the holdout; the goal is 65. Knobs of the good person were tried one at a time (period of an order, group size, collectors per house, second house sand, stale time, early fighters, the retreat at 3/4 and 2/3 of a group): none moved it more than 3 points, the retreat earlier made wars stop without a winner. The early rush of the normal computer (five fighters at about minute 2) is the first thing that beats the good person; it is not solved here.
- Good against hard is 24 on seeds 1-8 and 28 on the holdout; the goal is 40. Hard's sand moves ordinary and good together: ordinary against hard is 21 and 23 at this setting, and good is only a few points above ordinary.
- Ordinary against normal is 45 on seeds 1-8 (goal 45 to 65, met) and 42 on the holdout (missed, as in Round 5).
- Beginner against easy is 85 on the holdout: inside the new goal of 60 to 90, but with 85 the beginner is near the top of its range.
- Pair floors: ordinary against hard has a pair at 3 % on the holdout (Remnant-Mandate, 3); seeds 1-8 has its lowest pair at 6. On seeds 9 to 16 (a check, run after the last choice) the ordinary against hard is 17 and its lowest pair is 2 %: under the floor of 3 %.
- The 15-point spread check of Round 4 still fails on most rows.
- Median war length (normal, all kinds): the medians are 6.9 to 8.3 minutes on seeds 1-8. The goal "8 to 25 minutes on normal" is dropped. 7 to 8 minutes on average is accepted for now (decided by the project's lead), with the spread shown: 2.7 to 33.3 minutes for the ordinary against normal (median 7.3), 2.9 to 33.3 for the good against normal (median 6.9), 3.5 to 33.3 for the beginner against normal (median 8.3), and 2.6 to 33.3 for the ordinary against easy (median 4.0).

**Code size and tests.** The C64 game is 37835 bytes; HEAD was 37794: 41 bytes more (limit 60). `python core/test/run.py`: exit 0 (rules 46 hold on the PC and on the 6502; fight, walk and game checksums the same; missions 18, checksums the same; computer games 144 with 4 without a winner; levels as above; saves ok). `python core/missions.py test`: 18 ok. `python c64/game/test.py`: all well. `python web/build.py` and `python web/scenes-build.py`, then `node --test web/test/*.test.mjs` with `PC_CLANG` set: 126 tests, 126 pass.

**Tuning.** About 30 settings on seeds 1 to 8 (hard's sand per side, easy's diggers' pace, the good person's knobs, the retreat). Seeds 9 to 16 were run once as a check after the last choice; seeds 33 to 40 were run once for the record, with the final numbers. The levels' numbers are in `core/ai.c`; the made-up person's in `core/test/person.c`.

**Not checked.** No emulator, no browser, no other machine. The old-save check is the save test of `core/test/save.c` (a save written in this build loads in this build); a save written by the HEAD build was not loaded by this build. The made-up person is still the only fair player: the computer is not fogged (see Round 5), so the computer's early rush is not a fair one for a human either. A fair computer is an owner decision.

## Missions (lane sides-2, 2026-12-28)

The made-up people play the 18 missions (`core/test/person.py --missions`, 16 seeds each, `core/test/person.c` in the mission build). A
person knows its own things, the goal line (the win conditions of the mission's rules), its panel as the mission allows it, and what the
fog shows. It does not read the timetable. Goals that the lane had to check: mission 1 of each side, beginner 85 % or more; missions 2
and 3, ordinary 70 to 95 %; 4 and 5, ordinary 50 to 85 %; 6, ordinary 35 to 70 % and good 65 % or more.

Changes of numbers: `quorum-1` start sand 400 to 500 (beginner 81 % to 94 %); `remnant-4` start sand 400 to 800 (ordinary 6 % to 62 %).
The Start lines of `docs/missions/quorum.md` (Q1) and `remnant.md` (R4) say the new sand. Person changes (not numbers): the goal is read
from the rules; named things are escorted and hit when the fog shows them; a threat near any own house is a threat; a group that cannot
grow goes out as it is; a field of dark sand is set for the helium; the collectors of a mission are 3, 5 and 6.

Missed goals, 16 seeds, from the table below (the lane's target is in brackets):

- Ordinary in mission 2 and 3: quorum-3 100 % (70-95), mandate-2 100 % (70-95), remnant-2 100 % (70-95), remnant-3 100 % (70-95).
- Ordinary in mission 4 and 5: quorum-4 100 % (50-85), quorum-5 88 % (50-85), mandate-4 94 % (50-85), mandate-5 0 % (50-85), remnant-5 100 % (50-85).
- Mission 6: quorum-6 ordinary 100 % (35-70); remnant-6 ordinary and good 0 % (35-70, 65 or more).

Why, from the traces (`person mission KIND LEVEL NR SEED LIMIT TRACE`):

- quorum-3: the rider and the two troopers of the words (120 s and 200 s) are too few against the escape: the ordinary person wins 100 %, above the band. The escape itself is the plan's (`missions/quorum-3.toml`).
- quorum-5: the freight lands at 380 s and leaves south at 470 s (90 s of loading); the glass must burn it in the sun in that time (the plan burns it at 420 s).
- mandate-5: Ortiz is shot at the first contact with the Quorum's guards; the scripted player moves Ortiz with a hopper that holds the guards.
- remnant-5: the ledger starts 3 tiles from its shaft and the goal radius is 2, so the mission is won at 2 s by any order. That is a place of
  the map, not a number, and the lane may not move it: reported, not changed.
- quorum-4, quorum-6, mandate-2, mandate-4, remnant-2 and remnant-3 are too easy for the ordinary person: the enemy's waves and houses are
  few against 6 to 16 fighters. Start sand does not move them (tried at 200). The waves are in the words ("two riders", "two troopers"), so
  the counts were not changed.
- remnant-6: the three ring places are not cleared; the time runs out in 16 of 16 games for the ordinary and the good person.

Not checked: the PC game's mission scripts (`pc/test/play.py`) and the mission endings on a window, which need the PC game (CI runs them);
the C64 films (`c64/film/test.py`); the old-save check across builds.

The mission table of this round is at the end of this file (## Missions, check-missions 2026-12-28); the older tables were removed.

## Round 7 (2026-12-28, lane check-sides): an independent check

A second lane checked the sides work (Round 6 and the made-up people for all 18 missions). Nothing here is a new owner decision; the open questions are listed at the end.

### Cheats
- Computer (`core/ai.c`): `army()`, `big_weapon()` and `aim_place()` read the enemy's whole building list, not only what the fog shows. This is at all three levels, normal included. The header comment said the opposite; it is fixed to say so. No behaviour change. Normal's games depend on it, so it stays until the owner decides.
- Made-up person (`core/test/person.c`): enemy buildings and units are seen only through the fog. In mission mode it also knows the exact tiles of the places named in the win lines, which the game does not draw. Not changed here. This makes the mission numbers a little kinder than a human player would get.
- The header of `core/test/person.py` said the person knows only its goal line and the fog; that is fixed. It now says what the person knows.

### Normal wars are unchanged
- Seeds 41-48, 6 pairs x 8 maps = 384 games, `game.c` at c4fd56e against HEAD: the output is identical (`cmp` gave IDENTICAL_384).

### Old saves
- `save.c` written by the base build and read by HEAD, and the other way round, for a free war (-1) and missions 17 and 0: "SAME L 0" in both directions.

### Made-up people, seeds 41-48 (3456 games) and seeds 1-8
| kind | level | seeds 41-48 | seeds 1-8 |
|---|---|---|---|
| beginner | easy | 89 ok | 81 ok |
| beginner | normal | 17 | 18 |
| beginner | hard | 5 | 5 |
| ordinary | easy | 98 ok | 98 ok |
| ordinary | normal | 42 OUT (want 45-65) | 45 ok |
| ordinary | hard | 22 ok | 21 ok |
| good | easy | 98 | 100 |
| good | normal | 51 OUT (want 65-100) | 47 OUT (want 65-100) |
| good | hard | 26 OUT (want 40-70) | 24 OUT (want 40-70) |

Seeds 1-8 match the Round 6 numbers. Seeds 41-48 show that the normal and hard targets for the good and ordinary person are not met on fresh seeds.

### Made-up people on the missions, seeds 17-32 (864 games)
Out of their goals (games won out of 16):
- quorum-2 ordinary 16 (want 70-95); quorum-4 ordinary 16 (want 50-85); quorum-6 ordinary 16 (want 35-70)
- quorum-3 ordinary 0 (want 70-95; lost to the clock); beginner and good 0 too (the person dies, and runs out of time)
- quorum-5 beginner and ordinary 0 (the freight leaves south; lost to "other")
- mandate-2 ordinary 16 (want 70-95); mandate-4 ordinary 16 (want 50-85)
- mandate-5 ordinary and good 0 (Ortiz dies)
- remnant-3 ordinary 16 (want 70-95): the garrison and the east group are all or nothing in person's tests
- remnant-6 ordinary 0 of 16 (want 35-70) and good 0 of 16 (want 65-100): the person does not clear the north ring place
- remnant-4 beginner 5 of 16 (lost to the core); no target given for beginner

Inside their goals: quorum-1 all; quorum-6 good; mandate-1 beginner; mandate-3 ordinary 81; mandate-6 ordinary 62 and good all; remnant-1 all; remnant-2 ordinary 94; remnant-4 ordinary 69 and good 81; remnant-5 ordinary 81.

### Words against the rules (all 18 missions, English and Danish)
The English and Danish numbers agree in every mission. These words did not match the rules and are fixed:
- quorum-1: "keeps four motes" at the start; the timetable gives none, so the start line now says three motes, which the play text makes.
- quorum-6: the count closes at 20:00 (win time 1200 s); the words said 16:00, which is the start hour. Also `scenes/quorum-6.scene`.
- remnant-5: the Lagune leaves at 20:00 (lose time 1200 s); the words said 18:00.
- remnant-4: the clock is 1152 s (19 minutes 12 seconds); the words say "19 minutes". The old clock was 1440 s (24 minutes), which lost 6 of 16 ordinary and was over the 20 minute limit.
- mandate-6: the win needs 280 s; the words did not say so and now do.
- remnant-3: the win needs the signet held 60 s; the words did not say so and now do.
- The docs in `docs/missions/` follow the same words.

Checked and right: quorum-1 dark sand 12 x 8 tiles (24 dark letters) and one helium per four sand; motes carry 6; quorum-3 watcher sees 9 tiles; quorum-5 glass 3 minutes, 160 damage on 3 x 3; quorum-5 freight loads 90 s (380 to 470); mandate-4 driver once a minute; remnant-1 and remnant-6 petrel 8 tiles; mandate-3 and mandate-5 riders 2 tiles; mandate-6 stone 160 on the bay (200 hp).
Not checked in detail: quorum-2 "borer takes it from 2 tiles off" and "come out in fours"; remnant-6 "for 15 minutes" (the rule is 896 s, about that).

### Cycle budget and C64
- Fight and walk cycles per tick (run.py): fight mean 61022 (limit 62000), walk mean 61436 (limit 62000). The limits date from 587afc8. `core/README.md` gives a 45 000 average target, which is stricter than the limit. This gap was there before Round 6.
- C64 game: 38946 bytes, memory to $c262 of $c340, 206 bytes free for the program. The Round 7 edits add 0 bytes to the game.

### Open
1. The computer's fog cheat (above) at all levels. Normal's games depend on it; the owner decides.
2. The made-up person reads the exact win-line tiles. Either the view should draw them or the person should lose that knowledge.
3. The remnant-4 clock hour (19 minutes now; the sea time in WORLD.md is 03:00) and the remnant-5 and remnant-6 story hours.
4. Made-up people miss their targets on fresh seeds for normal and hard levels (table above), and several missions in the list above.
5. The fight and walk cycle limits are 62000; the README target is 45 000.

## Round 8 (2026-12-28, lane opening): the first wave waits

Decided by the project's lead: normal may change now. The lead asked that the computer's first attack on a person come later than minute 2, and that the made-up people meet their targets. Only part of that is met (below).

### The change
- `core/ai.c`: `FIRSTT` is the time before which a level's first wave does not go, in 16 ticks (1.6 s): easy 225 (6 minutes), normal 60 (96 seconds), hard 0 (as before). The wait is checked after the big weapon, so the big weapon is not held back. The alarm at home still answers at any time. No new state is saved: the table is by level.
- The test build sets it as the last three numbers of `MN_TUNE` (`core/test/person.c`).
- Normal wars change: they are not the same games as in Round 7.

### Why 96 seconds and not 4 minutes
Four minutes (150) was the first try. Each gate below was checked on it:
- Computer games (`core/test/run.py`: each side wins a fifth or more against each other) fail: Quorum 43-4 Mandate, Quorum 19-25 Remnant, Mandate 6-39 Remnant. The Mandate is nearly wiped out by the Remnant.
- Normal at other ticks, the same games (`run.py` rule, 144 games): 60 Quorum 26-19 Mandate, Quorum 28-18 Remnant, Mandate 25-21 Remnant (passes); 100 passes; 110 and 120 pass (120: Mandate 14-33 Remnant); 130 fails (Mandate 12-34 Remnant, Quorum 41-6 Mandate); 150 fails.
- The C64 pace (`c64/game/test.py rich`, normal's worst ticks a second in the test's 100 s steps; the lead asked 8.5 or better): normal 0: 8.5, at most 35 units; 60: 8.9, 40 units (chosen); 90: 8.3, 32 units; 120: 6.8, 58 units. Bigger normal armies from a later wave cost pace on the C64.

So the largest tick that keeps both gates is 60. It is a small change; the owner may want a different fix (for example a Mandate number of its own) to reach 4 minutes. That is open.

### Made-up people (`core/test/person.py`, win share in percent)
Seeds 1-8, 3456 games each:

| kind | level | before | normal 150 (4 min) | normal 120 (3.2 min) | normal 60 (96 s) chosen | target |
|---|---|---|---|---|---|---|
| beginner | easy | 81 | 81 | 81 | 81 | 60-90 |
| beginner | normal | 18 | 18 | 18 | 17 | |
| beginner | hard | 5 | 5 | 5 | 5 | |
| ordinary | easy | 98 | 98 | 98 | 98 | 90-100 |
| ordinary | normal | 45 | 56 | 51 | 45 | 45-65 |
| ordinary | hard | 21 | 21 | 21 | 21 | 10-30 |
| good | easy | 100 | 100 | 100 | 100 | |
| good | normal | 47 | 60 | 57 | 48 | 65-100 |
| good | hard | 24 | 24 | 24 | 24 | 40-70 |

Seeds 49-56, 3456 games each, before and chosen:

| kind | level | before | chosen (normal 60) | target |
|---|---|---|---|---|
| beginner | easy | 88 | 88 | 60-90 |
| beginner | normal | 18 | 18 | |
| beginner | hard | 6 | 6 | |
| ordinary | easy | 98 | 99 | 90-100 |
| ordinary | normal | 38 | 39 | 45-65 |
| ordinary | hard | 20 | 20 | 10-30 |
| good | easy | 99 | 99 | |
| good | normal | 46 | 47 | 65-100 |
| good | hard | 22 | 22 | 40-70 |

Out of their targets after the change: ordinary against normal on seeds 49-56 (39; seeds 1-8 are in range at 45), good against normal (48 and 47), good against hard (24 and 22). The tick does not move good against hard at all (24 to 26 for every value tried), and it moves good against normal by 10 points only at the longer waits that fail the gates. The first-wave tick alone does not reach these targets.

### Checks
- `core/test/run.py`: the rules hold on the PC and the 6502; fight and walk cycles a tick under the limit (fight 61795, walk 61757; limit 62000); computer games Quorum 26-19 Mandate, Quorum 28-18 Remnant, Mandate 25-21 Remnant, 7 without a winner; levels: hard beats normal 81 of 100, normal beats easy 98 of 100.
- Stored checksums: the repo keeps none for game states on other platforms. The 6502, the web core, the Amiga and the mission tests compare with the PC build at run time, so nothing was changed by hand.
- The C64 game is 184 bytes free, the same as before this round.
- Web: `node --test web/test/*.test.mjs` passes (127); `node web/test.mjs` four games equal the PC.

### Attacks on buildings (core/test/attack.c)
- Before the fix in `fight.c` (f6258f6), 336 of 12261 attack orders never fired: a long unit (lance, petrel, thrower) standing beside a building could not hit it, so it walked into the corner and stayed. Now 0 of 12261. The balance numbers above are measured after that change.
- This is a rule as built: a long unit hits a building one tile away, but not a unit nearer than 2 tiles. It is written as built in `core/README.md`. Decided by the project's lead (Round 9).

## Open
1. The hopper (130 sand, 30 helium) loses to everything but long units; its flight is in the core now, but these fights were run without it, so it is not judged.
2. Mandate against Remnant swings with the seeds at the normal level (33 to 67 in one set of 96 games, 25 to 23 in another), Quorum against Mandate 26 to 74 at the hard one.
3. Outside its signal the Quorum loses mixed fights by about 50 %, inside it wins by about 40 %. That is the idea, but the swing may be too big.
4. The computer player has three levels but always builds in the same order.
5. In big battles (1500 sand and more, 25-40 units a side) the Mandate keeps about half its army against either enemy: its range pays more the
   thicker the crowd. Computer games are even all the same, for such armies are rare on a map of 32 x 32.
6. The duel lines ("beats", "beaten by") in `UNITS.md` were computed from the numbers of round 1.
7. The first wave against a person is 4 minutes on normal (Round 9, decided by the lead); the computer games have no wait, so they are as before Round 8.
8. Good people against normal (48 and 47 %) and against hard (24 and 22 %) miss their targets (65 and 40-70 %).

## Round 8 (2026-12-28, lane check-missions-mandate): the Mandate, checked from outside

A lane that did not write the Mandate checked its six missions: the PC head played (`pc/test/play.py` scripts, `pc/built/head`), the
made-up people ran on seeds 1-16, and the words were read against the rules. Nothing here is a new owner decision.

### Changed
- mandate-3: the watcher Øje stood alone at its place, and a made-up beginner won in about 36 s (100 %, median 0.6 minutes); the ordinary won 88 % at 0.5. Now three sparks and a stilt stand beside it at 0 s (`missions/mandate-3.toml`, the doc and the scene say so). Seeds 1-16: beginner 94 % (median 1.2 min), ordinary 75 % (1.9 min, target 70-95: in it), good 100 % (1.6 min). The play still wins at 496 s. The median target for M3 (6-20 min) is missed. Two stilts beside the watcher made the play lose at 498 s: not kept.
- mandate-2: the won line said "Eleven" for 11:04. It now says "Eleven minutes and four seconds" (English and Danish).
- Length lines: mandate-1 "about 12 minutes" is "about 6 minutes" (the played win is at 364 to 380 s); mandate-3 "about 12" is "about 8 minutes" (the played win is at 496 s).

### Not changed, and why
- mandate-5 (Ortiz): sending Ortiz straight to the exit wins in about 28 s (beginner, 100 %). Nothing of the timetable has come yet (the first stilts are at 180 s), so the mission has no game in it. The ordinary person dies at about 11 s: two Quorum sparks and the watcher stand at the Quorum place (22, 2), beside Ortiz's start (28, 4). Target 50-85 %: ordinary 0 %, good 0 %. Tried: the sparks at 60 s (the play then wins before the words are heard: the check fails); a rim across the gap at (16, 16), opened by `dust` at 330 s (the play loses at 359 s; the beginner and ordinary win 100 % at about 349 s; good 0 %). Both reverted. A gate that does not break the play needs a level design, not a number.
- mandate-2 ordinary 100 % (target 70-95) and mandate-4 ordinary 94 % (target 50-85): too easy; the waves are in the words, so the counts were not moved.
- mandate-6: ordinary 69 % (ok), good 100 % with median 5.1 minutes (the target asks for 6 or more): not moved.
- PC win scripts: `mission-mandate-2-win` and `mission-mandate-4-win` stop with "the war is over before the tile click"; `mission-mandate-5` has no PC win script (`play.py` does not know `until free`). Not fixed in this round.

### Made-up people, the Mandate, seeds 1-16 (after the change)
The mission table of this round is at the end of this file (## Missions, check-missions 2026-12-28); the older tables were removed.

Mission scripts played in the PC head (seeds: one each): mandate-1 won at about 6:15 (the win picture shows 5:46 left), mandate-6 won at 4:55 with its end scenes; the idle scripts of all six lose (the words of the loss and the box are shown).

### Open, for the lead
1. mandate-5 needs a design: the escort must meet the threats before the exit, and a person must have a chance.
2. mandate-2 and mandate-4 are too easy for the ordinary person; the M3 median target needs more than a guard.
3. The PC win scripts for mandate-2 and mandate-4 (timing), and `until free` / `stand` in `pc/test/play.py`.

## Round 9 (2026-12-28, lane people): the plans per mission, and the margin

The made-up person's plans are one file a mission now: `core/test/plans/<side>-<nr>.h`, eighteen files, included by
`core/test/person.c` and called by `run_plan()`. Quorum 3 and 5 keep their plans (moved, not changed: the mission games give the same
results, checked against the old `person.c` on seeds 1 to 3). The other sixteen files are empty plans (they return 0), so the goal and
the fog play them. Lanes can now change one mission's plan without touching the others.

### The margin: how many times the enemy's fighters a mission takes

`core/test/person.py --margin` plays the ordinary person (normal computer) in each of the 18 missions, 16 seeds (1 to 16), at each of
`F` = 0.8, 1.0, 1.15, 1.25, 1.4, 1.6, 1.8, 2.0, 2.2. `F` multiplies the fighters of every enemy unit line of the timetable (the lines
whose kind fights; collectors and houses stay); each line is rounded and kept between 1 and 8. An order takes 8 units at most, so a
group that would be bigger gives units back from its largest enemy line (`core/missions.py --force F` prints each one). The margin is
the greatest F at which the ordinary person wins 8 or more of the 16 games. `person.py --missions --force F --only NAME` plays one
mission at one F. The whole table takes about 20 seconds on the PC.

The column "F 1" is the table as it is today (the ordinary person's wins against the missions as they are). It agrees with the table of
the missions above (Round 8, lane check-missions-mandate): quorum-2 14 of 16 (88 %), mandate-3 12 (75 %), mandate-4 15 (94 %), mandate-6
11 (69 %), remnant-2 15, remnant-4 11, remnant-5 13.

Wins out of 16 games each, ordinary person, normal computer, seeds 1 to 16:

The mission table of this round is at the end of this file (## Missions, check-missions 2026-12-28); the older tables were removed.

Notes on the table:
- The wins do not always fall as F rises: remnant-3 wins 16 at F 1.6, 0 at 1.8, 13 at 2.0 and 0 at 2.2. Its margin is the greatest
  F with half or more, here 2.0. One F is not a fair judgement of this mission; the numbers around it are.
- Missions whose margin is "below 0.8" (mandate-5, remnant-6) lose to the ordinary person even with fewer enemy fighters. Mandate-5 is
  the known case in Round 8 (Ortiz dies at the first contact); remnant-6 does not clear the north ring place (Round 8).
- Trimming: remnant-4 gives up units from F 1.15 on; mandate-4 from 1.8; mandate-3 from 2.0. Above those numbers the mission does not
  get the fighters F asks for, so a margin there is the orders' limit, not the enemy's strength.
- Missions with a margin of 2.2 or more (quorum-1, quorum-2, quorum-5, mandate-1, mandate-2, remnant-1) are not limited by the enemy's
  fighters at these numbers: the ordinary person wins them with the enemy at 2.2 times its fighters.

Not changed in this round: the made-up person's numbers, the computer's levels, the missions' timetables and the goals of the plain
wars. Those are part 2 of the lane's task, landed after this part.

## Round 9 part 2 (2026-12-28, lane people): the first wave against a person, and a person per game

Decided by the project's lead: the first wave holds only against a person; a person is a slot no computer plays. The
lead's numbers for the person (ranges for looks, fighters, chances) are in `core/test/person.c` (`persona()`).

### What changed
- `core/ai.c`: the first wave against a person waits FIRSTT: easy 6 minutes (225 units of 1.6 s, as before), normal 4 minutes
  (150, was 60), hard 2 minutes (75, was 0). A computer with a person as its opponent waits; a computer against a computer does not
  (the demo `c64/game/test.py rich`, `core/test/run.py`), so those games are as before the wait was made. The alarm at home answers at
  any time (as before). Normal's computer also goes at 12 fighters (all of its fighters) from 3 minutes on (EARLY_F, EARLY_T). No state
  is added: `g_ai`, which says which slot a computer plays, is saved already, so saved wars need no change and the web, PC, DOS, C64
  and Amiga setups need no change. Old saves in progress follow the new numbers from their tick on.
- `core/test/person.c`: each game draws its person from its seed (`persona()`): ticks between looks 6 to 14 s (beginner), 3 to 8 s
  (ordinary), 1.5 to 4 s (good); fighters it gathers 70 to 130 % of the group; a chance to forget to build a house at a look (good 0-2 %,
  ordinary 0-5 %, beginner 0-10 %); a chance to overlook a hurt fighter at a look (ordinary 0-10 %, good 0-5 %; the person pulls a fighter
  under half its hp home, which it did not do before); a chance to choose the second best place for a hive or refinery (ordinary 0-10 %,
  good 0-5 %). These chances are the test's own choice: the lead gave the ranges of looks and fighters, not of the chances.
- `core/test/person.c`, the good and the ordinary play (found in lost games, see below): the house that makes the collectors is built
  first (the Mandate's hauler is made at its bay), and while the collectors are fewer than wanted the sand for the next collector is kept
  back from fighters and houses (`collector_reserve()`). Without them the Mandate's economy stayed at one collector on map 2.

### Made-up people, seeds 1-4 (1728 games, `core/test/person.py --seeds 4`), win share in percent
| kind | level | before (Round 8 numbers, seeds 1-8) | fixed old person, new first wave (seeds 1-4) | persona, economy (this round, seeds 1-4) | target |
|---|---|---|---|---|---|
| beginner | easy | 81 | 85 | 81 | 60-90 |
| beginner | normal | 18 | 17 | 16 | |
| beginner | hard | 5 | 5 | 3 | |
| ordinary | easy | 98 | 99 | 96 | 90-100 |
| ordinary | normal | 45 | 62 | 43 (missed) | 45-65 |
| ordinary | hard | 21 | 30 | 8 (missed) | 10-30 |
| good | easy | 100 | 100 | 98 | |
| good | normal | 47 | 59 (missed) | 53 (missed) | 65-100 |
| good | hard | 24 | 27 (missed) | 14 (missed) | 40-70 |

The table moved down for every person with a per-game person: the lead's ranges make the ordinary and the good slower than the fixed
person of Round 8 (its looks were 6 s, 2.5 s and 1 s; the ranges average about 10 s, 5.5 s and 2.75 s). "Averages stay as now" could
not hold with these ranges; the table is reported as it moved. Missed: ordinary against normal (2 points short of 45), ordinary against hard
(8, short of 10), good against normal (12 short of 65), good against hard (26 short of 40). The first wave alone (the fixed person,
column 2) meets the ordinary's goals against normal and hard, but not the good's.

Easy's goals are met: beginner 81 % (target 60-90), ordinary 96 % (90 or more); good against easy is not judged.

### Good person, lost games (what it dies of)
Ten lost games of good against normal and of good against hard were traced (`core/built/person.exe KIND LEVEL MAP SIDE_P SIDE_C SEED LIMIT 300`):
- Before the collector change, the Mandate's good person (map 2) kept 1 collector and 0 helium all game: the hauler (150 sand) was
  never affordable, the bay was never built, and the sand went to fighters and houses. That is now mended (above).
- Good against hard, Quorum on map 4: the good person had 6 collectors and 0 to 4 fighters at 5 to 30 minutes; the hard computer's
  first wave (at 2 minutes) took its collectors and houses, and the fighters it made were too few to hold them. The sand was 5 to 40 all game.
  Not mended: the trade between fighters and collectors is the open question for the lead.
- The collector count of the good (4 per gathering house) is high for the sand it has; the fighters wait on it.

### Missions, after this round (`core/test/person.py --margin`, F 1 is the mission as it is)
The per-game person also plays the missions, so the mission table moved as well. Ordinary person, 16 seeds, wins out of 16:

The mission table of this round is at the end of this file (## Missions, check-missions 2026-12-28); the older tables were removed.

Against the Round 8 table (`--missions`, same seeds) the ordinary person lost most: quorum-4 16 to 6, remnant-4 11 to 4, remnant-2 15 to 9,
mandate-5 0 to 6 (now above 0 but still under the 50-85 target), quorum-2 14 to 16 and remnant-5 13 to 16 rose. The mission targets
(`MTARGET` in person.py) are missed in several missions now; they are reported, not moved.

### Checks (after this round)
- `core/test/run.py`: rules 46 hold on the PC and the 6502; fight 61818 and walk 61635 cycles a tick (limit 62000); game 18718 (limit 20000);
  missions 18, checksums same; computer games 144, without a winner 4, minutes 3.2 to 31.0, each side wins a fifth or more against each
  other; levels: hard beats normal 79 of 100 (at least 60), normal beats easy 98 of 100 (at least 75); attack orders 12261 of 12261 hit;
  goal 10 ok; saved games 42 cases, 0 wrong; 6502 8 cases, 0 wrong.
- C64: `python c64/game/build.py`: 504 bytes free for the program (at least 150). `python c64/game/test.py`: all well.
  The rich pace (`python c64/game/test.py rich`, two computers, no wait): normal 8.7 ticks a second at worst, at most 35 units (target 8.5 or better).
  Easy 9.9, hard 9.9 (reported). `save_test.py`, `store_test.py`, `flash_test.py`: all well, OK, OK.
- Web: `python web/build.py`, `python web/scenes-build.py`, `node --test web/test/*.test.mjs` pass; `node web/test.mjs` passes.

### Open, for the lead
1. The lead's look ranges make the good person miss 3 of its goals and the ordinary 2 (above). The choice is the lead's: the ranges, the
   chances, or the computer's numbers (not moved here, the rules are not mine to move).
2. The good against hard: the hard's first wave at 2 minutes takes the good's collectors. A good person would keep more fighters back.
3. The chance numbers of `persona()` are the test's choice (above); the lead may give them.
4. `core/README.md` still says the normal's first wave waits 96 seconds; it is not in this lane's files, so it is not changed here.

## Missions (check-missions, 2026-12-28)

The made-up people (`core/test/person.py`) play the 18 missions on seeds 65 to 80 (16 games each, 864 games per table), after the last mission change of this round. The goals are the task's: the margin is the greatest F at which the ordinary person wins half or more (`--margin`); at F 1.0 the ordinary person wins 60 % or more, the good 75 % or more, and the beginner 75 % or more in mission 1; the median war lasts 5 to 20 minutes (mission 1 from 4). The margin bands: m1 2.0 or more; m2 1.6 to 2.2; m3 1.4 to 1.9; m4 1.25 to 1.7; m5 1.15 to 1.5; m6 1.05 to 1.35. The table of the earlier rounds used per-row bands (70-95 %, 50-85 %, 35-70 %); the `OUT` marks in the table below are those old bands and are not the goals.

`python core/test/person.py --missions --first 65 --seeds 16`:

| mission | made-up person | wins | games | wins % | war minutes (median) | lost: core, time, died, other |
|---|---|---|---|---|---|---|
| quorum-1 | beginner | 15 | 16 | 94 ok | 10.6 | 0, 1, 0, 0 |
| quorum-1 | ordinary | 16 | 16 | 100 | 8.7 | 0, 0, 0, 0 |
| quorum-1 | good | 16 | 16 | 100 | 9.0 | 0, 0, 0, 0 |
| quorum-2 | beginner | 16 | 16 | 100 | 16.0 | 0, 0, 0, 0 |
| quorum-2 | ordinary | 16 | 16 | 100 OUT (want 70-95) | 16.0 | 0, 0, 0, 0 |
| quorum-2 | good | 16 | 16 | 100 | 16.0 | 0, 0, 0, 0 |
| quorum-3 | beginner | 14 | 16 | 88 | 7.1 | 0, 2, 0, 0 |
| quorum-3 | ordinary | 14 | 16 | 88 ok | 7.0 | 0, 2, 0, 0 |
| quorum-3 | good | 12 | 16 | 75 | 7.0 | 0, 4, 0, 0 |
| quorum-4 | beginner | 9 | 16 | 56 | 16.0 | 7, 0, 0, 0 |
| quorum-4 | ordinary | 14 | 16 | 88 OUT (want 50-85) | 16.0 | 2, 0, 0, 0 |
| quorum-4 | good | 16 | 16 | 100 | 16.0 | 0, 0, 0, 0 |
| quorum-5 | beginner | 8 | 16 | 50 | 7.9 | 0, 0, 0, 8 |
| quorum-5 | ordinary | 15 | 16 | 94 OUT (want 50-85) | 6.7 | 0, 0, 0, 1 |
| quorum-5 | good | 15 | 16 | 94 | 6.6 | 0, 0, 0, 1 |
| quorum-6 | beginner | 5 | 16 | 31 | 17.3 | 11, 0, 0, 0 |
| quorum-6 | ordinary | 16 | 16 | 100 OUT (want 35-70) | 20.0 | 0, 0, 0, 0 |
| quorum-6 | good | 16 | 16 | 100 ok | 20.0 | 0, 0, 0, 0 |
| mandate-1 | beginner | 16 | 16 | 100 ok | 4.6 | 0, 0, 0, 0 |
| mandate-1 | ordinary | 16 | 16 | 100 | 6.3 | 0, 0, 0, 0 |
| mandate-1 | good | 16 | 16 | 100 | 6.1 | 0, 0, 0, 0 |
| mandate-2 | beginner | 5 | 16 | 31 | 3.0 | 11, 0, 0, 0 |
| mandate-2 | ordinary | 16 | 16 | 100 OUT (want 70-95) | 11.1 | 0, 0, 0, 0 |
| mandate-2 | good | 16 | 16 | 100 | 11.1 | 0, 0, 0, 0 |
| mandate-3 | beginner | 16 | 16 | 100 | 4.6 | 0, 0, 0, 0 |
| mandate-3 | ordinary | 16 | 16 | 100 OUT (want 70-95) | 5.0 | 0, 0, 0, 0 |
| mandate-3 | good | 16 | 16 | 100 | 6.2 | 0, 0, 0, 0 |
| mandate-4 | beginner | 14 | 16 | 88 | 8.3 | 2, 0, 0, 0 |
| mandate-4 | ordinary | 15 | 16 | 94 OUT (want 50-85) | 8.3 | 1, 0, 0, 0 |
| mandate-4 | good | 16 | 16 | 100 | 8.3 | 0, 0, 0, 0 |
| mandate-5 | beginner | 16 | 16 | 100 | 7.0 | 0, 0, 0, 0 |
| mandate-5 | ordinary | 16 | 16 | 100 OUT (want 50-85) | 7.0 | 0, 0, 0, 0 |
| mandate-5 | good | 16 | 16 | 100 | 7.0 | 0, 0, 0, 0 |
| mandate-6 | beginner | 16 | 16 | 100 | 4.9 | 0, 0, 0, 0 |
| mandate-6 | ordinary | 13 | 16 | 81 OUT (want 35-70) | 8.3 | 0, 0, 3, 0 |
| mandate-6 | good | 16 | 16 | 100 ok | 4.9 | 0, 0, 0, 0 |
| remnant-1 | beginner | 15 | 16 | 94 ok | 10.0 | 1, 0, 0, 0 |
| remnant-1 | ordinary | 15 | 16 | 94 | 10.0 | 1, 0, 0, 0 |
| remnant-1 | good | 16 | 16 | 100 | 10.0 | 0, 0, 0, 0 |
| remnant-2 | beginner | 15 | 16 | 94 | 3.9 | 0, 1, 0, 0 |
| remnant-2 | ordinary | 11 | 16 | 69 OUT (want 70-95) | 8.1 | 5, 0, 0, 0 |
| remnant-2 | good | 11 | 16 | 69 | 10.2 | 5, 0, 0, 0 |
| remnant-3 | beginner | 2 | 16 | 12 | 5.4 | 0, 1, 13, 0 |
| remnant-3 | ordinary | 12 | 16 | 75 ok | 6.2 | 0, 0, 4, 0 |
| remnant-3 | good | 8 | 16 | 50 | 6.2 | 0, 2, 6, 0 |
| remnant-4 | beginner | 13 | 16 | 81 | 19.2 | 3, 0, 0, 0 |
| remnant-4 | ordinary | 13 | 16 | 81 ok | 19.2 | 3, 0, 0, 0 |
| remnant-4 | good | 15 | 16 | 94 | 19.2 | 1, 0, 0, 0 |
| remnant-5 | beginner | 16 | 16 | 100 | 6.7 | 0, 0, 0, 0 |
| remnant-5 | ordinary | 11 | 16 | 69 ok | 6.6 | 0, 0, 5, 0 |
| remnant-5 | good | 16 | 16 | 100 | 6.6 | 0, 0, 0, 0 |
| remnant-6 | beginner | 2 | 16 | 12 | 13.1 | 12, 2, 0, 0 |
| remnant-6 | ordinary | 13 | 16 | 81 OUT (want 35-70) | 13.2 | 1, 2, 0, 0 |
| remnant-6 | good | 16 | 16 | 100 ok | 13.0 | 0, 0, 0, 0 |

`python core/test/person.py --margin --first 65 --seeds 16` (wins out of 16 for each F; the margin is the greatest F with 8 or more):

Margins on seeds 65 to 80 (`--first 65 --seeds 16`, the first table of this round; the margin is the greatest F with 8 or more of 16): quorum-1 2.2 or more; quorum-2 2.2 or more; quorum-3 1.4; quorum-4 1.15; quorum-5 2.2 or more; quorum-6 1.15; mandate-1 2.2 or more; mandate-2 1.6; mandate-3 2.2 or more; mandate-4 1.15; mandate-5 1.15; mandate-6 1.15; remnant-1 2.2 or more; remnant-2 1.4; remnant-3 1.15; remnant-4 2.2 or more; remnant-5 1; remnant-6 1.6.

Goals met and missed (seeds 65-80):
- Margin met: quorum-1 (2.2 or more; the test stops at 2.2), quorum-2 (2.2 or more, at the top of its 1.6-2.2 band), quorum-3 (1.4), quorum-6 (1.15), mandate-1 (2.2 or more), mandate-2 (1.6), mandate-5 (1.15), mandate-6 (1.15), remnant-1 (2.2 or more).
- Margin missed: quorum-4 (1.15, band 1.25-1.7); quorum-5 (2.2 or more, band 1.15-1.5); mandate-3 (2.2 or more, band 1.4-1.9); mandate-4 (1.15, band 1.25-1.7); remnant-2 (1.4, band 1.6-2.2); remnant-3 (1.15, band 1.4-1.9); remnant-4 (2.2 or more, band 1.25-1.7); remnant-5 (1.0, band 1.15-1.5); remnant-6 (1.6, band 1.05-1.35). Not tuned in this round: a number change is a balance decision for the owner.
- F 1.0, ordinary 60 % or more: met in all 18 (lowest remnant-2 and remnant-5, 69 %).
- F 1.0, good 75 % or more: missed by remnant-3 (50 %) and remnant-2 (69 %).
- F 1.0, beginner 75 % or more in mission 1: met (quorum-1 94 %, mandate-1 100 %, remnant-1 94 %).
- Median war length 5 to 20 minutes: met in all; the shortest is mandate-3 ordinary (5.0 minutes), the longest quorum-6 ordinary (20.0). Mission 1 from 4 minutes: met (mandate-1 beginner 4.6).
- Not played to the end on the PC: remnant-6 (the scripted win loses to the Mandate attack at about 6 to 7 minutes; the core test wins it).

What the player lives through (one sentence each, from the goal and task lines):
- quorum-1: you raise a hive on the dust by the field, the motes bank 200 helium before the clock is at 0.
- quorum-2: you build a foundry on the dust, destroy every Mandate building and hold the core until the clock is at 0.
- quorum-3: you go round the rim's end to the east, bring Øje and two more out through the exit, and hold it while the clock runs down.
- quorum-4: you keep masts 1 and 2 standing, power them with petals by the masts, and hold until the clock is at 0.
- quorum-5: you burn the freight Lagune in the sun before it leaves south, before the clock is at 0.
- quorum-6: you keep the army by Core A through the vote, since Core A holds the signal, until the clock is at 0.
- mandate-1: you build the refinery on the dark sand, haulers bring helium home, and you destroy Core B before the clock is at 0.
- mandate-2: you build a barracks and gatekeepers, keep the refinery and the landing up, and hold until the clock is at 0.
- mandate-3: you build eight fighters first, then kill Øje when it comes up on the rim after four minutes, before the clock is at 0.
- mandate-4: you build panels in the shadow, where they give nothing, and hold the landing and the ridge road until the clock is at 0.
- mandate-5: you clear the Quorum south of the ring, then take Ortiz from the crater to the exit before the clock is at 0.
- mandate-6: you bring bulwarks up to the gallery and stand twelve seconds on the switch, before the clock is at 0.
- remnant-1: you send the riders to the gate first and hold it and the minehead until the clock is at 0.
- remnant-2: you build a yard for the oxen, which break gatekeepers, then raze every Mandate house before the clock is at 0.
- remnant-3: you dig with the mole and riders to Hide, wait for the friends in the south-west, and clear the pad for 60 seconds with no base.
- remnant-4: you keep at least two field shafts standing until the clock is at 0, while the rim by the field opens.
- remnant-5: you clear the bulwark north of the rim, wait for the gap to open, and put the ledger into the shaft before the clock is at 0.
- remnant-6: you build an army, and when the ship is over the ring you keep its three places clear for a minute before the clock is at 0.

History: the mission tables of Rounds 6, 8 and 9 (seeds 1-16, the Mandate on 1-16, the margin on 1-16) were removed from this file; their numbers are in the git history of this file.
The per-row bands of those tables are replaced by the goals above; the mission rules and words of this round are in `missions/*.toml` and `docs/missions/*.md`.

## Missions, lane wins (2026-12-28): the margins moved, all 18 win in the PC program

The lane's goals are the ones of "Missions (check-missions, 2026-12-28)" above: the margin bands m1 2.0 or more; m2 1.6 to 2.2; m3 1.4 to 1.9; m4 1.25 to 1.7; m5 1.15 to 1.5; m6 1.05 to 1.35 (the margin is one of the forces of `person.py --margin`, so a band can only hold 1.4, 1.6, 1.8 and so on); the ordinary person 60 % or more at F 1.0, the good 75 % or more. Seeds 65 to 80, 16 games each.

### What moved (numbers and unit kinds only; the story and the acts are the same)
- quorum-4: the trooper at 150 s, 2 to 1 (the road). Its words say one trooper.
- mandate-4: the spark at 150 s, the lance at 260 s and the stilt at 340 s: 2 to 1 each (the spark at 340 s stays at 3). Its words say one spark, one lance and one stilt.
- remnant-3: the troopers at the pad at 0 s, 3 to 2; the landing waves at 300 s and 390 s, 3 to 2 each. Its story page says two.
- remnant-4: the stilt at the pad at 0 s, 2 to 3.
- remnant-5: the north guard is a trooper, not a bulwark (one unit, the same place and time). Its words say trooper.

### Margins, before and after (`core/test/person.py --margin --first 65 --seeds 16`)
| mission | before | after | band | status |
|---|---|---|---|---|
| quorum-4 | 1.15 | 1.4 | 1.25-1.7 | met |
| quorum-5 | 2.2 or more | 2.2 or more | 1.15-1.5 | missed (not changed) |
| mandate-3 | 2.2 or more | 2.2 or more | 1.4-1.9 | missed (not changed) |
| mandate-4 | 1.15 | 1.6 | 1.25-1.7 | met |
| remnant-2 | 1.4 | 1.4 | 1.6-2.2 | missed (not changed, see below) |
| remnant-3 | 1.15 | 1.4 | 1.4-1.9 | met |
| remnant-4 | 2.2 or more | 1.4 | 1.25-1.7 | met |
| remnant-5 | 1 | 1.25 | 1.15-1.5 | met |
| remnant-6 | 1.6 | 1.6 | 1.05-1.35 | missed (not changed) |

The other nine missions keep their margins (quorum-1, quorum-2, quorum-3, quorum-6, mandate-1, mandate-2, mandate-5, mandate-6, remnant-1): see the table of the margins below.

The good person at F 1.0 (`--missions`, same seeds): remnant-3 50 % to 88 %, met; remnant-2 stays 69 %, missed. The ordinary at F 1.0 is 60 % or more in all 18 (lowest remnant-2, 69 %).

Margin table after the change (wins out of 16 for each F; the margin is the greatest F with 8 or more):

Margins on seeds 65 to 96 after the wins lane's changes (`--first 65 --seeds 16`; 8 or more of 16): quorum-1 2.2 or more; quorum-2 2.2 or more; quorum-3 1.4; quorum-4 1.4; quorum-5 2.2 or more; quorum-6 1.15; mandate-1 2.2 or more; mandate-2 1.6; mandate-3 2.2 or more; mandate-4 1.6; mandate-5 1.15; mandate-6 1.15; remnant-1 2.2 or more; remnant-2 1.4; remnant-3 1.4; remnant-4 1.4; remnant-5 1.25; remnant-6 1.6.

### Still missed, and why
- quorum-5 (2.2 or more, band 1.15-1.5) and mandate-3 (2.2 or more, band 1.4-1.9): the ordinary person wins at every F. Not moved in this lane: the time is over.
- remnant-6 (1.6, band 1.05-1.35): not moved in this lane.
- remnant-2 (1.4, band 1.6-2.2; good 69 %, goal 75): one trooper less at the barracks at 150 s and one less behind the minehead at 600 s gives the margin 1.6 and the good 88 % on the core's numbers, but the headless program then loses `mission-remnant-2-win` at 960 s (the core's player wins at 970 s). The cause is not found. The mission is left as it was.

### Scripts and checks
- All 18 win scripts win in the headless program (`pc/test/play.py run` ran each one: `mission-NAME-win`, exit 0), the 36 idle ones run to the end with their defeat (`lost`).
- `core/test/rush.py`: 18 ok (no win before its minute).
- `core/test/run.py`: rules 46 hold on the PC and the 6502; fight and walk checksums same, mean 61818 and 61635 cycles a tick (limit 62000); game 18718 (limit 20000); missions 18, checksums same; levels: hard beats normal 79 of 100 (at least 60), normal beats easy 98 of 100 (at least 75); attack orders 12261 of 12261 hit; goal 10 ok; saved games ok.
- The defeat pictures: after the box the scripts now take "To missions" (not "Try again"), and the picture after it is the defeat scene. The box and the words are shot before it.

## Missions, check on seeds 81-96 (2026-12-28, lane check-wins)

The wins lane measured the margins on seeds 65 to 80. Its numbers were checked again on seeds 81 to 96, which the lane did not use
(`core/test/person.py --margin --seeds 16 --first 81`, ordinary person, normal computer, 16 games at each F). The bands are the ones above; the margin is the greatest F with 8 or more of the 16 wins. No mission or limit was changed by this check.

Margins on seeds 81 to 96 (`--seeds 16 --first 81`; 8 or more of 16), with the bands and status of their time: quorum-1 2.2 or more; quorum-2 2.2 or more; quorum-3 1.4; quorum-4 1.4; quorum-5 2.2 or more; quorum-6 1.25; mandate-1 2.2 or more; mandate-2 1.6; mandate-3 2.2 or more; mandate-4 1.6; mandate-5 1.15; mandate-6 1.15; remnant-1 2.2 or more; remnant-2 1.6; remnant-3 1.15 (7 wins at 1.25); remnant-4 1.4; remnant-5 1.25; remnant-6 1.4.

Each of the 18 missions wins for the ordinary person at F 1.0 in 11 or more of 16 games (11 of 16 is about 69 %, the lowest is mandate-6).

What this means for the table of seeds 65 to 80 above: remnant-3 is met there only. On seeds 81 to 96 it falls to 1.15, so its
margin depends on the seeds. remnant-6 moved from 1.6 (seeds 65 to 80) to 1.4 here, still above its band. remnant-2 is 1.6 here, inside its band.

## Round 8 (2026-12-28, lane level): the normal computer against an ordinary person, measured; nothing landed

The free war: an ordinary person (`core/test/person.c`, kind 1) against the normal computer, eight maps, all six pairs of sides (the
person's side first). The goal is 45 to 65 % for the mean of the pairs. Tried: 50 to 58 % with no pair under 30 % or over 80 %.

**Present state** (`core/ai.c` at a1d9af7; wins in percent; the holdout is 64 seeds, not used to choose anything):

| pair (person-computer) | seeds 1-16 (128 games a pair) | seeds 101-164 (512 games a pair) |
|---|---|---|
| Quorum-Mandate | 68 | 57 |
| Quorum-Remnant | 26 | 28 |
| Mandate-Quorum | 36 | 31 |
| Mandate-Remnant | 45 | 43 |
| Remnant-Quorum | 35 | 24 |
| Remnant-Mandate | 70 | 57 |
| mean of the pairs | 46.7 | 40.0 |
| games with no winner after 33 minutes | 47 of 768 | 191 of 3072 |

The mean is low because of the two pairs with the Remnant against the Quorum (26 and 35 on seeds 1-16; 28 and 24 on the holdout).

**Four single steps** (one number each, the same seeds 1-16, 768 games each):

| step | number | was | now | mean % | lowest pair | highest pair | no winner |
|---|---|---|---|---|---|---|---|
| A | first wave of normal (`FIRSTT`, times 16 ticks) | 150 | 180 | 46.9 | 24 | 77 | 60 |
| B | size of normal's first wave (`FIRSTW`) | 5 | 4 | 44.4 | 25 | 63 | 44 |
| C | normal's sand a load brings home (`PAY`, all three sides) | 8 eighths | 7 | 44.3 | 9 | 77 | 51 |
| D | looks before a wave gets smaller, easy and normal (the 20 in `army()`) | 20 | 10 | 44.3 | 22 | 64 | 32 |

No step reaches 50 %, so none is kept: `core/ai.c` is unchanged.

**Notes**
- The table has no pause between waves. Step D is the nearest number, and it is a literal in `army()`, not in the table.
- Step C changes the person's income too. In a normal war the person is slot 0, and no code calls `nox_level` for it (`pc/game.c`,
  `c64/game/main.c`, `core/test/person.c`), so it pays with the normal row (`ai_reset` sets every slot to normal). A computer-only income
  would need a code change; none was made.
- Weaker normal computers did not raise the person's wins: steps B, C and D are lower. The cause is not found. Games with no winner rose in A (60)
  and fell in D (32).
- The pair floors (no pair under 30 %) fail in the present code: Quorum-Remnant and Remnant-Quorum.

**Missions, before** (`python core/test/person.py --missions --seeds 16`, 864 games; seeds 1 to 16). Nothing landed, so no mission moved
between before and after. Missed goals: quorum-2 ordinary 100 % (goal 70-95), quorum-3 ordinary 100 % (70-95), mandate-3 ordinary 100 %
(70-95), quorum-5 ordinary 88 % (50-85), quorum-6 ordinary 94 % (35-70), mandate-4 ordinary 94 % (50-85), mandate-5 ordinary 100 % (50-85),
remnant-4 ordinary 94 % (50-85), remnant-5 ordinary 100 % (50-85), remnant-6 ordinary 81 % (35-70). Good against remnant-6 is at 100 % (goal
65 or more: met). The table prints `missions: some out of their goals`.

**Margins, before** (`python core/test/person.py --margin --seeds 16`, the greatest enemy-fighter factor at which the ordinary person
wins half or more): quorum-1 2.2 or more, quorum-2 2.2 or more, quorum-3 1.4, quorum-4 1.4, quorum-5 2.2 or more, quorum-6 1.25, mandate-1
2.2 or more, mandate-2 1.6, mandate-3 2.2 or more, mandate-4 1.4, mandate-5 1.15, mandate-6 1.15, remnant-1 2.2 or more, remnant-2 1.6,
remnant-3 1.15, remnant-4 1.6, remnant-5 1.25, remnant-6 1.4.

## Missions, lane missions (2026-12-28): quorum-5, raids on the glass

The Quorum's invoice (Q5) had a margin of 2.2 or more: nothing attacked the glass before the freight landed, so the ordinary person
won at every F. Its band is 1.15 to 1.5.

### Changed (`missions/quorum-5.toml`, `docs/missions/quorum.md`, `core/test/plans/quorum-5.h`)
- Two raids on the glass from `west`: three troopers at 170 s, then four troopers, two bulwarks and a petrel at 290 s, each with
  `attack @glass`. Words: the 180 s line now says three troopers come from the west; a new line at 270 s warns of the second raid (en
  and da, 36 signs a line). The start, the shadow, the landing and the escort words are as they were.
- The play can hold the glass: a foundry at 13,1 (a Quorum house stands only on dust that the core's signal reaches; sand and dark sand take none), a second petals
  at 4,1 (the glass stops charging while the slot lacks power, which the foundry alone caused), then six sparks and four stilts, and
  the army at `guard` (14, 10) again at 250 s.
- The person (`plan_quorum_5`): makes a new watcher when the raids kill it, sends it back to its post at (12, 22) whenever it is away
  (the person pulls a hurt watcher home, and then it could not see the freight), and sends the idle fighters to the glass when an
  enemy is within 6 tiles of it.

Margin of quorum-5 on seeds 65-96 (32 games): 1.4 (band 1.15-1.5: met); the full table is in the final margins below.

Before this change: 2.2 or more. Other numbers: `--missions --seeds 16 --first 65`: ordinary 15 of 16 (94 %, target 50-85: out, too easy at
F 1), good 14 of 16 (88 %, at least 75: met), beginner 6 of 16 (38 %, not judged). Play script: won 4 of 5 seeds (seed 3 lost at 472 s,
the freight reached the south edge).

### Checks (quorum-5)
- `python core/missions.py test quorum-5`: ok, played won 424 s, won 424 s, lost 472 s, won 424 s, won 424 s; idle lost 472 s, lost 472 s.
- `python core/missions.py test` (all 18): all ok.
- `python core/test/rush.py quorum-5`: ok, no win before 240 s (first win 386 s).
- `python core/test/run.py`: all ok (rules 46 hold on PC and 6502; missions 18, checksums same, words ok; attack orders 12261 of 12261 hit).
- `python pc/test/play.py run` (headless, all 103 scripts): 103 of 103 ran to the end; `mission-quorum-5-win` ends in the victory box at 7:05.
- `python c64/game/build.py`: links. The free bytes for the program are 52, the same as before this change (the origin main is 52).
  `python c64/game/test.py rules mission`: all well.
## Round 9 (2026-12-28): the computer's income is its own; normal and hard in their goals

Round 8 found no single number that made normal fair. The cause: `PAY` and `DIG` were read for the person's side too, so less income for normal
was less income for both. Now a side that no computer plays always has the full load and the full digging pace, and the numbers are the computer's alone:

| | easy | normal | hard |
|---|---|---|---|
| Quorum, Mandate, Remnant: eighths of a load (`PAY`) | 3, 3, 3 | 7, 8, 8 (was 8, 8, 8) | 7, 8, 8 (was 10, 10, 8) |
| ticks between two grains of a Remnant digger (`DIG`) | 21 | 11 (was 8) | 11 (was 8) |

Hard has no more income than normal: it is hard because it comes at 2 minutes, goes straight for the main building and does not wait.
`PAY` does nothing for the Remnant, whose diggers bring no loads.

Wins of a person in percent, the mean of the six pairs (8 maps; a pair in brackets is the lowest one):

| person, computer | goal | before, seeds 1-8 | now, seeds 1-8 | now, seeds 101-108 | now, seeds 33-36 |
|---|---|---|---|---|---|
| ordinary, normal | 45-65 | 42 (25) | 58 (42) | 61 (50) | 58 (34) |
| ordinary, hard | 10-30 | 9 (2) | 30 (9) | 29 (8) | 29 (6) |
| good, hard | 40-70 | 14 (3) | 38 (17) | 44 (16) | 40 (6) |
| good, normal | 65 or more | - | - | - | 64 (47) |

At the edge or just outside on some seeds: good against hard (38 on seeds 1-8) and good against normal (64 on seeds 33-36, 74 on seeds 1-3).
Mandate against Remnant and Remnant against Mandate stay under 25 % on hard. `core/test/run.py`: hard beats normal in 67 of 100 (at least 60),
normal beats easy in 97 of 100 (at least 75). The margins of the 18 missions (seeds 97-112) are in the same bands as before the change.


## Missions, lane missions (2026-12-28): mandate-3, the guard at mid

The Eye on the rim (M3) had a margin of 2.2 or more: its eight-spark army reached the rim in one order and the ordinary person won at
every F. Its band is 1.4 to 1.9.

### Changed (`missions/mandate-3.toml`, `docs/missions/mandate.md`)
- At 240 s the watcher Øje comes up on the rim with its own move order (it stays on the rim); the guard of eight sparks, six stilts and a
  lance comes up beside it and walks to the middle of the field, (12, 13), between the base and the rim. The place `mid` is new.
- The waves: one spark at 330 s, three at 420 s, then one more each time up to eight (was one, then one more each time).
- Words: the eye line says eight sparks, six stilts and a lance (en and da); the wave line says one spark, then two more (en and da).
- The guard is 15 units, two orders of at most eight. A group of nine would not fit in one order (the first attempt broke the C64 build by 2 bytes).

Margin of mandate-3 on seeds 65-96 (32 games): 1.6 (band 1.4-1.9: met); wins at F 1.6 are 18 of 32, at F 1.8 13 of 32.

Before this change: 2.2 or more. Other numbers, `--missions --seeds 16 --first 65` at F 1: this version ordinary 15 of 16 (94 %, target 70-95: met), good 15 of 16 (94 %, at least 75: met), beginner 16 of 16 (100 %, not judged). Two earlier versions, for the record: nine sparks, six stilts and a lance with the watcher walking to the middle with them gave a margin of 1.4 and ordinary 16 of 16 (100 %, out of the target); nine sparks with the watcher alone on the rim gave a margin of 2.2 or more.
Play script: the win at 413 s (6:53), idle lost at 277 s.

### Checks (mandate-3)
- `python core/missions.py test mandate-3`: ok, played won 413 s, won 413 s, won 413 s, won 413 s, won 413 s; idle lost 277 s, lost 277 s; 740 bytes.
- `python core/test/rush.py mandate-3`: ok, goal @rim (the thing eye); no win before 240 s; all lost 215 s, lost 215 s, lost 215 s.
- `python core/test/run.py`: exit 0; `ok missions: 18, checksums same, words ok`; PC 42 cases, 0 wrong; 6502 8 cases, 0 wrong.
- `python pc/test/play.py run` (headless, 113 scripts): 113 of 113 scripts ran to the end; mission-mandate-3 and -win, -idle, -idle-en ok.
- `python c64/game/build.py`: 64 of 64 banks. `python c64/game/test.py rules mission`: all well.
## Missions, lane missions (2026-12-28): margins of the 18 missions on seeds 97-128

Wins of the ordinary person (normal computer) out of 32 games each, seeds 97-128, `python core/test/person.py --margin --seeds 32 --first 97`.
The margin is the greatest enemy-fighter factor at which the person wins 16 or more. The band column is the lane's band for the mission where the lane had one.

Margins on seeds 97 to 128 (`--seeds 32 --first 97`; 16 or more of 32), with the lane's band: quorum-1 2.2 or more; quorum-2 2.2 or more; quorum-3 1.4; quorum-4 1.4; quorum-5 1.4; quorum-6 1.15; mandate-1 2.2 or more; mandate-2 1.6; mandate-3 2.0; mandate-4 1.6; mandate-5 1.15; mandate-6 1.15; remnant-1 2.2 or more; remnant-2 2.2 or more; remnant-3 1.15; remnant-4 1.4; remnant-5 1.25; remnant-6 1.4.

Changed by the lane (margin on seeds 65-96 during the work, 32 games): quorum-5 1.4 (was 2.2 or more); mandate-3 1.6 (was 2.2 or more);
remnant-3 1.4 (was 1.15); remnant-2 2.2 or more on seeds 65-128 (was 1.4 on 64 seeds).
Not met: mandate-3 is 2.0 on seeds 97-128; remnant-3 is 1.15 on seeds 97-128; remnant-6 is 1.4 (band 1.05-1.35): one to three
more troopers in its last wave at 1100 s changed nothing in the 32-game table (the wins are decided before that wave), so the lane left remnant-6 as it was.


## Round 9 check (2026-12-28, lane check-balance): new seeds 129-160, nothing changed

Checked by someone who did not write the numbers, on seeds 129-160 (not used for any tuning before). Nothing was changed; the misses are reported as they are.

### Made-up people (`core/test/person.py --seeds 8 --first N`, N = 129, 137, 145, 153; 1536 games a row pooled)
Wins in percent, pooled; the lowest pair in brackets.

| person, computer | goal | wins | lowest pair | result |
|---|---|---|---|---|
| beginner, easy | 60-90 | 76 | 52 (M-R; floor 40) | ok |
| ordinary, easy | over 90 | 94 | 80 (Q-R; floor 70) | ok |
| ordinary, normal | 45-65 | 54 | 42 (Q-R; floor 3) | ok |
| ordinary, hard | 10-30 | 26 | 10 (R-M; floor 3) | ok |
| good, normal | 65-100 | 64 | 56 (Q-M) | missed by 1 point |
| good, hard | 40-70 | 38 | 16 (R-M) | missed by 2 points |

The spread check (every pair within 15 points of its row mean) holds for every row except good against hard: Q-M 56 and R-M 16 against a mean of 38.
Without a winner: 149 to 174 games of 3456 a run.

### Missions, ordinary person (`core/test/person.py --missions --seeds 32 --first 129`, 1728 games)
Eight ordinary targets at F 1 are missed, all of them too easy: quorum-2 97 % (want 70-95), quorum-5 97 % (50-85), quorum-6 94 % (35-70),
mandate-4 97 % (50-85), mandate-5 100 % (50-85), remnant-4 97 % (50-85), remnant-5 100 % (50-85), remnant-6 91 % (35-70).
The other ordinary rows are in their targets.

### Margins of the five banded missions (`core/test/person.py --margin --seeds 32 --first 129`, ordinary against normal)

Margins of the five banded missions on seeds 129 to 160 (`--seeds 32 --first 129`; 16 or more of 32): quorum-5 1.4; mandate-3 1.4; remnant-2 2.2 or more; remnant-3 1.15; remnant-6 1.4.

### Words and timetables, as a player
quorum-5, mandate-3, remnant-2 and remnant-3: the numbers of units in the English and Danish lines match the timetable.
Warnings come before the raids in quorum-5 (the raid at 290 s is named at 270 s), mandate-3 (the eye line at 240 s names the eight sparks
before the first wave at 330 s) and remnant-3 (two waves are named at 270 s, before the one at 300 s).
Two places are not changed: the quorum-5 troopers come out at 170 s far to the west, and the line about them is at 180 s, so the player sees them walk;
remnant-2's raid from behind at 600 s is named in the same tick it appears, about five tiles from the minehead.

### Checks
- `python core/missions.py test`: 18 of 18 ok. quorum-5 played: 4 of 5 seeds won (the rule is 4 of 5); the fifth lost at 472 s.
- `python core/test/rush.py`: 18 of 18 ok.
- `python core/test/run.py`: exit 0; "ok   rules on the PC: 46 hold"; "ok   rules on the 6502: 46 hold"; "ok   missions: 18, checksums same, words ok"; "ok   levels, 384 games each".
- `python pc/pack.py`, `python pc/build.py head`, then `python pc/test/play.py run`: 113 of 113 scripts ran to the end.
- `python c64/game/build.py`: 64 of 64 banks. `python c64/game/test.py rules mission`: all well.
- GitHub, main at b08502c: amiga and amiga-sound completed success. The other workflows do not run on that commit (path filters).


## Missions, lane missions (2026-12-29): remnant-3 and remnant-6 in their bands; the margins of all 18 on seeds 161-224

The margin is the greatest F at which the ordinary person wins half of 32 games (`core/test/person.py --margin --only NAME --seeds 32
--first N`; the flag is `--only`, `--missions NAME` does not select a mission for `--margin`). The bands are the lane's, by mission
number (1 to 6, the same for each side): 2.0 or more; 1.6 to 2.2; 1.4 to 1.9; 1.25 to 1.7; 1.15 to 1.5; 1.05 to 1.35. The goals of the
person: the ordinary 60 % or more at F 1 and the good 75 % or more at F 1.

One change at a time, the first that met its band on both seed sets was kept; the later tries were not made.

- remnant-3 (mission 3): the first wave at 300 s is one trooper, not two (`300 unit 1 trooper @landing`). Try (a) of the list. Before:
  margin 1.4 on seeds 161-192 and 1.15 on 193-224. Now 1.4 and 1.4. Good at F 1: 81 % (26 of 32). Ordinary at F 1: 91 % (29 of 32; 100 %
  before). Tries (b) to (e) were not made.
- remnant-6 (mission 6): the wave at 500 s is four troopers, not three (`500 unit 4 trooper @p5`). Try (a). Before: 1.4 and 1.6. Now 1.15
  and 1.15 (band 1.05 to 1.35). Ordinary at F 1: 81 % (26 of 32; 75 % before). Good: 84 % (27 of 32; 81 % before). Tries (b) to (d) were
  not made.
- The words follow the counts: the say line at 300 s of remnant-3 is "A trooper comes to the pad." (da: "En astronaut kommer til
  pladsen."); the Events of remnant-3 and the enemy lines of remnant-3 and remnant-6 in `docs/missions/remnant.md` say one trooper at
  300 s and four at 500 s.
- The checker (`tools/check_missions.py --write`) wrote the screens of mandate-1 one screen out and gave both says of 180 s in
  remnant-3 the same text. Why: the page numbers the screens from 0 (`Screen 0`, the side), and the writer took screen N as the
  scene's N-th screen counting from 1, so screen 0 became the last one. Mended: the writer takes screens from 1 only and says so with a
  fault otherwise; the page of mandate-1 is numbered 1 to 5 like the other pages; a second say at the same second takes the second
  line of that second, per language. Two `--write` runs in a row change nothing (compared by `cmp`).
- `core/test/plans/quorum-5.h`: its comment says what the plan does now (the post at 12, 22; the glass; the idle fighters that hold it).

### Margins of the 18 missions, both seed sets

Each row is one mission; only remnant-3 and remnant-6 changed. The other 16 missions were measured again on the same seeds (32 games each
at each F; ordinary person, normal computer). The last column is the goal of `person.py --missions` (seeds 161-192, F 1, ordinary).

| mission | margin, seeds 161-192 | margin, seeds 193-224 | band | ordinary at F 1 | good at F 1 | mission-table goal, ordinary |
|---|---|---|---|---|---|---|
| mandate-1 | 2.2 or more | 2.2 or more | 2.0 or more | 29 of 32 (91 %) | 32 of 32 (100 %) | 91 %, no goal |
| mandate-2 | 1.6 | 1.6 | 1.6 to 2.2 | 29 of 32 (91 %) | 32 of 32 (100 %) | 91 %, met |
| mandate-3 | 1.4 | 1.8 | 1.4 to 1.9 | 29 of 32 (91 %) | 30 of 32 (94 %) | 91 %, met |
| mandate-4 | 1.4 | 1.6 | 1.25 to 1.7 | 30 of 32 (94 %) | 32 of 32 (100 %) | 94 %, OUT (want 50-85) |
| mandate-5 | 1.15 | 1.15 | 1.15 to 1.5 | 32 of 32 (100 %) | 32 of 32 (100 %) | 100 %, OUT (want 50-85) |
| mandate-6 | 1.15 | 1.15 | 1.05 to 1.35 | 20 of 32 (62 %) | 31 of 32 (97 %) | 62 %, met |
| quorum-1 | 2.2 or more | 2.2 or more | 2.0 or more | 32 of 32 (100 %) | 32 of 32 (100 %) | 100 %, no goal |
| quorum-2 | 2.2 or more | 2.2 or more | 1.6 to 2.2 | 32 of 32 (100 %) | 31 of 32 (97 %) | 100 %, OUT (want 70-95) |
| quorum-3 | 1.4 | 1.4 | 1.4 to 1.9 | 29 of 32 (91 %) | 27 of 32 (84 %) | 91 %, met |
| quorum-4 | 1.4 | 1.4 | 1.25 to 1.7 | 23 of 32 (72 %) | 29 of 32 (91 %) | 72 %, met |
| quorum-5 | 1.4 | 1.4 | 1.15 to 1.5 | 30 of 32 (94 %) | 29 of 32 (91 %) | 94 %, OUT (want 50-85) |
| quorum-6 | 1.25 | 1.15 | 1.05 to 1.35 | 32 of 32 (100 %) | 32 of 32 (100 %) | 100 %, OUT (want 35-70) |
| remnant-1 | 2.2 or more | 2.2 or more | 2.0 or more | 31 of 32 (97 %) | 32 of 32 (100 %) | 97 %, no goal |
| remnant-2 | 2.2 or more | 2.2 or more | 1.6 to 2.2 | 31 of 32 (97 %) | 31 of 32 (97 %) | 97 %, OUT (want 70-95) |
| remnant-3 | 1.4 | 1.4 | 1.4 to 1.9 | 29 of 32 (91 %) | 26 of 32 (81 %) | 91 %, met |
| remnant-4 | 1.4 | 1.25 | 1.25 to 1.7 | 30 of 32 (94 %) | 30 of 32 (94 %) | 94 %, OUT (want 50-85) |
| remnant-5 | 1.25 | 1.25 | 1.15 to 1.5 | 32 of 32 (100 %) | 32 of 32 (100 %) | 100 %, OUT (want 50-85) |
| remnant-6 | 1.15 | 1.15 | 1.05 to 1.35 | 26 of 32 (81 %) | 27 of 32 (84 %) | 81 %, OUT (want 35-70) |

All 18 margins are in their bands on both seed sets. At F 1 the good person wins 75 % or more in all 18 (lowest remnant-3, 81 %), and
the ordinary person 60 % or more in all 18 (lowest mandate-6, 62 %).

### Goals still missed, not moved

`python core/test/person.py --missions --only NAME --seeds 32 --first 161` prints "some out of their goals". The goals of those missions
were not moved (a goal is not moved to pass): the ordinary person's wins at F 1 are outside the goal of quorum-2 (100 %, goal 70 to 95),
quorum-5 (94 %, 50 to 85), quorum-6 (100 %, 35 to 70), mandate-4 (94 %, 50 to 85), mandate-5 (100 %, 50 to 85), remnant-2 (97 %, 70 to 95),
remnant-4 (94 %, 50 to 85), remnant-5 (100 %, 50 to 85) and remnant-6 (81 %, 35 to 70; 75 % before this round, also outside).
The goal of remnant-6 (35 to 70 %) is older than the lane's 60 % or more; at 81 % it is outside. The goal stays as it is.

### Checks (2026-12-29, lane missions)

- `python core/missions.py test`: 18 of 18 `ok`; each mission played won, the idle version lost. `remnant-3` and `remnant-6` with `--idle`: lost at 1200 s.
- `python core/test/rush.py`: 18 of 18 `ok`, exit 0.
- `python core/test/run.py`: exit 0; "ok   rules on the PC: 46 hold"; "ok   rules on the 6502: 46 hold"; "ok   missions: 18, checksums same, words ok".
- `python pc/pack.py`, `python pc/build.py head`, `python pc/test/play.py run`: "113 of 113 scripts ran to the end", exit 0.
  The win scripts of remnant-3 and remnant-6 end with their words: "Signe står på Sidste Plads." and "De tre pladser er vores.".
- `python c64/game/build.py`: "64 of 64 banks", exit 0. `python c64/game/test.py rules mission`: "all well", exit 0.
- Pictures: the won box of both changed missions was looked at (the words above). The pictures do not show the number of troopers;
  the counts are proven by the simulator only.

## Round 10 (2026-12-29, lane levels): easy and normal, measured on the made-up people

### The premise did not reproduce

The brief said an ordinary person wins 73 % against Normal. It does not, on any seed set we measured. The table as it stood before this
round (same games, `core/test/person.py`, 3 x 3 x 6 x 8 games per seed) gave:

| seeds | ordinary vs normal | beginner vs easy | ordinary vs hard |
|---|---|---|---|
| 1-4 (4 seeds) | 65.6 % | 80.7 % | |
| 301-304 (4 seeds) | 54.2 % | 67.7 % | |
| 401-416 (16 seeds) | 57.2 % | 78.5 % | 19.4 % |
| 601-616 (16 seeds) | 56.9 % | 80.6 % | 21.9 % |
| 701-716 (16 seeds) | 61.6 % | | |

The table was not forced to 73 %. The target used instead is the brief's band: an ordinary person 45 to 65 % overall against Normal.

The computer against itself (normal against normal, 8 maps, 768 games a set), the largest share of one side in a pair, limit 62 %:
601: 61.5; 701: 61.5; 801: 65.1 (over the limit); 901: 62.0.

### What changed

| number | before | after | in minutes (10 ticks a second) |
|---|---|---|---|
| PAY easy, Q M R | 3 3 3 | 2 2 2 | |
| DIG easy | 21 | 26 | |
| FIRSTT easy | 225 | 255 | 6.0 to 6.8 |
| PAY normal, Q M R | 7 7 8 | 7 6 8 | |
| FIRSTT normal | 150 | 120 | 4.0 to 3.2 |

Not changed: PAY hard, DIG normal and hard, MAXW, FIRSTW, FIRSTT hard. `core/ai.c` (header comment and table) and `core/README.md` carry the new
numbers. `core/test/person.py` and `balance/levels_sweep.py` had docstrings that still named an `inc=` tune format; `person.c` reads only `t=`.
The docstrings now say `t=` and the order of the 21 numbers (PAY easy Q M R, PAY normal, PAY hard, DIG E N H, MAXW E N H, FIRSTW E N H,
FIRSTT E N H).

### Easy: one lever at a time, beginner against easy, seeds 401-416

| change (from the table as built) | beginner vs easy |
|---|---|
| as built | 78.5 % |
| PAY easy 2 | 81.4 % |
| FIRSTT easy 255 | 77.6 % |
| MAXW easy 5 | 78.6 % |
| DIG easy 26 | 82.3 % |
| PAY easy 2, DIG easy 26, FIRSTT easy 255 (kept) | 84.6 % |

MAXW easy was not kept: it did not help, and the table keeps its value of 7. The easy changes do not touch Normal or Hard (checked: the
normal and hard cells on 601-616 are the same as before).

### Normal: the levers, and why the table is where it is

- Quorum's PAY at 6 and at 7 give identical games. A Quorum load is about 5 to 6 sand, so a PAY of 6 or 7 pays the same. PAY 8 for
  Quorum overshoots: Quorum against Remnant gives 75.8 % for Quorum (over the 62 % limit) on seeds 901-916.
- DIG normal 9 instead of 8 overshoots: Quorum against Remnant 64.3 % for Quorum (over the limit, with PAY 7 6 8).
- MAXW normal (11 or 20 as tried) and FIRSTW normal (3 or 8 as tried) had no useful effect on the people or the computer.
- FIRSTT normal changes only the games against a person. Against the computer it does nothing: with PAY 7 6 8, FIRSTT 120 and 150 give the
  same computer-against-computer games. FIRSTT 150 with PAY 7 6 8 gives ordinary against normal 64.2 %, with Remnant as the person's side
  against Mandate at 86.7 % (over the 80 % limit). FIRSTT 120 brings that to 60.9 %. FIRSTT 100 gives 50.4 % (34 to 70 by pair).
- Chosen: PAY normal 7 6 8 and FIRSTT normal 120. On seeds 901-916 the ordinary person against normal was 55.5 % (39 to 71 by pair): QM 71.1,
  QR 49.2, MQ 39.1, MR 52.3, RQ 60.2, RM 60.9.

### Final figures, seeds 1001-1016 (16 seeds, 128 games a pair, 768 games a cell)

These seeds were not used for tuning. The table is the committed one (the tune string was empty). Pairs are person's side first.

| matchup | result | brief or repo target | |
|---|---|---|---|
| beginner vs easy | 82.3 % (632 of 768); pairs QM 88.3, QR 85.2, MQ 66.4, MR 55.5, RQ 100, RM 98.4 | newcomer at least 75 % | met |
| ordinary vs easy | 97.8 % (751 of 768) | 90 to 100 % | met |
| ordinary vs normal | 53.0 % (407 of 768); pairs QM 73.4, QR 43.0, MQ 33.6, MR 64.1, RQ 43.8, RM 60.2 | 45 to 65 % overall, each pair 30 to 80 % | met |
| ordinary vs hard | 16.9 % (130 of 768) | hard clearly harder than normal | met (normal 53.0 % against hard 16.9 %) |
| good vs normal | 66.4 % (510 of 768) | 65 to 100 % | met |
| good vs hard | 29.4 % (226 of 768) | 40 to 70 % | not met, unchanged from before (27 to 36 % as built on the sets measured) |
| beginner vs normal | 25.9 % (199 of 768) | | |
| beginner vs hard | 9.4 % (72 of 768) | | |

No winner: 248 of 6912 person games (3.6 %), 13 of 768 computer-against-computer games.

Computer against computer, normal against normal, seeds 1001-1016: Quorum against Mandate 51.2 / 48.8; Quorum against Remnant 56.5 / 43.5;
Mandate against Remnant 43.1 / 56.9. Largest share 56.9 %, limit 62 %. Median game 8.3 minutes. The same table on other sets: 601: 59.7;
801: 61.4; 901: 60.8.

Spread between seed sets, the same table: beginner against easy 82.3 (1001-1016) and 84.6 (401-416, the combination above); ordinary
against normal 53.0 (1001-1016) and 55.5 (901-916). With 128 games a pair, expect a few points of movement between sets.

### Checks (2026-12-29, lane levels)

- Now, at commit 8732b3c (measured again on 2026-12-29; the bullets below this one are the checks as the round measured them): `python core/test/run.py`: exit 0 in 2 min 23 s. "ok   rules on the PC: 75 hold"; "ok   rules on the 6502: 75 hold"; fight mean 60748 cycles a tick (limit 62000), walk mean 58673, game mean 18104 (limit 20000, the first 2.5 minutes); "ok   missions: 18, checksums same, words ok"; "ok   computer games: 144, without a winner: 5, draws: 0"; "ok   levels, 384 games each": hard beats normal in 83 of 100, normal beats easy in 98 of 100; "ok   attack orders: 12261 runs, 12261 hit"; saved games 10402 bytes a save on the PC and 9170 on the 6502; "ok   junk orders": 1000000 calls, sum 07c6 on the PC and in WebAssembly. `python core/missions.py test`: 18 of 18 ok. `python c64/game/build.py`: 64 of 64 banks, the program has 1254 bytes free in one piece. `python c64/game/test.py`: exit 0 (see the rich part below). `node --test web/test/*.test.mjs` after `web/build.py`: 215 tests, 215 pass. `python tools/check_release_texts.py 0.2.0`, `tools/check_missions.py` and `tools/check_art.py` pass.
- `python core/test/run.py` (through a 3-process gate, see below): exit 0. "ok   rules on the PC: 46 hold"; "ok   rules on the 6502: 46 hold";
  fight checksums same, mean 61806 cycles a tick (limit 62000); walk mean 61594 (limit 62000); game mean 18042 cycles a tick (limit 20000,
  worst 68262); "ok   missions: 18, checksums same, words ok"; "ok   computer games: 144, without a winner: 5, minutes: 3.8 to 32.5";
  "ok   levels, 384 games each: hard beats normal in 83 of 100 (at least 60); normal beats easy in 98 of 100 (at least 75)";
  "ok   attack orders: 12261 runs, 12261 hit"; "ok   goal: 10 ok"; "ok   computer choices: 20 hold, 20 with the cartridge's calls";
  "ok   saved games": PC 42 cases, 0 wrong; 6502 8 cases, 0 wrong.
- `python core/missions.py test` (through the gate): exit 0, 18 of 18 `ok`; each played mission won in all five seeds except quorum-5
  (4 of 5, the seed that lost at 472 s). The first run crashed in a child process on a Windows DLL rename (`os.replace` into `core/built`):
  the library's name is a hash of the core sources and a comment edit to `core/ai.c` changed it during that run. Run again on the final
  source, it passed. No mission has `computer = true` (`mission.c` calls `nox_computer(1)` only with that flag), so the level table does not
  reach the missions.
- `python c64/game/build.py`: "64 of 64 banks", exit 0.
- `python c64/game/save_test.py`: "all well", exit 0.
- As measured at the end of this round, before commit 8732b3c (history): `python c64/game/test.py`: exit 1. 25 parts; 24 end "all well". The one FAIL is the rich part at normal: "FAIL normal: at most 36 units, 0 more than the 36 at the start; never under 8.5 ticks a second of 10". The check wants normal to grow its armies by 30 beyond the 36 it starts with; here they fall to 18 units by 100 s, and the run stops between 100 and 190 s (the tick counter drops) before they grow. The pace part passes (8.5 against 8). The same part run on a copy of HEAD (`git archive HEAD`, the table as it was: PAY normal 7 7 8, FIRSTT normal 150) prints the same line, the same numbers (18 units, 7 buildings at 100 s) and the same one fault. So this failure predates the round and the new table does not change it. It is not fixed here and the test is not weakened (see open items).
- Now, after commit 8732b3c (measured again on 2026-12-29): `python c64/game/test.py`: exit 0. 28 parts, all "all well". The rich part is split. normal: "from 0 units to 29 at most; never under 9.8 ticks a second of 10" (the check asks for 15 units more than the start, from an empty start, and it passes). crowd (the same level, 18 units a side put down at the start, 36 in all): "from 36 units to 36 at most; never under 8.6 ticks a second of 10; 2 measures with 30 units or more" (it holds the pace while the crowd stands, and it passes). easy: 14 units at most, never under 9.9 ticks a second. hard: 42 units at most, 8.0 ticks a second at worst (reported, not held). So the FAIL above is gone. The level table did not change in that commit; the test changed.

### Open items

- Good against hard is 29.4 % against the repo target of 40 to 70 %. It was 27 to 36 % as built and is not part of this round's brief.
- Computer against computer on 801 gives 61.4 % for the leading side. That is inside 62 % but the margin is 0.6.
- Beginner against easy, pair Mandate against Remnant: 55.5 %, the lowest pair of the easy cells.
- `core/test/run.py` starts up to about 20 processes, `c64/game/test.py` and `c64/game/build.py` also start several, and `core/missions.py test`
  uses 8. Those were run through a 3-process gate. `balance/levels_sweep.py` and `core/test/person.py` each use 8 workers and were not changed
  here (only their docstrings); the sweeps for this round used a 3-worker copy kept outside the repo.
- FIRSTT is a byte table, so 255 (6.8 minutes) is the longest easy wait possible without widening the type.
- `python c64/game/test.py`, rich part, normal (history, as measured before 8732b3c): the growth check (30 units beyond the start) failed on HEAD as well as on this round's table. Resolved by commit 8732b3c, which measures growth and pace apart (see above). The seeded 36 units of a crowd no longer count as growth.

## Round 11 (2026-12-29, lane5-core): the rules fixes, made-up people before and after

The rules changed under the same computer: a short of power now runs pads, scraping and the big weapons at half pace
(`core/work.c`, bit 8), a spark pack that does not fit waits, motes go to the nearest hive, the Deep Hammer's west and north
lines stop at the shaft, and a power use above 255 counts as a shortage. `python core/test/person.py`, two seeds, 96 games a
cell. "Before" is dc6757e, "after" is 0be506d; the goal is the one in the table above.

| made-up person | against | before: wins (%) | after: wins (%) | goal |
|---|---|---|---|---|
| beginner | easy | 77 of 96 (80) | 78 of 96 (81) | 60-85: met |
| beginner | normal | 26 of 96 (27) | 25 of 96 (26) | |
| beginner | hard | 7 of 96 (7) | 7 of 96 (7) | |
| ordinary | easy | 93 of 96 (97) | 94 of 96 (98) | |
| ordinary | normal | 62 of 96 (65) | 63 of 96 (66) | 45-65: before met, after missed (65.6 %) |
| ordinary | hard | 23 of 96 (24) | 24 of 96 (25) | 10-30: met |
| good | easy | 96 of 96 (100) | 96 of 96 (100) | |
| good | normal | 83 of 96 (86) | 81 of 96 (84) | |
| good | hard | 42 of 96 (44) | 38 of 96 (40) | 40-70: before met, after missed (39.6 %) |

Mean war minutes barely move (beginner against easy 7.6 to 7.5; ordinary against normal 9.0 to 9.2; good against hard 8.9 to 8.4).
The games without a winner: 30 before, 28 after (of 864).

What this says: most rows move by a few points either way, and the two rows that leave their goal are both close to the edge: ordinary against normal at 65.6 % and good against hard at
39.6 %. Both are the made-up people's rows, not the computer levels; nothing was retuned here.

### Checks (2026-12-29, lane5-core)

- `python core/test/run.py`: exit 0 at 0be506d; rules 85 hold on the PC and on the 6502; missions 18 with checksums same;
  hard beats normal 84 of 100 (at least 60); normal beats easy 98 of 100 (at least 75).
- `python core/missions.py test`: 18 of 18. quorum-5 first failed (3 of 5) and looked like the work of the half-pace power rule. It was
  not: over 24 seeds its scripted play won 16 with the rules of dc6757e and 18 with the new ones, so five seeds were luck either way.
  The play left 1000 sand unspent and lost its fight at 310 s. It now makes a second lot of fighters, and wins 24 of 24. The mission
  itself is unchanged.
- `python c64/game/build.py`: links. What the computer player's code reads must lie below $A000, and this round's rules pushed it 302
  bytes over. The largest function of the rules (`units_of`, 5 KB), `power_count` and `area_hit` are now marked `NOX_HIGH` and lie
  above it (`c64/game/link.ld`), so about 4 KB is free below the line. The whole program has 674 bytes left.

### What was decided

- Two of the made-up person's rows are less than a point outside their goals. With 96 games a cell the chance alone is about 5 points
  either way, so nothing was retuned.

## Round 10 (2026-12-30, lane mp3-rules): one against one, and the places

Measured for the two-people plan (`docs/MULTIPLAYER.md`, part F). Tools: `balance/wars.py` with `balance/wars_many.c` (computer against computer, 200 seeds, every pair of sides, every map, both places: 9600 wars), `balance/duel.c` (turret against turret), `balance/night.c` (the night, tick by tick with the core's own darkness). Nothing in the rules changed; the map `open` was mended.

### The map open

- `core/maps/mapgen.py` now checks every map before it writes `maps.h`: each letter against its turn, and the south-east base as the turn of the north-west one (a 3 x 2 building at 3,3 turns to 26,27). Missions are not checked here: each mission has its own map in its `.toml`, and no mission uses `open`.
- `open` had 9 pairs of letters that differed. Two mends were tried. The first (south-east follows north-west) took the 6502 cycles of `walk` and `game` over their limits (62633 of 62000, 20801 of 20000), so it was dropped. The one kept changes 9 letters in the north-west and none in the south-east: fight 55644, walk 59215, game 15437 cycles a tick, every check of `core/test/run.py` passes.

Checked again on the commit (2026-12-30): `mapgen.py --check` passes on all eight maps; a copy of `open.txt` with one letter changed is refused and named. `core/test/run.py` and `web/build.py` both run `mapgen.py` with a failing exit, so the check is already in the test run and the build; no extra wiring is needed. Sand within 8 tiles of each base (letters of sand, centres measured): before the mend 2 north-west and 4 south-east (8 and 16 tiles, close to the 7 and 16 first quoted); after it 4 and 4.

### Turret order (bld_tick: slot 0's turrets fire before slot 1's)

| Test | Result |
|---|---|
| 9600 wars, final map, order as now and taking turns by tick | winner, length and the 16-bit checksum the same in all 9600 |
| Turret duels, 6 ordered pairs of sides, 34 or 62 places each (plain map) | the same winners and ticks in both orders |
| Same-tick shots from both sides (60 wars) | 4594 happen, and none changes the state |
| Turrets with 10 hit points (a copy, to make a shot kill in its tick) | the order now decides a same-tick kill: slot 0 always wins it as now, and with turns it goes by tick |

Decided: the order is not changed. In the real rules no shot kills a turret in the tick its own turret would fire, so the order changes nothing measured. The turn-taking variant (a loop over the slots by `g_now & 1`, in `bld_tick`) does not fit the C64 as built: see "Cycle budget and C64" below.

### The start places: the night

Run with the core's own darkness (`NOX_DARK`), all 44 first rows, all 8 maps (the result is the same on all 8: the night does not depend on the map). First tick at which a row of the base is dark:

| First row of the night | Reaches first | Rows | Dark at tick 0 |
|---|---|---|---|
| 17 to 40 | north-west (rows 3, 4) | 24 | north-west in 28 to 40 (13 rows) |
| 0 to 16, 41 to 43 | south-east (rows 27, 28) | 20 | south-east in 4 to 16 (13 rows) |

Under the current draw (corner first, then a row of that corner's rows), each corner is first half the time by construction. Taking the 44 rows alike would give north-west first in 24 of 44 (54.5 %).

| Draw | P(north-west dark at start) | P(south-east dark at start) | Mean time to the first night | Mean time to the corner's own night |
|---|---|---|---|---|
| now: corner 1/2, then rows alike | 27.1 % | 32.5 % | 220 ticks (north-west branch), 112 (south-east branch) | 970 / 836 |
| *proposal*: as now, but in each branch the rows where that corner is dark at start get a smaller weight: 0.85 each (north-west), 0.54 each (south-east), the rows where it is not dark weigh 1 | 25.0 % | 25.0 % | 240 / 160 | 1040 / 880 |

(Half weight for those rows would give 18.6 % and 24.1 %, not 25 %. The weights 0.85 and 0.54 are the ones that give 25 % each; both the odds and the waits were computed from `night.c`'s output.)

One tick is a tenth of a second; a turn of the night is 44 steps of 80 ticks, so about 6 minutes. Each base (two rows) is dark for 13 of the 44 steps whatever the draw. The sides with sun: the Quorum's Petals and the Mandate's Panels (`solar` in `rules/roster.toml`); the Remnant has none. A corner that is dark at start has its sun buildings in the dark from the first tick. That is 32.5 % of the draws for the south-east corner and 27.1 % for the north-west one, so the side that sits south-east is the one that loses sun most often at the start. Which side sits where is the seat draw, so the answer to "which side matters most" is: the one at the south-east corner, and the Quorum only if it is drawn there. The proposal evens the start share; it lengthens the wait in both branches (by 20 and 48 ticks).

### One against one, computer against computer (9600 wars, final map)

Each unordered pair of sides, each map, seeds 1 to 200, twice: the sides as they are and with their places swapped. Ticks are tenths of a second. 156 of 9600 wars (1.6 %) had no winner by 33 minutes.

| Pair | Wars (no winner) | Wins of the first named side, of the decided | North-west wins, of the decided | Length, mean |
|---|---|---|---|---|
| Q-M | 3200 (56) | Q 52.9 %, M 47.1 % | 55.6 % | 9.8 min |
| Q-R | 3200 (81) | Q 54.9 %, R 45.1 % | 54.8 % | 10.0 min |
| M-R | 3200 (19) | M 38.1 %, R 61.9 % | 55.2 % | 9.6 min |

By side, over all its wars: Quorum 53.9 % of decided, Remnant 53.6 %, **Mandate 42.6 %** (at the north-west corner 48.0 %, at the south-east 37.2 %).

| Map | North-west share of decided wars (95 % +-) | Length, mean |
|---|---|---|
| 0 open | 65.5 % (+-2.7) | 9.2 min |
| 1 crater | 54.7 % (+-2.9) | 10.9 min |
| 2 strait | 55.0 % (+-2.8) | 10.0 min |
| 3 islands | 57.3 % (+-2.8) | 9.9 min |
| 4 rims | 55.5 % (+-2.8) | 9.8 min |
| 5 plain | 51.8 % (+-2.8) | 9.2 min |
| 6 boulders | 41.7 % (+-2.8) | 9.6 min |
| 7 poor | 59.8 % (+-2.8) | 9.4 min |

All decided wars: north-west 55.2 %, length median 8.5 min (10 % at 4.8, 90 % at 16.4, longest 33.3).

What the north-west advantage is **not**: the night (north-west first 54.8 %, south-east first 54.5 %, same seeds); the turret order (no change, above). Re-run on seeds 201 to 400 (9600 wars, `balance/wars_many.c` built as its header says; the driver script is not in the repo): north-west first 56.9 % of decided (n 5086), south-east first 55.2 % (n 4329), so the night is not the cause (difference 1.7 points, about 1.6 standard errors). The building-order test named in an earlier draft of this round has no tool in `balance/`, so it is not claimed here. Its cause is not found; candidates that are not tested: the order in which way-finding fields are served (`way.c`, by field number) and the order of the fog update. Until it is found, no unit number should be changed for the sake of one-against-one balance.

Re-run on seeds 201 to 400 (all pairs, maps and places, 9600 wars, 185 with no winner): north-west 56.1 % of decided (n 9415, 95 % about +-1.0); Quorum 56.1, Remnant 50.8, Mandate 43.1 (the first set: 53.9, 53.6, 42.6). The side shares moved by 2 to 3 points between the two seed sets, more than the +-1.0 of one set alone: give the side figures +-3. Pairs (north-west share of decided): Q-M 56.8 (first set 55.6), Q-R 54.9 (54.8), M-R 56.7 (55.2). Maps (north-west share): open 65.7, crater 53.6, strait 57.2, islands 59.7, rims 55.5, plain 54.1, boulders 43.2, poor 59.6, so each map figure is +-2.8 as in the table above. Median length 8.6 min, longest 33.3.

### Proposals, for the owner and the lead (not tried in the game)

1. Find the north-west cause (above) before any number is moved. The advantage is in every pair and in seven of the eight maps (boulders is the exception, 43 % on both seed sets), so a number change for one side would not remove it by itself.
2. The night draw: the weighting in the table above (25 % each), if the owner wants the corners equal in both the odds and the dark at start. It changes only the relay's draw of the first row of the night (`net_start_draw` in `net/`, not yet written), not the rules.
3. The Mandate: 42.6 % of its decided wars against the computer. A change to its numbers is needed, but none is tried here; the next step is `balance/arena.py` with one change at a time and `balance/wars.py` on the result, aiming at 50 +- 2 %.
4. The turret order: keep as it is. If a later change makes turrets one-shot (hit points below a shot), the turn order would then matter and must be measured again.

### Cycle budget and C64

- The cartridge as it is (`python c64/game/build.py` on this commit) builds with 658 bytes free for the program in one piece, as before.
- With the turn-taking order in `bld_tick` it does **not** link: `.late` overflows by 9 bytes, `.bss` by 33 and `.noinit` by 68 (llvm-mos keeps the new loop's variables in static memory). So the change would need room found first; the order is not changed, and the C64 keeps its 658 bytes.
- The cycle tests of `core/test/run.py` pass on this commit (fight 55644 of 62000, walk 59215 of 62000, game 15437 of 20000 cycles a tick, mean); the first mend of `open` had failed them (see the map section).

## Round 11 (2026-12-30, lane mp4-fair): the north-west corner

The north-west side won 55.8 % of the decided computer wars between equal sides (seeds 1801 to 3200, the order east, south, west,
north always). Tools: `balance/wars_many.c` (same set-up) with `balance/wars.py`'s pairs, maps and both corners; the seed range for
the verdict is given per table. "share" is the north-west side's share of the decided wars, all pairs, both ways, 95 % +-.

**Seat, not slot (before the fix).** Seeds 1001 to 1400, slot 0 at the north-west against slot 0 at the south-east: the north-west share
is 56.0 % and 55.7 %. The advantage follows the corner, not the slot, so the order of the sides in `bld_tick` is not the cause.

**The cause: the way fields' tie-break (`way.c`).** A way field is worked out from its goal outwards; a tile reached from two sides takes
the first look that reaches it, and the looks go east, south, west, north. With the order reversed the north-west share is 46.9 %.

**The fix (commit "Way fields: the order turns over in free wars only, per slot; the mend fits the C64 and the save").** In a free war each field turns the order over, in
its slot (one bit, REV, kept in the slot's `f_shut`, so the save has no new byte; a save of 0.2 reads as the old order for the field in
work). A mission keeps the old order in every field (`g_mission`). `tools/same_war.py` builds this tree with `-DNOX_WAY_OLD` (the order
of v0.2.0), so free wars are still compared with the release, and every other rule is held to be the same.

**Verdict on fresh seeds 3201 to 3560 (17020 decided wars with the fix, 16990 without; 360 seeds, 48 pairs, both corners):**

| Map | With the fix | Without (v0.2.0 order) |
|---|---|---|
| all | **49.7 % +-0.8** | 56.4 % +-0.7 |
| 0 open | 58.2 +-2.1 | 66.6 |
| 1 crater | 50.9 | 52.6 |
| 2 strait | 52.4 | 58.4 |
| 3 islands | 48.2 | 60.5 |
| 4 rims | 51.5 | 54.0 |
| 5 plain | 43.3 | 54.7 |
| 6 boulders | 39.7 | 43.6 |
| 7 poor | 53.6 | 60.5 |

Outside 47 to 53 %: **open (58.2)**, **plain (43.3)** and **boulders (39.7)**, and poor (53.6) only just. The fix takes the whole
map from 56.4 to 49.7, but it does not make each map even. The guess that followed (the maps differ between their two ends) was
wrong: see Round 12, where `python core/maps/mapgen.py --check` shows every map the same from both ends and the leaning is traced to
the code's fixed orders. The early sand (below) does not show it: at minute 0.5 to 3 the corners differ by 3 to 6 %.

**Walks turned 180 degrees (2000 random walkable pairs per map, both ends walkable; ticks, one unit, no other units).** A single unit goes
straight on where nothing is in the way, so most pairs take the same time both ways; the tie-break shows only on the walled maps.

| Map | Mean ticks, walk (new / old order) | Walk longer than the turned one (new / old) | Turned longer (new / old) |
|---|---|---|---|
| 0 open | 113.9 / 113.9 | 68 / 60 | 58 / 70 |
| 1 crater | 121.0 / 121.0 | 87 / 91 | 94 / 94 |
| 2 strait | 114.9 / 114.9 | 0 / 0 | 0 / 0 |
| 3 islands | 111.2 / 111.2 | 0 / 0 | 0 / 0 |
| 4 rims | 114.2 / 114.2 | 0 / 0 | 0 / 0 |
| 5 plain | 109.1 / 109.1 | 0 / 0 | 0 / 0 |
| 6 boulders | 117.3 / 117.3 | 88 / 92 | 89 / 85 |
| 7 poor | 107.7 / 107.7 | 0 / 0 | 0 / 0 |

**First 1800 ticks (3 minutes): sand brought home by equal computers (sum of the rises of the stock, sand / 10 a run, seeds 3201 to
3205, all maps, all ordered pairs of the three sides).** A side's corner is the place it began at in the war.

| Side | Fix: north-west / south-east | v0.2.0 order: north-west / south-east |
|---|---|---|
| Quorum | 66 / 62 | 66 / 62 |
| Mandate | 33 / 33 | 33 / 33 |
| Remnant | 53 / 52 | 55 / 51 |

**Checks (after the fix).** `core/test/run.py` passes in full (PC and 6502 checksums, levels, attacks, saves on the 6502, junk orders,
link, coverage). Saves: 10450 bytes a save on the PC, as in 0.2. `core/missions.py test`: 18 of 18. `pc/test/play.py run`: 113 of 113
scripts run to the end. `tools/same_war.py`: 98 of 98 scripts the same as v0.2.0 (86 of them missions). The recorded free wars
(`core/test/wars`, nine files) are recorded again with `tools/war_file.py record`; the missions' files are unchanged.

**Costs.** C64: 658 bytes free at v0.2.0, 476 with the first mend, **534 now (124 bytes for the fix; the aim was under 80: not met)**.
6502 cycles a tick (`core/test/run.py`): fight 56323 (v0.2.0: 61167), walk **59787** (v0.2.0: 59022; +765, 1.3 %), game 15041 (v0.2.0: 18905,
the games differ). All under the limits (62000, 20000). The look order is now computed from k (`k = j ^ rv3`, `D8[k << 1]`, the way back
`(k ^ 2) + 1`) instead of read from tables; the table form cost 61440 walk cycles and the save test's RAM.

**Open.** The per-map spread (open, plain, boulders). The C64's 124 bytes and the walk's 765 cycles. The fix is for free wars and
later wars between two people; a mission's ties are the release's (owner's choice whether a mission should be fair too).

## Round 12 (2026-12-30, lane mp6-ties): where the north-west lean comes from

Question: why do some maps lean to one corner in a free war between equal computers? Nothing in `core/` changed; the experiments
are builds with one `-D` switch each (scratch copies, not committed). Correction to Round 11 above: `python core/maps/mapgen.py --check`
says every map is the same from both ends (sand letters, dark tiles, both corners equal), so the map is not the cause. The leaning comes
from the code's fixed orders (the first look that wins a tie, the order of a ring scan, the sign of a draw, the front of the night).

### Fixed orders that decide ties (file and line, and the corner each favours)

1. `core/work.c` `sand_near()` (63-88): the four sides of each ring are scanned north, south, west, east; the first free sand wins. Favours
   north, then west, on ties. Used for hive and refinery places, collectors' sand and the aim of a shaft (`work.c` 129, 381, 443-464).
   Switch `TIE_SAND`: the side order reversed for the acting slot (`g_who`).
2. `core/nox.c` `room_near()` (75-92): rings scanned from the north-west corner (y up, x up). Favours north-west for a unit's room.
   Switch `TIE_ROOM`: the same rings from the south-east corner for slot 1.
3. `core/ai.c` `try_place()` (235-238): the four draws give the offset of a place; the sign is the same for both slots. Slot 0's place
   is `a_px - 7 + draws`, so the two corners do not get mirrored offsets. Switch `TIE_DRAW`: slot 1's offset point-reflected.
4. `core/ai.c` `aim_place()` (197-198): the aim at the middle of the map is `NOX_W / 2` (16) for both slots; its mirror is 15.
   A half-tile rounding. Switch `TIE_AIM`: slot 1 aims at 15.
5. `core/nox.h` `NOX_DARK()` (144): the night enters from the south (rows 31 first, then north). Favours the north-west in the dark.
   Switch `TIE_NIGHT`: the night enters from the north.
6. `core/way.c` `way_tick()` (116-120): the next field to work is the lowest index waiting (the Round 11 order turns over per field,
   not per corner). Switch `TIE_FIELD`: the highest index first.
7. `core/work.c` `bld_tick()` (296-302): in every quarter tick slot 0's buildings act before slot 1's. Switch `TIE_BLD`: slot 1 first.
8. `core/fight.c` `mend()` (279-295): the worst hurt friend wins a tie in D8 order. Switch `TIE_MEND`: reversed for slot 1.
9. `core/ai.c` `army()` (hard only, 455-470): a tie on the score goes to the first building. Switch `TIE_HARD`: the later one for slot 1.
   Hard is not in these wars (the computer is normal), so this is inert here.
10. Not switched: `core/work.c` `ring()` (12-30) walks from the building's south-west corner, so a unit is born on the first free tile
    of that walk, and the mirror starts from another corner; `core/move.c` side-step order (57-61, 97-102, 151-152);
    `core/fight.c` `next_near()` and `watch()` (index order of the enemy list). Fair by design, not a lean: `core/nox.c` `units_of()`
    (the first side alternates by tick) and `core/ai.c` `ai_tick()` (slot 0 looks at tick 3 of each 16, slot 1 at 11).

### The switches, computer against computer (wars_many, normal, both orders)

Same set-up as `balance/wars.py`: pairs Quorum-Mandate, Quorum-Remnant, Mandate-Remnant, both corners, computers on both sides, the
north-west share of the decided wars with 95 % +- (binomial). Built from `core/` at `next` (the Round 11 way order per field).

Seeds 3601 to 3850 (1500 wars a map; the decided count in brackets):

| switch | rims | plain | boulders | open |
|---|---|---|---|---|
| none (`next`) | 51.5 +-2.5 (1478) | 45.3 +-2.5 (1493) | 39.3 +-2.5 (1462) | 55.5 +-2.5 (1486) |
| `TIE_SAND` | 50.9 (1486) | 45.6 (1495) | 40.5 (1461) | 55.7 (1484) |
| `TIE_ROOM` | 51.5 (1478) | 45.2 (1494) | 39.1 (1462) | 55.4 (1486) |
| `TIE_DRAW` | 52.4 (1482) | 42.4 (1499) | 39.1 (1450) | 59.1 (1484) |
| `TIE_AIM` | 51.8 (1480) | 45.4 (1496) | 39.3 (1462) | 55.5 (1484) |
| `TIE_NIGHT` | 51.7 (1484) | 46.8 (1493) | 40.7 (1457) | 55.7 (1480) |
| `TIE_FIELD` | 50.8 (1488) | 42.8 (1496) | 40.1 (1462) | 56.2 (1487) |
| `TIE_MEND` | 51.5 (1478) | 45.3 (1493) | 39.3 (1462) | 55.5 (1486) |
| `TIE_BLD` | 51.5 (1478) | 45.3 (1493) | 39.3 (1462) | 55.5 (1486) |
| all of the above but `TIE_HARD` | 50.1 (1492) | 41.3 (1492) | 39.0 (1460) | 56.7 (1482) |

Seeds 4001 to 4500, fresh (3000 wars a map, +-1.8):

| switch | rims | plain | boulders | open |
|---|---|---|---|---|
| none (`next`) | 52.1 (2963) | 42.9 (2988) | 39.8 (2920) | 57.8 (2954) |
| `TIE_SAND` | 52.9 (2971) | 43.4 (2990) | 40.0 (2917) | 57.9 (2960) |
| `TIE_ROOM` | 52.1 (2964) | 42.9 (2988) | 39.7 (2922) | 57.8 (2953) |
| `TIE_DRAW` | 51.9 (2963) | 44.0 (2985) | 37.2 (2922) | 58.0 (2968) |
| `TIE_AIM` | 52.1 (2967) | 42.9 (2988) | 39.7 (2917) | 57.6 (2958) |
| `TIE_HARD` | 52.1 (2963) | 42.9 (2988) | 39.8 (2920) | 57.8 (2954) |
| `TIE_NIGHT` | 52.1 (2962) | 42.8 (2992) | 39.3 (2908) | 58.0 (2964) |
| `TIE_FIELD` | 52.4 (2961) | 42.0 (2985) | 39.4 (2918) | 58.3 (2962) |
| `TIE_MEND` | 52.1 (2963) | 42.9 (2988) | 39.8 (2920) | 57.8 (2954) |
| `TIE_BLD` | 52.1 (2963) | 42.9 (2988) | 39.8 (2920) | 57.8 (2954) |
| all of the above but `TIE_HARD` | 51.6 (2973) | 43.5 (2989) | 41.4 (2916) | 57.8 (2964) |

Reading the tables:
- No single switch moves boulders or plain to 45 to 55. The one that looked best on the first seeds, `TIE_NIGHT` for plain (46.8),
  went back to the base on fresh seeds (42.8): that was noise.
- `TIE_DRAW` moves plain and open the other way (plain 44.0, open 58.0 on fresh seeds) and boulders down (37.2): the draws matter, but
  not in the direction needed.
- `TIE_HARD`, `TIE_MEND` and `TIE_BLD` give the same counts as none. `TIE_BLD` changed no war: 0 of 6000 wars (seeds 3601 to 3850) differ
  in winner or end tick. They are inert in these wars, so they carry no lean.
- All together lifts boulders to 41.4 and leaves plain at 43.5 and open at 57.8: the lean is not carried by these switches.

### Mirror check (not used for the verdict)

`balance/mirror.c` (lane/mp5-fair) turns one war by half a turn. On rims seed 1 the first difference is at tick 3, the first computer
look. The likely cause (not traced) is slot 0 building on a tile its offset draws place without turning. A draw that is not turned is
a difference of realisation, not a lean, so this test cannot tell a lean from a draw. It is not a fairness measure as it stands.

### What to do

- No code. Nothing reaches the bar (rims, plain and boulders all within 45 to 55 with one mend of at most 60 bytes), so nothing is
  committed in `core/`. C64 bytes and cycles were not measured: no candidate passed the gate, and the nearest (`TIE_DRAW`, a
  point reflection of four draws) moves the wrong way.
- Next to test, in this order: `ring()` in `core/work.c` (the walk from the south-west corner), the side-step order in `core/move.c`
  (57-61, 97-102, 151-152), and the order of `next_near()`. Each as one `-D` switch with the tables above, 3000 fresh wars a map.
- The owner decides whether a lean of 5 to 10 points on boulders and plain is acceptable for a free war. It is not decided here.

Checks in this round: `python core/maps/mapgen.py --check` exit 0 (every map the same from both ends). The switch builds are
`clang -std=c89 -O2 balance/wars_many.c core/nox.c core/see.c core/way.c core/move.c core/fight.c core/work.c core/ai.c core/tables.c`
with one define each; the base build reproduces the sums of `balance/wars_many.c` on seeds 1 to 3 (45d2, 2012, 8a0e).
