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

## Open
1. The hopper (130 sand, 30 helium) loses to everything but long units; its flight is not in the core yet, so it is not judged.
2. The Remnant holds its own without tunnels, ambush, mines, Whispers and the Deep Hammer. When they come it has to give something back.
3. Outside its signal the Quorum loses mixed fights by about 50 %, inside it wins by about 40 %. That is the idea, but the swing may be too big.
4. The computer player is one level only and always goes the same way.
5. In big battles (1500 sand and more, 25-40 units a side) the Mandate keeps about half its army against either enemy: its range pays more the
   thicker the crowd. Computer games are even all the same, for such armies are rare on a map of 32 x 32.
6. The duel lines ("beats", "beaten by") in `UNITS.md` were computed from the numbers of round 1.
