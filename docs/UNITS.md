# Units and buildings: the plan

Lane: units. Numbers come from `rules/roster.toml` (the roster is right where this page disagrees). Things the roster does not say are marked **(prop.)** and are listed again in "Open questions" (Q1-Q31). Ticks: 10 a second. Tiles: 16 x 16 dots. Names in English here; the Danish names are in the roster.

## 1. Common rules

**Distance, range and sight.** Moving and placing count steps: the larger of the steps across and down (Chebyshev; `steps()` in the core). Range is a circle: a target is in range when `dx*dx + dy*dy <= r*r + r`, with r in tiles (`R2` in `core/nox.c`). Sight and signal are discs of 16 x 16 cells (`see.c`). Range and sight are in tiles.

**Movement.** A unit needs `pace` ticks per tile. Its two move pictures (a, b) swap every `pace / 2` ticks, rounded down, at least 1. Every unit takes one tile of its own: no two units share a tile, hover ones included (the core keeps one occupant per tile; Q2 closed). A diagonal step takes pace x 1.414, rounded (`(pace*1414+500)//1000` in `tables.py`); on rock a wheeled unit takes pace x 5/6, rounded.

**Shots.** A shot always hits. One shot = one hit; a shot is taken every `reload` ticks while a target is in range and seen.
- Damage per shot: `eff = damage x versus[attacker role][target role] / 100`, rounded to the nearest, halves up, at least 1 (`tables.py`, `dmg_row`). Then the bonuses (below) add to `eff`, each as a fraction of the damage in 128ths, rounded down (see the bonus lines).
- Shots to kill: `ceil(hp / eff)`. Seconds to kill: `shots x reload / 10`.
- A boulder is not hit by `versus`: the core has no hit points for it, only a count of blows (7 trooper blows, or 1 ox blow). Flat damage from specials (mine, glass, driver, hammer) is not multiplied by `versus` (prop. Q14, Q15).

**Duel figures in this page.** The "beats" and "beaten by" lines are 1 against 1, computed from the roster and `[versus]` with no range, no bonuses, no shadow. `you N shots S s; it M shots T s` = your shots and seconds to kill it, and its shots and seconds to kill you. "no return" = it cannot hit back. The side that kills first wins the duel. Range decides in real play: a long unit that cannot see its target does not shoot. The duel lines and the same-price lines are written by `tools/duels.py`.

**Vision.** A side sees the union of what its units and buildings see (prop. Q3). A long unit fires only at a target its side sees, and within its own range.

**Shadow.** The shadow band moves north one tile per `tile_ticks` = 80 ticks. In the band: solar power is 0; every unit sees 1 tile less (Mandate 2 less, not below 1); Quorum reload is `reload - reload / 4` (a quarter taken off, rounded down), at least 1: 9 gives 7, 5 gives 4. Buildings see 1 tile less too, on every side, Remnant included (Q28).

**Signal (Quorum).** A Quorum tile is in signal when within range of a core (10), a mast (8) or a relay (6). Outside signal a Quorum unit moves and shoots at two thirds of its pace: ticks `x 3 / 2`, rounded down (`p + p / 2` in `move.c`). Motes are slowed in the same way: outside signal they move at two thirds of the pace and do not stop (quorum-1 and the briefing agree; the say at 100 s in `missions/quorum-1.toml` still says "motes stop").

**Bonuses.**
- Swarm: +10 % of `eff` (13/128 of the damage, 10.2 %) for each other fighting Quorum unit on one of the 8 tiles next to it, at most 3 of them (+30 %).
- Veterans (Mandate): after 2 kills +15 % (19/128 of the damage, 14.8 %); after 5 kills the unit also heals 1 hp every 16 ticks (`see.c`).
- Ambush (Remnant): a unit that has stood still for about 3 s (four looks, 8 ticks apart) is seen only from 2 tiles, and its first shot does +50 %. A stopped unit moves again at once when ordered.
- Crew (Mandate): when a vehicle (hauler, bulwark, petrel, mender, hopper) dies, a trooper with a third of its hp (45 gives 15) comes out at its tile. Brought to a landing or bay it gives back half the vehicle's sand (hauler 75, bulwark 85, petrel 70, mender 45, hopper 65).

**Power.** A side's power is the sum of its buildings' `power`. When use is more than production, unit production runs at half pace (ticks x 2) and a turret's reload is doubled. Construction is not changed. Under the same shortage, as built, pad healing, sand scraping at the main building, landing and minehead, and the charge of Burning Glass, Mass Driver and Deep Hammer all stop while it lasts: the check in `bld_act` (`work.c` 251) returns before them (Q31). Solar gives power only on tiles outside the band (prop. Q6).

**Production.** A building makes one pack at a time. `seconds` in the roster are for one pack. The sand (and helium) is paid when the order is placed; the pack comes out when its time has run out. A unit that needs a building (`needs`) can be made only while that building stands.

**Wrecks.** The core removes a dead unit at once. The wreck picture is drawn by the view; the core has no 300-tick timer (Q18).

**Collecting.** Loading takes 1 tick per sand. Dark sand gives 1 helium for every 4 sand carried (sum kept per side, rounded down).

## 2. Quorum units

### Mote (collector, hover, 40 sand, 6 s, pack 1, hp 20, sight 3, pace 5, carries 6, made at hive)
- **World:** a cloud drone of cold metal that carries dark sand to the hive, one field at a time.
- **Fight:** no weapon. The first thing that dies in any fight.
- **Pictures:** move a: four blades spread; move b: blades folded; work: a dish tilted down to the sand.
- **States:** idle at the hive; going (5 ticks a tile, 7 on a diagonal); loading (1 tick a sand, 6 ticks for a full load of 6); going home (5 ticks a tile, 7 on a diagonal); unloading (one wake of 10 ticks for up to 8 sand); outside signal at two thirds of the pace (see Signal).
- **Special:** carries 6. Hive keeps 4 motes. The player gives the hive a field (a tile); motes cannot be ordered one by one.
- **Odd cases:** field empty: motes go idle at the hive. Signal lost: they go on at two thirds of the pace and keep the load. Hive destroyed: motes keep the load and go to the nearest own hive or core in signal; with none, they stop (prop. Q19).
- **Beats:** none (no weapon).
- **Beaten by:** Trooper 3 shots 3.6 s (no return); Bulwark 1 shot 1.6 s (no return); Petrel 1 shot 3.6 s (no return); Hopper 2 shots 2.4 s (no return); Rider 2 shots 1.8 s (no return); Ox 1 shot 1.3 s (no return); Thrower 1 shot 3.0 s (no return).
- **Computer player:** keeps 4 motes at all times; gives the hive the nearest field with the most dark sand; takes a new field when one is empty.

### Spark (fast, hover, 50 sand for pack 2, 8 s, hp 36, sight 5, range 2, damage 5, reload 8, pace 4, made at foundry)
- **World:** a light drone of wire and glass that flies ahead of the Quorum's lines.
- **Fight:** fast, short reach, many together. Good against Mandate hoppers and haulers; dies to heavy units.
- **Pictures:** move a: four rotor arms at 45 degrees, light low; move b: arms level, light high; shoot: two short cyan bolts from the front light.
- **States:** idle; going (4 ticks a tile); shooting (8 ticks a shot, target at 2 tiles or less); wreck.
- **Special:** swarm bonus (see 1).
- **Beats:** Hauler 23 shots 18.4 s (no return); Petrel (you 9 shots 7.2 s; it 3 shots 10.8 s); Mender 14 shots 11.2 s (no return); Borer 15 shots 12.0 s (no return); Thrower (you 9 shots 7.2 s; it 3 shots 9.0 s); Mole 20 shots 16.0 s (no return); Whisper 7 shots 5.6 s (no return).
- **Beaten by:** Bulwark (you 67 shots 53.6 s; it 2 shots 3.2 s); Hopper (you 18 shots 14.4 s; it 3 shots 3.6 s); Rider (you 11 shots 8.8 s; it 5 shots 4.5 s); Ox (you 57 shots 45.6 s; it 1 shot 1.3 s).
- **Even:** Trooper (7.2 s each).
- **Same price, whole armies:** against The Mandate's army -22 % of its worth left (range -59..18); against The Remnant's army -33 % of its worth left (range -67..-8). Minus: the other army wins. From balance/arena.py, equal worth.
- **Computer player:** swarms in groups of 4 or more at the nearest Mandate hopper or hauler; pulls back out of a heavy unit's range.

