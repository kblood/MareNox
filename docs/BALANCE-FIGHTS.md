# Balance by fights (fight model)

Balance lane paper. Code: `balance/fight.py`, shared constants `balance/common.py`. Proposal: `balance/proposal-2.toml` (round 2; the older `balance/proposal-fights.toml` is kept for comparison). The roster (`rules/roster.toml`) is not changed by this work.

## Result (round 2, 2026-12-28)

Not met yet. Proposal 2 is a candidate, not a recommendation to apply.

- Helium is now 4 sand in the fight model too (was 3). `balance/common.py` holds the value; the fight model reads it. This alone moved the triads from 20 to 19 of 27.
- Triads with proposal 2 (7 changes: versus heavy>long 80 to 56, long>heavy 160 to 200, sight +1 for lance/petrel/thrower, petrel hp 70 to 84, petrel reload 36 to 29): 23 of 27 holds. Per kind, of 9 side pairings: fast > long 9 of 9, heavy > fast 9 of 9, long > heavy 5 of 9. Target was 7 of 9 for each kind. **Not met for long > heavy.**
- The bulwark (heavy) beats every long unit in 1 v 1 at equal price in the same faction (petrel vs bulwark 0 % in both sides). Changing bulwark hp (200 to 170) or reload (16 to 18) on top did not fix it (23 of 27 either way).
- Mixed armies (measure 3, 5 a side, sun and shadow): the limit is no side above 55 %. Roster: mandate 63 % at 800 and 56 % at 1500. Proposal 2: mandate 72 % at 800 and 64.5 % at 1500, quorum 56.5 % at 1500. **Not met; proposal 2 is worse at 800 and 1500.** The 300 worth size is within 48 to 52 %.
- Margin (winner keeps 15 to 60 % of its worth): not checked as a rule in this round. The "Left over" table of measure 1 gives winners at 0.71 to 1.00 of their worth on the roster, so most 1 v 1 wins are too clear.
- Not done in this round: the 2-measure mixed-army side shares at 600 are 51 / 56 / 43 % with proposal 2 (roster 58 / 47 / 44 %).

Measured on this PC: `python balance/fight.py --only 1` about 4 s; `--only 3 --sizes 300,800,1500` about 6 s (2 seeds each, 6 processes).

## What the model does with the bulwark
The heavy units close in at pace 9 and deal 80 % of their damage to long units; a long unit has 55 to 70 hp and sees only 4 tiles while its range is 7 to 8. The versus-table and unit-number changes above move the long>heavy count by one or two pairings each. Sight is the largest single lever found, but still small: +1 sight on the three long units gives 20 of 27 (from 19), and with hp too 21.

Open: long units need more than 30 % on the numbers above, or a rule change (for example long units hit first from range). Not decided here.

## Earlier notes (round 1, roster before round 2)

Status: the model runs, the full run takes about 27 s on this loaded PC (2 seeds).
The proposal (2 numbers) does NOT meet the aims. The triads, the side shares and
the single-type limit are still open. Details in "Result" and "Weak".

## How to run

    python balance/fight.py                  all four measurements, roster as it is (2 seeds)
    python balance/fight.py --proposal       the same with balance/proposal-fights.toml applied
    python balance/fight.py --only 1         one measurement (1, 2, 3 or 4)
    python balance/fight.py --seeds 3        more seeds (about 40 s on this PC)
    python balance/fight.py --signal off     Quorum signal off (or relay); default on
    python balance/fight.py --events         count how often each bonus fires
    python balance/fight.py --search STATE   coordinate search over the proposal numbers

Needs Python 3.11+ (tomllib), numpy. Uses up to 6 processes. Same code and seeds give the
same numbers. Output goes to stdout only.

## Method

- Field 48 x 32 tiles, open, no walls. Each fight runs tick by tick up to 1200 ticks.
  Timeout is a draw.
- Units move by pace (ticks per tile), shoot by reload, reach = range (tiles).
  Distance is squared Euclidean (d2). Reach r2 = range*range + range.
- Sight: sight2 = s*s + s. A unit sees enemies inside its sight; teams share vision.
  Shadow cuts sight by 1 (Mandate by 2), minimum 1.
- Numbers are read from `rules/roster.toml` at start. Only `balance/proposal-fights.toml`
  overrides them, and only when `--proposal` is given.
