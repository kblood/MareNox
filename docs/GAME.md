# The game

Look from above, 16 x 16 dot tiles, one base each, sand, helium and power. Inspired by the first base-building strategy games; no name, number, picture or
map comes from one. All numbers of units and buildings stand in `rules/roster.toml`; this page says what they mean. Where this page and the
roster disagree, the roster is right.

## Time and space
- The rules count in **ticks**, 10 a second. Whole numbers only (8 and 16 bits), so that a C64 and a PC reach the same state.
- A map is 32 x 32 tiles in the campaign and in the default build (`NOX_WS` 5); the core can be built for 64 x 64 (`NOX_WS` 6). A unit stands on one tile; no two units share one, hover units included. A unit moves from tile to tile
  and is drawn between them.
- Limits on a C64 game: 40 units and 24 buildings a side, 2 sides. Big machines: the core's arrays hold at most 126 units and 126 buildings (`core/nox.h`, NOX_UNITS and NOX_BLDS). The figure of 120 units and 60 buildings is not in the core; which is meant is open. The roster has three sides; the core plays two of them at a time.

## Ground
| Ground | Meaning |
|---|---|
| dust | open, can be built on |
| sand | can be gathered: each tile holds 60 loads of 1; empty it becomes dust |
| dark sand | rich: each load of sand also gives 1 helium for every 4 sand |
| rock | hard ground: bases are built here, wheels go 20 % faster |
| boulder | blocks the way and the sight; no hit points: a trooper breaks it on its 7th blow beside it, an ox with one blow; broken it leaves 30 sand and a way through |
| crater rim | blocks wheels and legs, not hover or hoppers; tunnels go under it |
| ice | on some maps only: a mission goal, never needed for building |

## Sand, helium, power
- **Sand** pays for buildings and simple units. **Helium** (helium-3, which sits in the dark sand) pays for what thinks: advanced units, the big
  weapon. **Power** is made and used from second to second; with less than is needed, production goes at half pace and a turret's reload doubles. As built, pad healing, sand scraping at the main building, landing and minehead, and the big weapons' charge stop while it lasts (open: UNITS.md Q31).
- Each side gathers in its own way:
  - **Quorum**: a hive keeps up to four motes. They fly, carry 6, and cannot be ordered one by one: you give the hive a field. Outside the signal they go on at two thirds of the pace, and keep on working.
  - **Mandate**: haulers carry 56, are slow and strong, and drive to a refinery. Each is a loss that hurts.
  - **Remnant**: a borer drives to a field and digs in. From then on sand comes home under the ground, 1 every 8 ticks, whatever stands between.
    Reaches the tiles within 2. When these are empty it has to come up (6 s) and move.

A main building scrapes together 1 sand every 3.2 seconds, so nobody is ever quite out of the game. Nothing can be built on sand or dark sand.