### Stilt (heavy, legs, 90 sand, 14 s, hp 100, sight 5, range 3, damage 17, reload 14, pace 9, made at foundry)
- **World:** a tall walking gun on thin legs; the line that stands in front.
- **Fight:** heavy; beats fast units; the heavy units of the other two sides beat it.
- **Pictures:** move a: left legs forward; move b: right legs forward; shoot: legs planted, a short beam from the top.
- **States:** idle; going (9 ticks a tile); shooting (14 ticks a shot); wreck.
- **Beats:** Hauler 10 shots 14.0 s (no return); Trooper (you 2 shots 2.8 s; it 25 shots 30.0 s); Mender 5 shots 7.0 s (no return); Hopper (you 4 shots 5.6 s; it 13 shots 15.6 s); Borer 6 shots 8.4 s (no return); Rider (you 2 shots 2.8 s; it 20 shots 18.0 s); Mole 8 shots 11.2 s (no return); Whisper 3 shots 4.2 s (no return).
- **Beaten by:** Bulwark (you 17 shots 23.8 s; it 8 shots 12.8 s); Petrel (you 10 shots 14.0 s; it 3 shots 10.8 s); Ox (you 15 shots 21.0 s; it 6 shots 7.8 s); Thrower (you 10 shots 14.0 s; it 3 shots 9.0 s).
- **Same price, whole armies:** against The Mandate's army 44 % of its worth left (range 15..66); against The Remnant's army 65 % of its worth left (range 57..74). Minus: the other army wins. From balance/arena.py, equal worth.
- **Computer player:** the front of every attack; holds at 3 tiles from a long unit's target and moves in on fast units.

### Lance (long, legs, 100 sand + 20 helium, 18 s, hp 56, sight 5, range 7, damage 21, reload 28, pace 11, made at foundry, needs lattice)
- **World:** a long-barrelled gun on legs that hits from far away at what others can see.
- **Fight:** outranges everything it can see itself (range 7, sight 4). Needs a watcher, relay or other unit to see the target.
- **Pictures:** move a: legs forward; move b: legs back, barrel level; shoot: barrel raised, flash at the tip.
- **States:** idle; going (11 ticks a tile); shooting (28 ticks a shot); wreck.
- **Beats:** Hauler 8 shots 22.4 s (no return); Mender 4 shots 11.2 s (no return); Borer 5 shots 14.0 s (no return); Mole 6 shots 16.8 s (no return); Whisper 2 shots 5.6 s (no return).
- **Beaten by:** Trooper (you 4 shots 11.2 s; it 6 shots 7.2 s); Bulwark (you 6 shots 16.8 s; it 7 shots 11.2 s); Petrel (you 4 shots 11.2 s; it 2 shots 7.2 s); Hopper (you 7 shots 19.6 s; it 3 shots 3.6 s); Rider (you 5 shots 14.0 s; it 5 shots 4.5 s); Ox (you 5 shots 14.0 s; it 6 shots 7.8 s); Thrower (you 4 shots 11.2 s; it 3 shots 9.0 s).
- **Same price, whole armies:** against The Mandate's army -70 % of its worth left (range -80..-61); against The Remnant's army -76 % of its worth left (range -79..-72). Minus: the other army wins. From balance/arena.py, equal worth.
- **Computer player:** stays behind a stilt and a watcher; fires only at targets the watcher sees; never walks into a fast unit's reach.

### Watcher (support, hover, 40 sand, 8 s, hp 24, sight 9, pace 4, made at hive)
- **World:** a slow eye on a hover frame; it sees what hides.
- **Fight:** no weapon. Its sight (9) is the side's eyes for long units.
- **Pictures:** move a: eye lid open; move b: lid half open; work: eye open with light rays.
- **States:** idle; going (4 ticks a tile); watching (always on, no ticks).
- **Special:** sees units that hide (ambushing units, moles below ground, mines) within 5 tiles.
- **Beats:** none (no weapon).
- **Beaten by:** Trooper 4 shots 4.8 s (no return); Bulwark 2 shots 3.2 s (no return); Petrel 1 shot 3.6 s (no return); Hopper 2 shots 2.4 s (no return); Rider 3 shots 2.7 s (no return); Ox 1 shot 1.3 s (no return); Thrower 1 shot 3.0 s (no return).
- **Computer player:** sends one with each long group and one toward any sand field with enemy motion.

### Relay (support, legs, 80 sand + 15 helium, 14 s, hp 80, sight 5, pace 8, made at foundry, needs lattice)
- **World:** a tall mast on legs that carries the signal to where the cores and masts cannot reach.
- **Fight:** no weapon.
- **Pictures:** move a: legs forward; move b: legs back; work: a light on top flashes at 2 ticks on, 8 ticks off.
- **States:** idle; going (8 ticks a tile); carrying (no ticks; signal 6 tiles from its tile).
- **Special:** carries the signal, 6 tiles.
- **Beats:** none (no weapon).
- **Beaten by:** Trooper 12 shots 14.4 s (no return); Bulwark 4 shots 6.4 s (no return); Petrel 3 shots 10.8 s (no return); Hopper 5 shots 6.0 s (no return); Rider 8 shots 7.2 s (no return); Ox 4 shots 5.2 s (no return); Thrower 4 shots 12.0 s (no return).
- **Computer player:** places one relay at the edge of the army's signal to take a long group forward; leaves it behind when the group moves away.

## 3. Mandate units

### Hauler (collector, wheels, 150 sand, 18 s, pack 1, hp 160, sight 4, pace 9, carries 56, made at bay)
- **World:** a slow truck that carries dark sand to the refinery. Each one is a loss that hurts.
- **Fight:** no weapon. The Mandate's most wanted target.
- **Pictures:** move a: wheels turned forward; move b: wheels turned back, dust low; work: the bed tilts and sand runs out.
- **States:** idle at refinery; going (9 ticks a tile); loading (1 tick a sand, 56 ticks for a full load); going home (9 ticks a tile); unloading at refinery (4 sand per 5 ticks, 70 ticks for 56); wreck (leaves a crew, see Crew in 1 and Q11).
- **Special:** carries 56; on dark sand a load gives 14 helium.
- **Odd cases:** refinery destroyed: haulers go to the nearest own refinery; with none, they stop with their load. Load is lost if the hauler dies (prop. Q11).
- **Beats:** none (no weapon).
- **Beaten by:** Spark 23 shots 18.4 s (no return); Stilt 10 shots 14.0 s (no return); Lance 8 shots 22.4 s (no return); Rider 16 shots 14.4 s (no return); Ox 7 shots 9.1 s (no return); Thrower 7 shots 21.0 s (no return).
- **Computer player:** runs 2 haulers per field, one field at a time; keeps them close to the refinery when a Quorum group is seen within 8 tiles.