- Equal price: each side buys packs of the same worth (about 600, or 300/1200/2400 in
  measurement 3). Price per pack = sand + 3 * helium.
- Victory: a side is beaten when it has no alive unit with damage (or a whisper).
  Both beaten at once is a draw. Result = winner, ticks, surviving worth share.
- Turrets (base attack): quorum thorn x3, mandate gatekeeper x3, remnant nailer x3 at the
  defender base. Turrets only shoot; they are not fighters.

Bonuses from docs/GAME.md that the model applies:
- Quorum swarm: +10% damage per other fighting Quorum unit within d2 <= 4, max +30%.
- Quorum signal: pace and reload of out-of-signal Quorum units x1.5 (ceil); in shadow
  reload x0.75 (ceil). Signal modes on (default), off, relay (relay within d2 36).
- Mandate veterans: +15% damage after 2 kills; after 5 kills a slow heal (1 hp per 50 ticks,
  a model value).
- Mandate crew: a destroyed wheel vehicle (petrel, bulwark, etc.) spawns a trooper with
  hp 15 (45 / 3) at the nearest free tile within 3.
- Remnant ambush: a Remnant unit standing still for 30 ticks is hidden (seen only from
  d2 <= 4, or by a watcher within d2 25). Its next shot gets +50% and resets the still
  counter.
- Rider mines: 30 flat damage. A rider lays up to 2 mines at the tile it fires from.
  Mines trigger on enemies that are not hovering or hopping.
- Mender: heals 4 hp to a neighbour within d2 2 every 10 ticks.
- Whisper: 40-tick channel within d2 12. Takes over enemy machines (not troopers, not
  buildings) below half hp. Without a channel target it walks to the nearest visible
  wounded machine.
- Mole: bursts once when an enemy is within d2 9: 20 flat damage to units within d2 2.
- Long units back off when a visible armed enemy is within (its range + 1).
- Blocked units slide sideways at equal distance.
- Role table (versus) from roster: heavy->fast 150%, fast->long 160%, long->heavy 160%,
  fast->heavy 60%, heavy->long 80%, buildings row 100%, fast->building 50%,
  support->building 40%.

Measurements:
1. Every combat unit against every other, equal price, both lights (sun and shadow),
   both sides (swap), seeds. Gives win shares, leftovers, and role triads on the 9
   side pairings (27 checks: fast > long, long > heavy, heavy > fast).
2. Mixed armies of 600, 5 recipes a side (Quorum Swarm/Lance/Line/Eyes/Wall,
   Mandate Crew/Veteran/Hop/Armour/Reach, Remnant Rider/Thrower/Ox/Whisper/Burrow),
   every side against every other, sun and shadow. Open field, and base attacks with
   3 turrets.
3. Army sizes 300, 600, 1200, 2400 (open field), plus cheap single-type swarms.
4. Marginal value of each unit inside its army: the army's win share with the unit minus
   the same army with the unit's budget given to the others. 10 rivals, sun and shadow,
   seed 1.

## Seeds and spread

Default run uses seeds 1 and 2. The "spread" is the difference between the two seeds
(percentage points). In measurement 1 the unit spreads are 0 to 5.4 points (lance 5.4 in
the 3-seed run, 1.8 in the 2-seed run); side shares in measurement 2 spread 0.2 to 1.7
points. Measurement 4 uses seed 1 only.

## Measurement 1: unit against unit (roster as it is, 2 seeds)