## The shadow
A band of night, about 40 % of the map high (12 of the 32 rows), moves over the map from south to north, one tile every 8 seconds, and comes in again below. On the 32-tile map a tile is dark for 96 seconds, then sunny for 256: a loop of 352 seconds (44 rows). It is one or two horizontal
lines on the screen, so even a C64 can draw it by changing colours at a line. In the shadow:
- solar power gives nothing (the Remnant's kettle makes 18 in any light);
- everybody sees 1 tile less, Mandate units 2 less;
- Quorum units reload in three quarters of the time (a third more shots): cold is what they like.
So everybody has hours of strength, sees them coming and plans for them.

## Fighting
- Damage = the unit's damage x the table `[versus]` of the roster (role against role), then the bonuses, at least 1.
- **Fast beats long, long beats heavy, heavy beats fast.** Support does not fight much. This holds for all sides and is the first thing a player learns.
- Low gravity: long units outrange what they can see. They need somebody else's eyes, and cannot hit what is nearer than 2 tiles.
- Range is a circle: `dx*dx + dy*dy <= r*r + r`. Sight is kept in 16 x 16 cells over the whole map.
- Moving wheels and legs raise **dust**: groups of six or more moving units are seen on the small map even in the fog.
- No air: no wings. What flies is a hopper on rockets: sent more than 3 tiles, it flies over boulders and rims at 3 ticks a tile and lands where it is sent. Then it is a ground unit and rests 8 s before it flies again; while its side holds a pad the rest is shorter (the roster says 3 s at a pad; open: UNITS.md Q8).

### Quorum: many and near each other
- *Signal*: a core reaches 10 tiles, a mast 8, a relay 6. Outside it every Quorum unit, motes too, moves and shoots at two thirds of the pace. Nothing stops for lack of signal.
- *Swarm*: +10 % damage for each other fighting Quorum unit on one of the 8 tiles next to it, at most +30 %.
- Weak spot: the masts. Whoever breaks the signal breaks the army.
### Mandate: few, and worth keeping
- *Veterans*: after 2 kills +15 % damage, after 5 also slow healing.
- *Crew*: when a vehicle is destroyed its crew gets out as one trooper with a third of the health. Brought to a base or bay it gives back half of the vehicle's sand.
- Weak spot: every loss is dear, haulers most of all.
### Remnant: from below
- *Tunnels*: a unit that enters a shaft can come out of any other shaft. It travels under the ground at 2 ticks a tile, plus 4 seconds to climb in and out:
  a far shaft takes longer than a near one. A mole makes an opening anywhere, for itself and two others, that
  closes behind them.
- *Ambush*: a unit that has stood still for 3 seconds is hard to see (from 2 tiles only) and its first shot does +50 %.
- *Mines*: a rider lays up to 2, on the tile it stands on. The first unit of another side that walks or drives onto one takes 30; hovering units do not set them off.
- *Whispers* take over a machine that has less than half its health, from 3 tiles, after 4 seconds of standing still (six looks, 8 ticks apart). Not troopers, not buildings. The machine keeps its health; any load it carries is paid into the Remnant bank at once.
- Weak spot: in the open and on the move they are the weakest of all.

## The big weapon
One each, dear, seen by the enemy when it is ready. It wounds a base; it does not end the game.
- **Burning glass** (Quorum): the aim shows for 4 seconds, then 160 hits the 3 x 3 tiles round the target at once. Glass and target must both lie in the sun. The roster says 160 over 4 seconds; which is meant is open (UNITS.md Q29).
- **Mass driver** (Mandate): throws rock across the whole map; every throw costs 100 sand that is not built with. It strikes at once, with no aim shown.
- **Deep Hammer** (Remnant): a quake along a line of 8 tiles from a shaft; 120 to each enemy building on the line, once. Units are not hit. It strikes at once, with no aim shown.

## The computer player

Easy gathers sand slowly and waits longer to send smaller waves. Normal and Hard send reserves to help collectors under fire.
Quorum keeps its waves together and sends relays behind them. Mandate uses rested hoppers to carry nearby troopers and orders
troopers to clear boulders on the march. Remnant uses forward shafts, moles, mines and whispers. Hard attacks sooner and favours
visible, damaged buildings without guns. When none is in sight, a wave on any level may still go at an enemy building the computer has
not seen: an open decision (docs/BALANCE.md, Round 7). The computer's turret houses, on every level, are placed towards the enemy's
main building whether it is in sight or not. At every level a big weapon waits for an enemy building to come into sight.

## How a mission ends
A mission's win is a list of conditions that must all hold (`core/mission.h`: things gone, a unit at a place, a place free of enemies, houses built, helium or sand banked, no houses or no fighters left for a side, a unit of ours that shoots within reach of a place (stand), a number of units of one kind (units), a time that passes). Every mission says its goal in one sentence. The shadow is not a win condition.

## Controls
Joystick or mouse: point, fire selects, fire on ground or enemy orders. Hold fire and drag: a group. Keys 1-9 call groups (the keyboard on PC, DOS and web; the web's touch buttons are 1, 2 and 3). Nothing in the game needs a
second mouse button.