### Trooper (fast, legs, 50 sand, 7 s, pack 1, hp 45, sight 5, range 3, damage 6, reload 12, pace 6, made at barracks)
- **World:** a man in a suit, bolted into a helmet, with a rifle. The only unit that is a person.
- **Fight:** fast; cheap; the first to die in the open.
- **Pictures:** move a: left leg forward, rifle low; move b: right leg forward; shoot: rifle raised, flash at the muzzle.
- **States:** idle; going (6 ticks a tile); shooting (12 ticks a shot); breaking a boulder (see Special); boarding a hopper; wreck (none: a trooper dies).
- **Special:** breaks boulders at double pace: one blow every 6 ticks; 7 blows break a boulder (no hit points in the core: 42 ticks) (prop. Q12). Can be a hopper's passenger (2 max). Whisper cannot take a trooper.
- **Beats:** Mote 3 shots 3.6 s (no return); Lance (you 6 shots 7.2 s; it 4 shots 11.2 s); Watcher 4 shots 4.8 s (no return); Relay 12 shots 14.4 s (no return); Borer 13 shots 15.6 s (no return); Thrower (you 7 shots 8.4 s; it 3 shots 9.0 s); Mole 18 shots 21.6 s (no return); Whisper 6 shots 7.2 s (no return).
- **Beaten by:** Stilt (you 25 shots 30.0 s; it 2 shots 2.8 s); Rider (you 9 shots 10.8 s; it 6 shots 5.4 s); Ox (you 43 shots 51.6 s; it 2 shots 2.6 s).
- **Even:** Spark (7.2 s each).
- **Same price, whole armies:** against The Quorum's army -32 % of its worth left (range -46..-4); against The Remnant's army 5 % of its worth left (range -1..17). Minus: the other army wins. From balance/arena.py, equal worth.
- **Computer player:** clears boulders on the way to a field with the first two troopers; keeps the rest near a Vehicle Bay or Pad.

### Bulwark (heavy, wheels, 170 sand, 20 s, pack 1, hp 200, sight 5, range 4, damage 20, reload 16, pace 9, made at bay)
- **World:** a square armoured truck with a turret; the Mandate's line.
- **Fight:** heavy; beats fast units; beaten only by Remnant Ox.
- **Pictures:** move a: wheels turned forward; move b: wheels turned, suspension low; shoot: turret turned, barrel flash.
- **States:** idle; going (9 ticks a tile); shooting (16 ticks a shot); wreck (leaves a crew: a trooper with 15 hp; see 1 and Q11).
- **Beats:** Mote 1 shot 1.6 s (no return); Spark (you 2 shots 3.2 s; it 67 shots 53.6 s); Stilt (you 8 shots 12.8 s; it 17 shots 23.8 s); Lance (you 7 shots 11.2 s; it 6 shots 16.8 s); Watcher 2 shots 3.2 s (no return); Relay 4 shots 6.4 s (no return); Borer 5 shots 8.0 s (no return); Rider (you 2 shots 3.2 s; it 40 shots 36.0 s); Thrower (you 9 shots 14.4 s; it 5 shots 15.0 s); Mole 6 shots 9.6 s (no return); Whisper 2 shots 3.2 s (no return).
- **Beaten by:** Ox (you 13 shots 20.8 s; it 12 shots 15.6 s).
- **Same price, whole armies:** against The Quorum's army 74 % of its worth left (range 63..86); against The Remnant's army 78 % of its worth left (range 75..82). Minus: the other army wins. From balance/arena.py, equal worth.
- **Computer player:** the anchor of a Mandate attack; stands between the haulers and the Quorum's fast units.

### Petrel (long, wheels, 140 sand + 25 helium, 22 s, pack 1, hp 70, sight 5, range 8, damage 28, reload 36, pace 10, made at bay, needs pad)
- **World:** a long gun on wheels that throws from far away.
- **Fight:** outranges; blind without a spotter (sight 4, range 8).
- **Pictures:** move a: wheels forward; move b: wheels back, tube lowered; shoot: tube raised, long flash.
- **States:** idle; going (10 ticks a tile); shooting (36 ticks a shot); wreck (crew as in 1).
- **Beats:** Mote 1 shot 3.6 s (no return); Stilt (you 3 shots 10.8 s; it 10 shots 14.0 s); Lance (you 2 shots 7.2 s; it 4 shots 11.2 s); Watcher 1 shot 3.6 s (no return); Relay 3 shots 10.8 s (no return); Borer 4 shots 14.4 s (no return); Mole 5 shots 18.0 s (no return); Whisper 2 shots 7.2 s (no return).
- **Beaten by:** Spark (you 3 shots 10.8 s; it 9 shots 7.2 s); Rider (you 4 shots 14.4 s; it 6 shots 5.4 s); Ox (you 4 shots 14.4 s; it 7 shots 9.1 s); Thrower (you 3 shots 10.8 s; it 3 shots 9.0 s).
- **Same price, whole armies:** against The Quorum's army -80 % of its worth left (range -84..-77); against The Remnant's army -80 % of its worth left (range -80..-80). Minus: the other army wins. From balance/arena.py, equal worth.
- **Computer player:** keeps 2 petrels behind a bulwark, at 8 tiles from the nearest Quorum unit it can see.

### Mender (support, wheels, 90 sand, 14 s, pack 1, hp 80, sight 4, range 1, reload 10, pace 7, made at bay)
- **World:** a repair truck with a long arm and a lamp.
- **Fight:** no real weapon. Keeps the line standing.
- **Pictures:** move a: wheels forward; move b: wheels back; work: arm reaching forward, lamp on.
- **States:** idle; going (7 ticks a tile); mending (every 10 ticks, one neighbour); wreck (crew as in 1).
- **Special:** gives 4 hp every 10 ticks to a neighbour within 1 tile: the own unit with the lowest hp that is hurt, never above its maximum (prop. Q21). Not buildings.
- **Beats:** none (no weapon).
- **Beaten by:** Spark 14 shots 11.2 s (no return); Stilt 5 shots 7.0 s (no return); Lance 4 shots 11.2 s (no return); Rider 8 shots 7.2 s (no return); Ox 4 shots 5.2 s (no return); Thrower 4 shots 12.0 s (no return).
- **Computer player:** stays one tile behind the bulwarks; moves to the most hurt neighbour as the first thing in a fight.

### Hopper (fast, hop, 130 sand + 30 helium, 22 s, pack 1, hp 90, sight 6, range 3, damage 14, reload 12, pace 3, made at bay, needs pad)
- **World:** a landing frame on rockets that carries two troopers in and out of a fight.
- **Fight:** fast; short reach; flies over boulders and crater rims; after each landing it is a ground unit while it rests (8 s on the ground, 3 s at a pad).
- **Pictures:** move a (in flight): legs folded, two flames; move b (landed or landing): legs down, flames off; shoot: a shell fired down, puff under.
- **States:** landed (ground unit, fires); taking off (10 ticks); flying (3 ticks a tile, no time limit; it is sent more than 3 tiles and flies only when rested); landing (10 ticks); resting on the ground (80 ticks, the 8 s of the roster), or a shorter rest while its side holds any pad (the roster says 3 s at the pad; Q8).
- **Special:** carries 2 troopers: troopers within 1 tile walk in when it is landed (prop. Q9), come out at the place it lands. Flight is over boulders and rims.
- **Odd cases:** the core has no fuel limit, so a hopper never lands out of fuel (Q10 closed). Killed with troopers aboard: they come out at its tile with their own hp.
- **Beats:** Mote 2 shots 2.4 s (no return); Spark (you 3 shots 3.6 s; it 18 shots 14.4 s); Lance (you 3 shots 3.6 s; it 7 shots 19.6 s); Watcher 2 shots 2.4 s (no return); Relay 5 shots 6.0 s (no return); Borer 6 shots 7.2 s (no return); Rider (you 4 shots 4.8 s; it 12 shots 10.8 s); Thrower (you 4 shots 4.8 s; it 6 shots 18.0 s); Mole 8 shots 9.6 s (no return); Whisper 3 shots 3.6 s (no return).
- **Beaten by:** Stilt (you 13 shots 15.6 s; it 4 shots 5.6 s); Ox (you 22 shots 26.4 s; it 3 shots 3.9 s).
- **Same price, whole armies:** against The Quorum's army -61 % of its worth left (range -72..-54); against The Remnant's army -56 % of its worth left (range -66..-47). Minus: the other army wins. From balance/arena.py, equal worth.
- **Computer player:** flies a pair from the pad onto a Quorum long group; never lands over a boulder with less than 40 ticks of flight left.