Row unit win share (%) against column unit, equal price, both lights and sides.

    unit      solo   sun    shadow   note
    bulwark   96.4   98.2   94.6     beats every unit except ox (50)
    stilt     84.8   76.8   92.9     beats spark, lance, trooper, petrel, hopper, rider; 50 vs ox and thrower; loses to bulwark
    ox        80.4   80.4   80.4     beats most; 50 vs stilt and bulwark, 38 vs petrel, 25 vs thrower
    spark     75.9   73.2   78.6     beats lance, petrel, thrower, hopper, rider; 58 vs trooper; loses to stilt, bulwark, ox
    trooper   74.1   76.8   71.4     beats long and most fast; loses to bulwark, stilt, ox
    rider     64.3   64.3   64.3     beats long and supports; loses to spark, stilt, trooper, bulwark, ox
    thrower   58.9   64.3   53.6     beats long and supports; loses to spark, trooper, bulwark, hopper, rider; 50 vs stilt
    hopper    57.1   57.1   57.1     beats lance, petrel, thrower and supports; loses to spark, stilt, trooper, bulwark, rider, ox
    petrel    44.6   50.0   39.3     beats lance and ox (62), supports; loses to the fast and heavy units
    lance     42.0   37.5   46.4     beats stilt (12), petrel and ox (38); loses to the rest
    whisper   28.6   28.6   28.6     beats watcher, relay, mender, mole only (supports)
    watcher   10.7   10.7   10.7     support: 50 vs the other supports, 0 vs every fighter
    relay     10.7   10.7   10.7     support
    mender    10.7   10.7   10.7     support
    mole      10.7   10.7   10.7     support

Supports have no damage (watcher, relay, mender, mole) or little (whisper): a side with
only supports is beaten at once. So their solo numbers mostly show that they need an army.
Leftover worth of wins (2 seeds): spark 0.85, stilt 0.82, lance 0.88, trooper 0.86,
bulwark 0.79, petrel 0.86, hopper 0.86, rider 0.93, ox 0.72, thrower 0.76, whisper 1.00.

### Role triads on the 9 side pairings (27 checks)

Holds in 20 of 27 (same before and after the proposal). Failures:
- long > heavy fails in 7 of 9 side pairings (0% to 50%). Quorum-vs-quorum 12.5%,
  quorum-vs-mandate 0%, quorum-vs-remnant 37.5%, mandate-vs-quorum 50%, mandate-vs-mandate
  0%, remnant-vs-quorum 50%, remnant-vs-mandate 0%. Mechanism not analysed yet.
- fast > long and heavy > fast hold in all 9 pairings (100%).
- Remnant-vs-remnant long > heavy passes (75% in the 2-seed run, 58% in the 3-seed run),
  but it is the only long > heavy pairing that passes.

The aim "fast > long > heavy > fast in all 9 pairings" is not met. The triad that fails is
long > heavy. The proposal below does not touch lance, petrel or thrower.

## Measurement 2: mixed armies of 600

Side win share over all mixed fights (open and base):

    side      all    sun    shadow   seed spread
    quorum    63.9   58.8   69.0     0.6
    mandate   44.0   46.0   41.9     1.3
    remnant   42.2   45.2   39.2     0.6

Base attacks (3 turrets) are very one-sided. Mandate Armour (100) and Remnant Ox (100) beat
their rivals; Quorum Eyes and Lance beat Mandate's base; most other lights win 0 or 100.
Turrets kill slow units and the attacker either wins by a light, or loses. This is the
weakest part of the model (see "Weak").

## Measurement 3: army sizes

Side share in open mixed fights (before; 2 seeds for 300 and 600, 1 seed for 1200 and 2400):

    size    quorum   mandate   remnant   best army / worst army
    300     52.5     48.0      49.5      Armour 95 / Lance 5
    600     64.0     43.8      42.2      Wall 92 / Hop 8
    1200    57.0     55.0      38.0      Wall 90 / Hop 5
    2400    54.0     70.0      26.0      Armour 95 / Thrower 5

