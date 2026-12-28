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

## Open for round 2
1. The Mandate earns about 1440 a minute at minutes 8 and 12 where the others earn 800-870.
2. The Remnant's first attack can stand at the enemy's door at 0:36.
3. "Long beats heavy" fails in 7 of 9 pairings. This is the rule a player learns first, so it has to hold in at least 7 of 9.
4. One value for helium in both simulators (now 3 and 4), one rule for range (`dx*dx + dy*dy <= r*r + r`, as the core has it).
5. The hopper's flight and the mole's digging are only roughly modelled.