## 4. Remnant units

### Borer (collector, wheels, 100 sand, 18 s, pack 1, hp 100, sight 3, pace 12, made at minehead)
- **World:** a drill on wheels that digs in under a field and sends the sand home through the ground.
- **Fight:** none. It can be shot whether it is dug in or not (prop. Q27).
- **Pictures:** move a: chains turning; move b: chains turned the other way, dust low; work (dug in): a mound of loose sand with a drill head pushing up.
- **States:** idle at the minehead; going (12 ticks a tile); digging in (60 ticks, before it is dug in); dug in (1 sand every 8 ticks); coming up (60 ticks, when its field is empty); going to the next field (12 ticks a tile); wreck.
- **Special:** dug in: 1 sand every 8 ticks from the nearest tile within 2 that still holds sand (ties: the upper row first). It does not need a line to the minehead: sand goes home through the ground, whatever stands between (the core has no shaft check; Q16). Field: 25 tiles x 60 sand = 1 500 sand at most.
- **Odd cases:** field empty: it comes up (60 ticks) and drives to the nearest sand field. Killed while dug in: the tiles stay; nothing else happens.
- **Beats:** none (no weapon).
- **Beaten by:** Spark 15 shots 12.0 s (no return); Stilt 6 shots 8.4 s (no return); Lance 5 shots 14.0 s (no return); Trooper 13 shots 15.6 s (no return); Bulwark 5 shots 8.0 s (no return); Petrel 4 shots 14.4 s (no return); Hopper 6 shots 7.2 s (no return).
- **Computer player:** puts one borer on each dark field first, then on plain sand; keeps 2 borers near the minehead when a Mandate hopper or hauler is seen.

### Rider (fast, wheels, 60 sand, 7 s, pack 1, hp 53, sight 6, range 2, damage 8, reload 9, pace 4, made at burrow)
- **World:** a fast raider on a light frame that leaves mines behind it.
- **Fight:** fast; short reach; mines in the path.
- **Pictures:** move a: wheels forward; move b: wheels back, dust low; shoot: short flash at the muzzle; laying a mine: arm down to the sand.
- **States:** idle; going (4 ticks a tile); shooting (9 ticks a shot, range 2); laying a mine (10 ticks); wreck.
- **Special:** carries up to 2 mines. It lays one on the tile it stands on when ordered (10 ticks). A mine does 30 flat to the first non-hovering unit that steps on it, then is gone (prop. Q14). A watcher within 5 tiles shows a mine.
- **Beats:** Mote 2 shots 1.8 s (no return); Spark (you 5 shots 4.5 s; it 11 shots 8.8 s); Lance (you 5 shots 4.5 s; it 5 shots 14.0 s); Watcher 3 shots 2.7 s (no return); Relay 8 shots 7.2 s (no return); Hauler 16 shots 14.4 s (no return); Trooper (you 6 shots 5.4 s; it 9 shots 10.8 s); Petrel (you 6 shots 5.4 s; it 4 shots 14.4 s); Mender 8 shots 7.2 s (no return).
- **Beaten by:** Stilt (you 20 shots 18.0 s; it 2 shots 2.8 s); Bulwark (you 40 shots 36.0 s; it 2 shots 3.2 s); Hopper (you 12 shots 10.8 s; it 4 shots 4.8 s).
- **Same price, whole armies:** against The Quorum's army -21 % of its worth left (range -47..33); against The Mandate's army 11 % of its worth left (range -6..31). Minus: the other army wins. From balance/arena.py, equal worth.
- **Computer player:** lays its 2 mines on the road a Mandate hauler takes; runs in with the group when a Mandate heavy has stopped.

### Ox (heavy, legs, 120 sand, 16 s, pack 1, hp 170, sight 4, range 1, damage 26, reload 13, pace 10, made at yard)
- **World:** a heavy frame on legs with a hammer arm; it stands its ground.
- **Fight:** heavy; melee (range 1); beats the Mandate's bulwark and the Quorum's fast units.
- **Pictures:** move a: legs forward; move b: legs back, body low; shoot: arm down, dust puff at the blow.
- **States:** idle; going (10 ticks a tile); shooting (13 ticks a shot); breaking a boulder (one blow; the core wakes 6 ticks after it, Q12); wreck.
- **Special:** breaks a boulder in one blow: a blow on a boulder breaks it at once, whatever its hp (prop. Q12). Leaves 30 sand at the boulder's tile for the Remnant (prop. Q12).
- **Beats:** Mote 1 shot 1.3 s (no return); Spark (you 1 shot 1.3 s; it 57 shots 45.6 s); Stilt (you 6 shots 7.8 s; it 15 shots 21.0 s); Lance (you 6 shots 7.8 s; it 5 shots 14.0 s); Watcher 1 shot 1.3 s (no return); Relay 4 shots 5.2 s (no return); Hauler 7 shots 9.1 s (no return); Trooper (you 2 shots 2.6 s; it 43 shots 51.6 s); Bulwark (you 12 shots 15.6 s; it 13 shots 20.8 s); Petrel (you 7 shots 9.1 s; it 4 shots 14.4 s); Mender 4 shots 5.2 s (no return); Hopper (you 3 shots 3.9 s; it 22 shots 26.4 s).
- **Beaten by:** none.
- **Same price, whole armies:** against The Quorum's army 61 % of its worth left (range 46..75); against The Mandate's army 29 % of its worth left (range 29..30). Minus: the other army wins. From balance/arena.py, equal worth.
- **Computer player:** the first unit into any Mandate line; it breaks the boulders on the way to the field.

### Thrower (long, wheels, 120 sand + 10 helium, 18 s, pack 1, hp 70, sight 5, range 7, damage 25, reload 30, pace 10, made at yard, needs den)
- **World:** a catapult on wheels that throws rocks in an arc.
- **Fight:** outranges what it can see (range 7, sight 4); needs a spotter.
- **Pictures:** move a: wheels forward; move b: wheels back, arm low; shoot: arm up, a rock in arc (2 frames).
- **States:** idle; going (10 ticks a tile); shooting (30 ticks a shot); wreck.
- **Beats:** Mote 1 shot 3.0 s (no return); Stilt (you 3 shots 9.0 s; it 10 shots 14.0 s); Lance (you 3 shots 9.0 s; it 4 shots 11.2 s); Watcher 1 shot 3.0 s (no return); Relay 4 shots 12.0 s (no return); Hauler 7 shots 21.0 s (no return); Petrel (you 3 shots 9.0 s; it 3 shots 10.8 s); Mender 4 shots 12.0 s (no return).
- **Beaten by:** Spark (you 3 shots 9.0 s; it 9 shots 7.2 s); Trooper (you 3 shots 9.0 s; it 7 shots 8.4 s); Bulwark (you 5 shots 15.0 s; it 9 shots 14.4 s); Hopper (you 6 shots 18.0 s; it 4 shots 4.8 s).
- **Same price, whole armies:** against The Quorum's army -71 % of its worth left (range -77..-66); against The Mandate's army -33 % of its worth left (range -44..-22). Minus: the other army wins. From balance/arena.py, equal worth.
- **Computer player:** keeps 2 throwers behind an ox, and throws at the nearest Quorum unit its side sees.