Cheap single-type swarms (first side's win %):

    size    spark-trooper   spark-rider   trooper-rider
    300     100             100           100
    600     75              100           100
    1200    50              100           100
    2400    0               100           100

The spark and trooper swarms beat the rider swarm (100%) at every size. Spark-trooper flips with size (100, 75, 50, 0). Remnant's share falls
at 1200 and 2400 (38 and 26 percent). The cause is not analysed here; it is a model
result, not checked against the game.

## Measurement 4: value of each unit inside its army (seed 1)

Marginal = army with the unit minus the same army without it (budget to the others).

    unit      solo    marginal (before)   marginal (after)
    stilt     84.8%   +27.5               +18.8
    ox        80.4%   +10.0               +16.2
    bulwark   96.4%   +5.8                +5.8
    spark     75.9%   +3.3                +3.3
    trooper   74.1%   +2.0                +3.0
    mender    10.7%   -1.7                +0.0
    rider     64.3%   -8.8                -3.8
    relay     10.7%   -2.5                -5.0
    lance     42.0%   -18.3               -16.7
    whisper   28.6%   -18.3               -18.3
    petrel    44.6%   -25.0               -21.7
    thrower   58.9%   -25.0               -25.0
    watcher   10.7%   -28.3               -35.0
    mole      10.7%   -37.5               -37.5
    hopper    57.1%   -60.0               -65.0

Answer to "which unit is never worth buying": hopper (lowest marginal, both before and
after; a mixed army with hopper does worse than the same army without it). Mole and watcher
are next. Support units are worth little in armies because they have no damage.

Answer to "which unit is always worth buying": stilt (highest marginal, +27.5 before,
+18.8 after). Ox is second.

## Result of the search and the proposal

Search (coordinate search over 12 numbers, each at most +/-30%, objective = measurement 1 and
mixed open fights on seed 1, with penalties for triads, side shares and single-type solo
over 60%). Sweep 1 was not finished (15 trials left) when the search was stopped. It
accepted stilt.hp 110 to 88 and bulwark.hp 200 to 240. Other trials (bulwark reload,
ox reload, spark hp) gave no gain.

Bulwark at 240 made bulwark win 100% solo, so that number was rejected. The final proposal
uses bulwark.hp 200 to 170 (chosen by hand from a single measurement 1 run, not by the
search). Both changes are small (-20% and -15%).

Proposal (`balance/proposal-fights.toml`):

    id       field   from   to    why
    stilt    hp      110    88    heavy quorum unit wins 84.8% solo and has the largest
                                  marginal (+27.5). Less hp lets long units trade better.
    bulwark  hp      200    170   wins 96.4% solo, the top single unit. Less hp keeps the
                                  mandate heavy from beating everything.

Effect (2 seeds, same measurements):
- stilt solo 84.8 to 78.6; bulwark solo 96.4 to 92.9.
- Side shares, all mixed fights: quorum 63.9 to 57.4 (sun 58.8 to 48.1, shadow 69.0 to 66.7);
  mandate 44.0 to 45.8; remnant 42.2 to 46.8. Quorum is still above 55 overall.
- Triads: still 20 of 27.
- Marginal: stilt +27.5 to +18.8, ox +10.0 to +16.2. Hopper stays the worst.
- Not met: no unit is never-worth-buying yet (hopper still -65), triads and single-type
  armies are not fixed.

## What the model leaves out

- Dust, tunnels, mole bringing others along, hopper flight cycle and 2-trooper carry.
- Big weapons, hammer, mass driver, burning glass, boulders.
- Half pace and power systems. Turret power is assumed full.
- Healing rates other than the mender and veteran heal (model values).
- Pathfinding: movement is greedy straight toward the target, with a sideways slide.
- Team-wide vision (all units share sight). Chebyshev distance is not used; the Euclidean
  d2 is an approximation of the in-game range.
- Quorum signal is assumed on for measurements 1, 2 and 4 (use --signal off to check).
- Base attacks use turrets only (no fighters defending), and no walls.
- Whisper takeover almost never fires (1 takeover in 360 mixed fights), because whispers
  have 40 hp and are focus-fired.
- Support units with no damage lose at once when alone, so their solo numbers are an artifact.

## Weak

- Aims not met: the triads fail on long > heavy (7 of 9 pairings); no unit is "never worth
  buying" as a clear rule (hopper is the worst, but mole and watcher are close); single-type
  armies over 60% remain (bulwark 92.9, stilt 78.6, ox 80.4, spark 75.9, trooper 74.1 solo).
- Search was not finished (sweep 1 with 15 trials left). Only 2 of the 12 allowed numbers were changed.
- Base attack results are close to all-or-nothing; turret power is not calibrated.
- Signal modes off and relay were not measured in this run (only the code path exists).
- Timing: full run measured 27 s with 2 seeds on a PC loaded by other lanes. Not measured
  on an idle PC.
- The 3-seed run gave different triad and side numbers (for example remnant-vs-quorum long
  > heavy 50%, quorum-vs-quorum long > heavy 8.3%). Spread between seeds is small but the
  triad numbers are sensitive.
- Model constants (veteran heal, crew hp, mine damage, burst damage, ambush bonus) are
  guesses from GAME.md, not tuned.
