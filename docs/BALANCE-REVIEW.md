# Balance review (challenge of round 2, 2026-12-28)

Lane: balance review. Read-only on balance/ and docs/ except this file. Tests and scratch copies in test-results/review/ (not committed).
Checked against commit c65067f.

## Rule check: model against core (what was read)
- **Attack reach differs from the core.** core/fight.c tgt_ok() and find_target() use Chebyshev distance max(|dx|,|dy|) <= range, and
  minimum range 2 (Chebyshev) for long units. balance/fight.py targets() uses d2 <= r*r+r (a disc). The disc is right for *sight*
  (core/see.c, table nox_circ), not for attacks. common.in_reach() says it is "the same as the core": that is wrong for attacks.
  Core long units reach 9.9 tiles on a diagonal (range 7); the model gives 7.5. Turrets use the same tgt_ok, so they are affected too.
- Shadow (reload x3/4) and signal (reload x3/2, rounded up) match core/fight.c unit_reload(). Ambush, whisper, mole, swarm, veteran
  bonuses read as in docs/GAME.md.
- Not in either model: tunnels, walls, boulders, crater rims, building hp (a base is not destroyed), start distance (fixed by the code).

## Measured (seeds 1-4 unless stated; sun and shadow)
- Chebyshev-reach copy of fight.py (test-results/review/cheb/): long>heavy roster 1/9, proposal 2 **4/9**. With the disc (as committed):
  roster 1/9, proposal 2 **5/9**. So the proposal's count depends on the reach shape: it is not robust to the real rule.
- Unseen seeds 5-8, measure 1, disc as committed: roster 1/9, proposal 2 **6/9**. The count moves by one pairing with the seed set
  (5/9 on seeds 1-4); a single seed set is not a basis for a decision. Output: test-results/review/harness_out.txt.
- Mixed armies, open and base fights averaged per faction, seeds 5-8 (limit 55 %):

      setting                 800 quorum / mandate / remnant    1500 quorum / mandate / remnant
      roster                  42.1 / 61.1 / 46.7                58.2 / 55.4 / 36.4
      proposal 2 (as is)      37.0 / 65.9 / 47.0                53.6 / 58.7 / 37.7
      config B (below)        39.1 / 65.2 / 45.7                55.6 / 52.8 / 41.7

  Mandate fails at 800 in every setting. Proposal 2 moves Mandate the wrong way at both sizes.

## Per proposed change (proposal-2.toml): decision with figures
Count = triad long>heavy pairings over 9 (target 7). Alone = proposal 2 with only that change, seeds 1-2 (roster baseline 0/9 there).

| change | alone | decision | figures and reason |
|---|---|---|---|
| versus heavy>long 80 -> 56 | 1/9 | take | fast>long and heavy>fast unchanged (9/9 and 9/9) |
| versus long>heavy 160 -> 200 | 1/9 | take with 240 | seeds 1-4: 200 without petrel hp/reload 4/9; 240 without petrel hp/reload 5/9 (config B) |
| lance sight 4 -> 5 | 1/9 | take | small effect alone; keeps long units inside their own vision |
| petrel sight 4 -> 5 | 1/9 | take | reach 8, sight 4 today |
| thrower sight 4 -> 5 | 2/9 | take | the only single change with +2 (seeds 1-2) |
| petrel hp 70 -> 84 | 1/9 | leave | petrel vs bulwark stays 0 % with and without it: it does not fix the pair it was for |
| petrel reload 36 -> 29 | 0/9 | leave | no count change; petrel vs bulwark still 0 % |

Config B = heavy>long 56, long>heavy 240, sight +1 for lance, petrel, thrower; no petrel hp or reload change. Count 5/9 (seeds 1-4),
mixed shares in the table above. Proposal 2 as a whole is still not applied: Mandate fails at 800 in both.

## Unit that beats everything for its price (proposal 2, seeds 1-4)
- Bulwark (Mandate heavy) wins 69-100 % against every combat unit except ox (bulwark vs ox 44 %, so ox wins 56 %).
  Not a unit that beats everything, but the closest: the Armour recipe leans on it.
- Mandate mirror: petrel vs bulwark 0 % in every run; mandate-vs-mandate long>heavy 0-10 % in every run. Same-unit pairs are not in measure 1.

## Build order that wins before anything can answer
- The economy model gives Remnant 3 combat units at 0:36, while Quorum's first combat unit is at 1:07 and Mandate's at 2:07.
- Fight model, roster, open field, 8 battles each (seeds 1-4, sun and shadow): 3 riders vs 1 thorn turret: riders win 0/8; 2 riders
  vs 1 thorn: 0/8; 3 riders vs 3 thorns, gatekeepers or nailers: 0/8; 3 riders vs 3 stilts: 0/8.
- Verdict: the 0:36 rush does not win against one turret. Open: a thorn costs 80 sand and 12 s, and Quorum starts with 400 sand; the
  economy model does not say when a defender can have a thorn up. Travel through tunnels is not simulated, so the arrival time is not known.
- 3 riders vs an empty base ends at tick 1 in the model: that is a rule of the model (no building hp), not a result.

## Stale numbers in docs/BALANCE-FIGHTS.md
- Its method says reach is a disc and is taken from the core: wrong for attacks (see the rule check).
- Its lance row says lance beats stilt (12 %); in both 4-seed runs (roster and proposal) lance vs stilt is 50 %.

## Open
- Long>heavy has not reached 7/9 on any seed set or setting tried (best: 6/9 on seeds 5-8). Mandate mirror (petrel vs bulwark) is 0 % at every setting tried.
- Distances, choke maps and walls were not tested: the model has no distance parameter and no walls.
- Two seeds in the lane's runs; seed spread on single rows is up to 10.7 points (stilt row).

## Wishes (files I do not own)
- balance lane (fight.py): attacks use Chebyshev distance and minimum range 2 Chebyshev, as core/fight.c does. common.in_reach(): say it is
  for sight only. Then re-run round 2.
- balance lane: put same-unit pairs into measure 1 (the Mandate mirror is where long>heavy fails).
- coordinator: rule change for long>heavy (for example long units hit first from range, or vision equal to range), since numbers alone do not reach 7/9.
- economy lane: a defender's earliest thorn in the economy model, and tunnel travel time, so that the 0:36 rush can be judged.