### Mole (support, dig, 120 sand + 20 helium, 20 s, pack 1, hp 120, sight 2, pace 10, made at den, needs den)
- **World:** a heavy digger that goes under everything and opens a hole for the others.
- **Fight:** no weapon above ground. Coming up hurts those beside it.
- **Pictures:** move a (above): body low, claws front; move b (above): body low, claws back; work (underground): a ring of dust rising at its tile; coming up: the ground splits, a ring of 20 dust puffs.
- **States:** idle above; digging (10 ticks a tile, underground, cannot be fired on); coming up (20 ticks, ring of damage); idle again; wreck.
- **Special:** goes under everything. Takes up to 2 riders, oxen or throwers within 1 tile along when it digs (the core's list; Q17). Coming up does 20 to units within 1 tile and 20 to buildings whose tile touches it (role `building`, prop. Q13). The hole closes behind them.
- **Odd cases:** a building stands over the place it comes up: that building takes the 20; the mole comes up on the nearest free tile. The 2 passengers come up with it. Killed underground: the passengers come up at its tile, with their own hp.
- **Beats:** none (no weapon).
- **Beaten by:** Spark 20 shots 16.0 s (no return); Stilt 8 shots 11.2 s (no return); Lance 6 shots 16.8 s (no return); Trooper 18 shots 21.6 s (no return); Bulwark 6 shots 9.6 s (no return); Petrel 5 shots 18.0 s (no return); Hopper 8 shots 9.6 s (no return).
- **Computer player:** digs under a Quorum mast or hive, brings 2 units along, and comes up beside a Quorum group that is busy with an ox.

### Whisper (support, legs, 80 sand + 30 helium, 20 s, pack 1, hp 40, sight 5, range 3, reload 40, pace 7, made at den, needs den)
- **World:** a thin walker with a ring of lamps that talks into machines until they turn.
- **Fight:** no weapon. Takes machines over.
- **Pictures:** move a: legs forward; move b: legs back; work: ring of lamps pulsing on each 10 ticks.
- **States:** idle; going (7 ticks a tile); taking over (40 ticks, stays still); turned (done; no ticks); wreck.
- **Special:** takes over a machine (not a trooper, not a building) that is below half hp, within 3 tiles, in 40 ticks of standing still (prop. Q18). The taken unit keeps its hp and wears the Remnant's stripe. Any load it carries is paid into the Remnant bank at once (Q22).
- **Odd cases:** target goes above half hp, or the whisper moves, before 40 ticks: the take-over starts again. Whisper dies: nothing. Target dies: nothing.
- **Beats:** none (no weapon).
- **Beaten by:** Spark 7 shots 5.6 s (no return); Stilt 3 shots 4.2 s (no return); Lance 2 shots 5.6 s (no return); Trooper 6 shots 7.2 s (no return); Bulwark 2 shots 3.2 s (no return); Petrel 2 shots 7.2 s (no return); Hopper 3 shots 3.6 s (no return).
- **Computer player:** moves in behind a damaged stilt or lance; takes a hauler when one is loaded and hurt.

## 5. Buildings

### General rules
- **Four steps of being built.** Pictures 1 to 4 each take a quarter of the `seconds`: 1 foundation (0 %), 2 frame (25 %), 3 walls and crane (50 %), 4 nearly done (75 %); 5 done at 100 %. The full cost is paid when the building is placed. A building under construction does not work (no power, no production).
- **Power short.** See 1: production runs at half pace and a turret's reload is doubled; pad healing, sand scraping (main building, landing, minehead) and the big weapons' charge stop (Q31). Petals, shafts and the kettle are not changed by a shortage; their power stays as given.
- **Damaged.** Below half `hp`: picture 7 (smoke), and nothing else changes (prop. Q23).
- **Falls.** At 0 hp: picture 8 (rubble). The rubble does not block: when a building falls its tiles are free again, for ground units and hover alike, and the ground keeps its kind (a dust tile stays buildable). The building's job ends (see each one).
- **Placement.** Quorum: inside the signal of a core, mast or relay of its own (prop. Q24). Mandate: within 6 tiles of any own building (landing rule). Remnant: within 5 tiles of any shaft (minehead counts as a shaft).

### Quorum buildings (8)

| Building | Does | Cost (sand + He) | Seconds (quarter) | Power | hp | Falls / odd cases |
|---|---|---|---|---|---|---|
| core | main building; signal 10; keeps 400 sand | 500 | 60 (15) | +20 always | 250 | side loses its signal centre; units outside the signal of any mast or relay slow to two thirds |
| mast | signal 8; building allowed in signal | 50 | 8 (2) | -2 | 60 | signal 8 is gone; the other signals stay |
| petals | solar, power 24 by day, 0 in shadow | 80 | 12 (3) | +24 (day) | 70 | no power from it; the sight 2 is gone |
| hive | makes mote, watcher; keeps 4 motes; comes with 2 motes | 150 | 18 (4.5) | -8 | 120 | motes: Q19; no more motes or watchers |
| foundry | makes stilt, spark; needs hive | 200 | 24 (6) | -10 | 180 | stilt, spark, lattice, thorn stop |
| lattice | makes lance, relay; needs foundry | 180 + 20 He | 26 (6.5) | -14 | 120 | lance, relay stop; glass stops |
| thorn | turret: range 5, damage 12, reload 10; needs foundry | 80 | 12 (3) | -4 | 110 | no fire |
| glass | Burning Glass: every 180 s, 160 damage over 4 s on 3 x 3 tiles, sun to sun; needs lattice | 500 + 120 He | 60 (15) | -30 | 160 | charge lost (Q15) |

### Mandate buildings (8)

| Building | Does | Cost (sand + He) | Seconds (quarter) | Power | hp | Falls / odd cases |
|---|---|---|---|---|---|---|
| landing | main building; keeps 400 sand; placement within 6 tiles of any own building | 500 | 60 (15) | +20 always | 250 | placement rule ends (Q24); crews give sand back at a bay only |
| panels | solar, power 24 by day, 0 in shadow | 80 | 12 (3) | +24 (day) | 80 | no power from it |
| refinery | haulers unload 4 sand per 5 ticks (8 a second); comes with 1 hauler | 180 | 26 (6.5) | -10 | 200 | haulers go to another refinery or stop with their load |
| barracks | makes trooper; needs nothing | 100 | 14 (3.5) | -4 | 140 | no trooper; gatekeeper stops |
| bay | makes hauler, bulwark, mender; needs refinery | 220 | 26 (6.5) | -10 | 200 | no new vehicles; crew sand returns at a landing or bay (Q11) |
| pad | heals a hurt unit on it or beside it, 4 hp every 8 ticks (5 a second) for 1 sand per 4 hp; a landed hopper rests 3 s at it; needs bay | 160 + 20 He | 20 (5) | -8 | 130 | petrel, hopper, driver stop |
| gatekeeper | turret: range 5, damage 16, reload 14; needs barracks | 100 | 14 (3.5) | -4 | 150 | no fire |
| driver | Mass Driver: every 60 s for 100 sand, 90 damage on 2 x 2 tiles, anywhere; needs pad | 500 + 156 He | 60 (15) | -30 | 180 | charge lost (Q15) |

### Remnant buildings (8)

| Building | Does | Cost (sand + He) | Seconds (quarter) | Power | hp | Falls / odd cases |
|---|---|---|---|---|---|---|
| minehead | main building; is a shaft; makes borer; keeps 400 sand | 500 | 60 (15) | +20 always | 250 | shaft joins are kept by the other shafts; if none is left, units in the tunnels come up at the fallen minehead's tile |
| shaft | a tunnel mouth; all shafts joined; building allowed within 5 tiles of shafts | 70 | 10 (2.5) | 0 | 80 | joins lost; units in the tunnels come up at the nearest other shaft (Q16) |
| kettle | power 18 in the dark and day alike; helium use not in the core yet (Q6) | 100 | 14 (3.5) | +18 | 100 | no power from it |
| burrow | makes rider; needed by yard, nailer | 150 | 14 (3.5) | -4 | 130 | rider stops; yard and nailer stop |
| yard | makes ox, thrower (thrower also needs den); needs burrow | 200 | 24 (6) | -8 | 190 | ox stops; den stops |
| den | makes mole, whisper; needed by thrower and hammer; needs yard | 160 + 20 He | 22 (5.5) | -10 | 110 | mole, whisper stop |
| nailer | turret: range 4, damage 9, reload 6; needs burrow | 70 | 10 (2.5) | -2 | 100 | no fire |
| hammer | every 120 s: 120 damage to enemy buildings on a line of 8 tiles from any shaft; needs den | 480 + 120 He | 60 (15) | -20 | 170 | charge lost (Q15) |

## 6. The three sides

**Assumptions** for the minute-by-minute lines (estimates, not roster numbers; `balance/economy.py` has the real ones): a mote on a field 4 tiles from its hive brings 6 sand every 46 ticks (going 4 x 5, back 4 x 5, load 6 x 1; unloading left out, as before), about 80 a minute; a hauler on a field 4 tiles from the refinery brings 56 every 198 ticks (going and back 72, load 56, unload 70), about 170 a minute; a dug-in borer brings 1 every 8 ticks, 75 a minute. Start: 400 sand, 0 helium, the main building standing. Bank values are rounded to 10.

### 6.1 Quorum
- **Minute by minute**
  - 0:00 hive, 160 (bank 240); build 18 s.
  - 0:18 hive done: 2 motes come free; 2 more ordered, 80 (bank 160); out at 0:24 and 0:30.
  - 0:30 4 motes: about 310 a minute; bank about 220.
  - 1:00 petals, 80, and foundry, 200 (bank about 180). Petals give +24 by day from 1:12.
  - 1:24 foundry done: 2 sparks, 50 (pack of 2, 8 s); a stilt, 90, when the bank allows.
  - 2:00 motes on dark sand bring helium (1 per 4 sand: about 80 a minute from 4 motes). Lattice, 180 + 20 He. Power: use 32 (hive 8, foundry 10, lattice 14) against 44 by day and 20 in the band: a second petals outside the band is needed.
  - 3:00 relays for the front; glass when 120 He are in the bank. Income from 2:00 on is more than the early spend: spend, do not save.
- **Beginner:** keeps the 4 motes; puts the field on dark sand; builds the foundry at 1:00; sends the first sparks alone into the Mandate line.
- **Good player:** keeps the signal over the army (core, then mast and relay); fights inside the swarm (3 or more fighters on the tiles beside it); makes lances only with a watcher in the group; burns the enemy's buildings with the glass when they stand in the sun.
- **Against Mandate:**
  - Haulers first: 3 sparks kill a hauler in about 7 s (27 shots each, reload 8).
  - A mast between the core and the front keeps lances at full pace; outside signal they are at two thirds.
  - Lances stay away from bulwarks: a bulwark kills a lance in 11.2 s, and the lance needs 16.8 s back.
- **Against Remnant:**
  - Watchers with every group: moles, mines and ambushers are hidden without them; whispers take stilts and lances below half hp.
  - Oxen beat stilts (ox kills a stilt in 7.8 s; the stilt needs 22.4 s): keep stilts between the oxen and the lances; a lance kills an ox in 16.8 s from 7 tiles.
  - Take the den and yard early: mole, whisper, thrower and ox are made there. The hammer is the Remnant's only weapon against buildings from afar (120 on a line of 8).

### 6.2 Mandate
- **Minute by minute**
  - 0:00 refinery, 200 (bank 200); build 26 s; 1 hauler comes free at 0:26.
  - 0:26 hauler gathers: about 170 a minute.
  - 1:00 bank about 240: panels, 80 (done 1:12, +24 by day).
  - 2:00 bank about 320: vehicle bay, 220 (done 2:26; power 44 by day against 20 used).
  - 2:26 bank about 170: second hauler, 150, from the bay.
  - 3:00 barracks, 100 (troopers; power: 24 used against 20 in the band, so panels must lie outside it). Pad after bay when 20 He are in: helium comes only from dark-sand hauls (12 per load).
- **Beginner:** refinery, then panels before anything else that uses power; keeps the first hauler away from the fights; loses it anyway to a fast unit.
- **Good player:** keeps haulers behind bulwarks; uses petrels from 8 tiles with a trooper as the spotter; moves the army out of the band before a fight (the Quorum reloads in three quarters of the time there, the Mandate sees 2 tiles less); saves 100 sand for the driver at the right time.
- **Against Quorum:**
  - Petrels from 8 tiles: a petrel kills a spark in 7.2 s (even) and beats a lance (7.2 s to the lance's 11.2 s).
  - Bulwarks in front: a bulwark kills a spark in 1.6 s and a stilt in 12.8 s.
  - Hoppers into the back, 2 troopers each: kill motes and watchers in 2.4 s, lances in 3.6 s.
- **Against Remnant:**
  - Haulers away from riders' mines (a rider kills a hauler in 14.4 s) and from whispers (a loaded hauler taken below half hp pays its load to the Remnant).
  - Oxen beat bulwarks (ox kills one in 15.6 s; the bulwark needs 20.8 s), petrels and hoppers in a duel. Use range: an ox at pace 10 needs 8 s for 8 tiles, and a petrel fires 2 or 3 shots in that time.
  - The mass driver (90 a minute on 2 x 2 tiles) against the den and the minehead.

### 6.3 Remnant
- **Minute by minute**
  - 0:00 borer, 90 (bank 310); out at 0:14; dug in at about 0:20.
  - 0:14 second borer, 90 (bank 220); out at 0:28; dug in at about 0:34.
  - 1:00 bank about 260: burrow, 100 (done 1:14; power 20 - 4).
  - 2:00 bank about 310: yard, 200 (done 2:24; power 20 - 4 - 8 = 8 left).
  - 2:30 helium: 2 borers on dark sand bring about 37 a minute. Kettle, 100 (+18; no helium use yet).
  - 3:30 den, 160 + 20 He. Power: 20 - 4 - 8 - 10 = -2 without the kettle: half pace until the kettle is up.
- **Beginner:** two borers before anything; a burrow for riders; fights in the open with the first units and loses them.
- **Good player:** digs in where the field is big and dark; lays mines on the road a hauler takes; keeps the fight under ground with shafts (units come out at another shaft after 4 s plus 2 ticks a tile); takes a loaded hauler with a whisper.
- **Against Quorum:**
  - Shafts before the fight: the army leaves at one shaft and comes out at another.
  - Riders with mines on the lances' path (a mine does 30 to a stilt); riders kill a lance in 4.5 s (the lance needs 14.0 s).
  - Ambush: stand still for four looks, 8 ticks apart (about 3 s); seen only from 2 tiles, first shot +50 %; in the shadow the Quorum sees 1 tile less.
- **Against Mandate:**
  - Borers stay in the ground; haulers come to the field; riders wait on the road.
  - Oxen against bulwarks and against hoppers; throwers from 7 tiles kill a petrel in 9.0 s (the petrel needs 10.8 s).
  - Deep Hammer against the refinery and the bay: 120 on a line of 8 tiles from a shaft.

## 7. Tech trees

Quorum:
```
core                      mast   petals          (no need)
 |
hive ---- mote, watcher   (made here)
 |
foundry ---- stilt, spark (made here); thorn (turret)
 |
lattice ---- lance, relay (made here); glass (building)
```

Mandate:
```
landing                   panels                  (no need)
refinery ---- hauler (bay)
 |
bay ---- hauler, bulwark, mender (made here)
 |
pad ---- petrel, hopper (made here); driver (building)
barracks ---- trooper (made here); gatekeeper (turret)
```

Remnant:
```
minehead ---- borer (made here)
shaft, kettle                                      (no need)
burrow ---- rider (made here); nailer (turret)
 |
yard ---- ox (made here); thrower (made here, needs den)
 |
den ---- mole, whisper (made here); hammer (building)
```

## 8. Open questions (Q) and proposals

- **Q1 Distance.** Closed: movement and placement use the larger of the steps across and down; range is a circle (`dx*dx + dy*dy <= r*r + r`); sight and signal are cell discs, as built (section 1).
- **Q2 Hover sharing.** Closed: no. The core keeps one occupant per tile for every unit, hover included (`m_occ`, `move.c`). Section 1.
- **Q3 Vision.** GAME says long units need somebody else's eyes but does not say whose. Proposal: the side's union of sight (see 1).
- **Q4 Start and "keeps 400".** The core costs 500 and the start sand is 400, so the main building must start standing. "Keeps 400 sand" is read as: the main building starts with 400 in its store, no cap. Proposal: confirm.
- **Q5 Power short.** Which things charge at half pace? Proposal: production and turrets and the three big weapons; not construction, sight or signal. As built, the big weapons' charge, pad healing and sand scraping stop under shortage instead (see Q31).
- **Q6 Solar and kettle.** Solar gives only outside the band. The core does not burn helium for the kettle: it makes 18 at any light, always. Still open, the roster has no rate. Proposal: 1 helium every 20 ticks; with 0 helium the kettle gives 0. The minehead's +20 is always on (the roster does not say it is solar).
- **Q7 Quorum building placement.** Built: every Quorum building except the core needs signal (`work.c` 497-498).
- **Q8 Hopper fuel.** Open: GAME says 8 s on the ground without fuel; the roster's pad says 3 s refuel. The core shortens the rest when its side holds any pad (`fight.c` 322-324), not only at the pad. Which is meant? Proposal: 80 ticks ground wait without a pad, 30 ticks at a pad.
- **Q9 Hopper boarding.** Proposal: troopers within 1 tile walk in when it is landed; 2 at most; they leave where it lands.
- **Q10 Hopper out of fuel over a boulder.** Proposal: it lands on the nearest free tile in 10 ticks, with no damage.
- **Q11 Crew and load.** Which vehicles leave a crew: the five Mandate vehicles named in 1 (not the trooper). A hauler's load is lost when it dies (proposal); the crew gives sand back at a landing or bay.
- **Q12 Boulders.** Trooper: 12 per blow on a boulder, 7 blows. Ox: a blow breaks a boulder at once (the roster's "one blow" cannot hold with 26 damage against 80 hp). Open: the core wakes the ox 6 ticks after a blow (`blow()`, `fight.c` 131-148); the page's 14 ticks is not in the core. Boulder takes damage as role `building`. Broken boulder: 30 sand left on the ground (as GAME.md says).
- **Q13 Building damage by role.** Boulders, mole surfacing and mines are not in the versus table. Proposal: boulders and building targets as role `building` (100 %) unless the roster says flat.
- **Q14 Mines.** Proposal: 30 flat (no `versus`) to the first non-hovering unit on the tile; a watcher within 5 tiles shows the mine; a mine is never laid on a building.
- **Q15 Flat specials.** Burning Glass, Mass Driver and Deep Hammer damage is flat: no `versus`. Glass: 160 to every unit and building on the 3 x 3, centre on the target; the glass tile and target tile must be in the sun. Driver fires in shadow too. Deep Hammer hits enemy buildings only: GAME's "not units that hover" reads as leftover; the roster says buildings. Deep Hammer's line: from any shaft, one of the 4 directions, 8 tiles.
- **Q16 Shafts.** Open: the core's borer delivers sand with no shaft check (`work.c` 326-349). The proposal was to stop until a shaft is up. Which is meant? Units in the tunnels come up at the nearest other shaft; with none, at the fallen tile.
- **Q17 Mole passengers.** Open: the core takes riders, oxen and throwers (kinds 13 to 15, `take_along`, `move.c` 247-256), up to 2 within 1 tile, nearest first. Borers, whispers and moles are not taken. The proposal said "Remnant ground units", which would include borers. Which is meant?
- **Q18 Wrecks and take-over.** Open: the core removes a dead unit at once and has no 300-tick wreck timer (wreck pictures are drawn by the view). Whisper: the core checks the target's hp at the end of 40 ticks of standing still (six looks, 8 ticks apart, `whisper()`, `fight.c` 90-128).
- **Q19 Hive lost.** Motes keep the load and go to the nearest own hive or core in signal; with none they stop.
- **Q20 Veteran healing.** After 5 kills, 1 hp every 16 ticks (built in `see.c`; the proposal of 20 is dropped).
- **Q21 Mender.** Heals only units; the lowest hurt neighbour in range 1 first.
- **Q22 Loaded hauler taken.** Built: any load of a machine taken by a whisper goes into the Remnant bank at once (`fight.c`, whisper).
- **Q23 Damaged picture.** Picture 7 below half hp (proposal). No other effect.
- **Q24 Quorum and Mandate placement.** Quorum: inside own signal (see Q7). Mandate: 6 tiles from own building as in the roster.
- **Q25 Versus table.** No `collector` attacker row (collectors do not fight; fine) and the `support` attacker's 40 against buildings is never used (no support unit deals damage). Proposal: keep both; no change.
- **Q26 Economy.** With 4 motes the Quorum income (about 310 a minute) is about 3 times what a Mandate or Remnant opening gets early. Proposal: economy lane to check `balance/economy.py` before the trial.
- **Q27 Borer targets.** Can a dug-in borer be shot? Proposal: yes, always; it is a unit on its tile like any other.
- **Q28 Remnant sight in the band.** Built: units and buildings of every side, Remnant included, see 1 tile less in the band (Mandate 2 less); not below 1 (`see.c`). Closed.
- **Q29 Burning Glass timing.** Open: the roster says "160 damage over 4 s". The core aims for 4 s (10 acts) and then deals the 160 at once on the 3 x 3 (`nox_fire` and `bld_act`, `work.c` 645-665). Which is meant? This page keeps the roster's wording until the owner decides.
- **Q30 Placement.** Open: the core lets the Mandate and the Remnant build within 6 tiles of any own building, shafts included (`work.c` 503, NEAR_BASE 6); the roster says the Remnant within 5 tiles of a shaft. The 6-tile rule is for Mandate and Remnant buildings; Quorum non-core buildings are checked for signal only (`work.c` 497-498), not for the 6-tile rule. Which is meant for the Remnant (5 or 6)?
- **Q31 Pad healing, sand scraping and big-weapon charge under shortage.** Open: `bld_act` (`work.c` 251) returns on every other of a building's turns while power is short (`g_lack` and `g_now & 4`). The pad healing, the sand scraping (`(g_now & 0x1C) == 4`) and the charge of Glass, Driver and Hammer (`if (g_now & 4)`, `work.c` 271-279) need those same ticks, so while short they never run: pad healing stops, the main building, landing and minehead stop scraping sand, and the three big weapons stop charging. Production runs at half pace (`work.c` 251-266) and a turret's reload doubles (`fight.c` 436-438). The comment at `work.c` 251 says "half the pace". Which is meant: stop, as built, or half pace for these? Proposal: half pace, as the comment says; it is not changed here.

## 9. Checks

Ids: all 18 units and 24 buildings of `rules/roster.toml` are named in this page by their id (checked on 29 December 2026 with a search of the page for each id). The duel lines and the same-price lines are written by `python tools/duels.py` from the roster and `[versus]`.

## 10. Built since, and the proposals as first written

**Built since (28 December 2026):** tunnels, the mole, ambush, the whisper, mines, the hopper, the Deep Hammer and breaking boulders. How they work in the game is in `core/README.md`, "Rules as built"; where a number below differs, that page is right. Still open: boulders that block the view, the kettle's helium.

The proposals as they were written, for the record. Bytes: new state per unit or building; "reuse" means a field that the kind does not use. "Event" means a wake time, a tile step or a player's order: no loop over all units in a tick. Tick numbers are whole ticks.

| Rule | Who | State | Exact proposal | C64 cost |
|---|---|---|---|---|
| Tunnels between shafts | shafts (minehead too); Remnant units | reuse: u_job = IN_TUNNEL, u_home = exit shaft, u_wake = arrival | Walk to a tile beside a shaft. Climb in 20 ticks. Underground 2 ticks a tile (tile distance, Q1). Climb out 20 ticks, on the nearest free tile beside the exit shaft (rings 1 to 3). Trip = 40 + 2 x distance. If a shaft falls, units inside come up at the nearest other shaft, else at the lost tile (Q16). | event: one wake per trip; a unit loop only when a shaft falls |
| Mole digging | mole, 2 passengers | mole: u_job = DIG, u_tx/u_ty = tile; passengers: u_home, u_shot; new mode UNDER (not targetable) | Dig 10 ticks a tile. Takes up to 2 Remnant ground units within 1 tile that are idle or going, nearest first (Q17); not whispers, not moles. Coming up: 20 ticks, then 20 flat to units within 1 tile and to buildings whose tile touches it (Q13). Units come up with it on the nearest free tile (rings 1 to 3). | event: one wake per tile; 9 tile reads and 8 building reads at coming up |
| Ambush | Remnant ground units | 1 byte u_stop (tick it stopped; 80 bytes for 80 units); bit 0x80 of u_job = first shot due | Hidden after four looks while standing (about 3 s, 8 ticks apart; the core counts `u_dark` to 4): seen only from 2 tiles; a Quorum watcher within 5 tiles shows it. First shot: eff x 3 / 2, rounded down. A move clears the stop and the hiding. | checked only when a target is searched (3 a tick) |
| Whisper take-over | whisper; machines (not troopers, not buildings) | u_tgt, u_wake; per unit a side byte u_side (80 bytes), because a unit's side is its number range and a 3-side game needs the change | Target: hp x 2 < max, within 3 tiles. Whisper stands still 40 ticks (u_wake). At the end, if the target is still below half, still within 3, and the whisper did not move: side becomes Remnant, hp and load stay. A loaded hauler pays its load into the Remnant bank at once (Q22). Otherwise the 40 ticks start again. | event: one wake per take-over |
| Mines | rider (2 mines); tiles | reuse: u_job = mines left (2); tile: bit 0x08 of m_ground (bits 3 to 5 are unused) | Lay on the own tile in 10 ticks, not on a building. A non-hovering unit that steps on a tile with 0x08 takes 30 flat (no versus, Q14); bit cleared. A Quorum watcher within 5 tiles shows the mine; checked when a watcher enters a new cell. | one bit test per unit step |
| Hopper flight | hopper, 2 troopers | u_shot = take-off tick (no shot in flight), u_wake = next step, u_tx/u_ty = landing tile, u_job = passengers (0 to 2); carried troopers off the map | Take off 10 ticks. Flight 3 ticks a tile over boulders and rims (only the map edge stops it). The core has no fuel limit, so no landing out of fuel (Q10 closed). Landed with troopers within 1 tile: they walk in (Q9). After a landing it rests 10 looks of 8 ticks, 3 ticks off per look at a pad (about 30 ticks there) (Q8). Deep Hammers do not touch it (they hit buildings only). | event: one wake per tile |
| Deep Hammer line | hammer; own shafts | reuse: b_chg (charge, 150 = 120 s), b_ax/b_ay (target, exist) | The target tile must lie on a line of 8 tiles that starts beside an own shaft and runs N, E, S or W (nearest shaft first). No line: the order is refused, the charge is kept. Hit: 120 flat to each enemy building with a tile on the line, once each (Q15); charge 0. | event: only on the player's order; 24 shafts x 8 tile reads |
| Boulders break and block view | boulder tiles; trooper; ox; sight | hp in m_amt[t], 80 at start (m_amt is 0 on boulders today; every read of m_amt in work.c must test the ground first) | Trooper: one blow every 6 ticks (double pace of reload 12): 7 blows, 42 ticks. Ox: one blow breaks it at once (Q12). The core keeps no hit points, only the blows. Broken: ground SAND with m_amt = 30 (GAME says 30 sand left on the ground; Q12 says 30 to the bank; coordinator to choose), SHUT bits cleared. View: a boulder hides the tiles behind it on the same row and column (diagonals not cut); when a unit marks new cells, up to 2 x sight extra reads. | event: a blow is a unit wake; at most 2 x sight reads per new cell |
| Kettle helium | kettle | reuse: b_chg counts actions 0 to 4 (a building acts every 4 ticks, so 5 = 20 ticks); bit 0x80 = fuelled; helium in g_he4 (exists, x4) | Every 5th action: burn 1 helium (g_he4 -= 4) if the side has 4 quarter-units; set or clear 0x80. Power 18 only while fuelled; a change sets g_power = 1. No helium: 0 power (Q6). | event: one step per 20 ticks per kettle |

## 11. Core and page differ

What the core (`core/*.c`) still does differently from this page, checked against the code on 29 December 2026. The core is the rule; where a line of this page still differs, the core stands and the page says so. These differences are open and not changed here:
- **Remnant placement:** the core lets the Mandate and the Remnant build within 6 tiles of any own building, shafts included (`work.c`, NEAR_BASE 6; see Q30). The roster and section 5 say the Remnant builds within 5 tiles of a shaft. Which one is meant is a rule decision.
- **Mines:** a watcher does not show them. `watch()` in `fight.c` reveals units within 5 tiles and never looks at the ground, so the rule that a watcher within 5 tiles shows a mine (Q14) is not in the core.
- **Whisper:** the core does not take over a hopper in flight. The page does not say so.
- **Kettle helium:** the core does not burn helium for the kettle (see Q6).
- **Glass timing:** the core deals the glass's 160 at the end of 4 s of aim, at once (see Q29).
- **Boulders in view:** the core does not block the view with boulders yet (see the build table).
- The roster's `special` texts for the pad and the hopper were brought to the core in the same change (no flight limit; pad on it or beside it, 4 hp for 1 sand). The numbers in the roster itself were already the core's.
