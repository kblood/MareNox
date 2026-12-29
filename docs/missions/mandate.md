# Mandatet: kampagnen i seks missioner / The Mandate: campaign of six missions (M1-M6)

This page is the campaign of the Mandate. The rules of each mission are in `missions/mandate-1.toml` to `missions/mandate-6.toml` (format: `missions/README.md`). The story is in `docs/STORY.md` and `docs/WORLD.md`; the speaker is Commander Ines Okafor-Lund. The briefings are the screens of `scenes/mandate-1.scene` to `scenes/mandate-6.scene`. Texts are in Danish and English; each line of a text screen has at most 36 signs, and `|` ends a line.

`tools/check_missions.py mandate` reads this page, the mission files and the scenes, and says `mandate: ok` when they agree.

## Ground

Maps: 16 x 16 letters; each letter is 2 x 2 tiles, so a map is 32 x 32 tiles. North is the top row. The places are tiles: x from the west, y from the north.

| Letter | Ground |
|---|---|
| `.` | dust |
| `s` | sand |
| `d` | dark sand (1 helium for every 4 sand) |
| `r` | rock |
| `b` | boulder: stops all units until a trooper breaks it (7 blows) |
| `c` | crater rim: stops wheels and legs; a hopper flies over it |
| `i` | ice (not used in these six) |

A building does not stand on sand. A Mandate building stands within 6 tiles of an own building (3 letters).

## Shadow, sun and the clock

- The shadow comes from the south. In all six missions `night = 0`: the front is at the south edge at the start and moves one tile row north every 8 s. Twelve rows are dark at a time. Tile row y is dark from 8 x (32 - y) s to 8 x (44 - y) s after the start, and the pattern repeats every 352 s. Row 31 is dark from 8 s to 104 s; row 20 from 96 s to 192 s.
- In the shadow the Mandate sees two tiles less, everybody else one tile less; solar panels give nothing; the Quorum's kinds from mote to relay reload a quarter faster.
- Outside the Quorum's signal, its kinds from mote to relay walk slower and reload half as much again.
- `computer = false` in all six: the Quorum does what its timetable says. Nothing builds or attacks by itself.
- `third = true` in M3 to M6: the Remnant's units may come (the riders and the ox). M1 and M2 have no third side.
- The clock is shown as m:ss and counts down from `clock`. It ends nothing: the win and the lose lines do.

## Ways to win

| Mission | Win | Lose |
|---|---|---|
| M1 | no Quorum building stands and the timetable brings none more, not before 180 s, and 100 helium banked | the clock runs out at 720 s; or the landing is destroyed |
| M2 | at 664 s the refinery and the landing both stand | the refinery or the landing is destroyed |
| M3 | the watcher Øje is destroyed (it comes up at 240 s) | the clock runs out at 1200 s; or the landing is destroyed; or no fighter of ours is left |
| M4 | at 496 s the landing stands | the landing is destroyed |
| M5 | Ortiz, alive, stands within 2 tiles of the exit | Ortiz is destroyed; or the clock runs out at 904 s |
| M6 | a fighter of ours stands within 1 tile of the switch for 12 s, at 280 s or later | the clock runs out at 904 s; or no fighter of ours is left |

## Teaching, one thing a mission

New items in bold.

| Mission | New thing | Allowed buildings | Allowed units |
|---|---|---|---|
| M1 | sand becomes helium: the refinery and the haulers | **refinery** | none |
| M2 | troopers come from barracks | **barracks**, **gatekeeper**; refinery, panels | **trooper** |
| M3 | vehicles come from a bay; the rim stops wheels | **bay**; barracks, gatekeeper, refinery, panels | **bulwark**, **mender**, **hauler**; trooper |
| M4 | the pad, the driver, the hopper and the petrel | **pad**, **driver**; bay, barracks, gatekeeper, panels, refinery | **hopper**, **petrel**; bulwark, mender, hauler, trooper |
| M5 | no base: an escort (a civilian mender, no gun) that the team must clear the way for | none | none |
| M6 | the switch: stand 12 s on it, under fire | the same as M4; the driver is allowed but not standing | the same as M4 |

## M1 Første lod / The First Lot

- Day and hour: D1 06:30. Place: Landing Ridge and the south edge of the dark sand.
- Clock: 720 s, counting down. Length: about 6 minutes (the played win is at 6:31).
- Start: `landing` x1, `panels` x1, `trooper` x3, `hauler` x2; 400 sand, 0 helium.
- Quorum start: the core (named core) stands at Core B, with 0 sand and 0 helium. Nothing else until the timetable.
- Allowed units: none.
- Allowed buildings: `refinery`.
- Places: `landing` (2, 24), `panels` (2, 28), `refinery` (6, 22), `coreB` (18, 24), `hive` (22, 24), `foundry` (14, 28), `motes` (8, 10).
- Win: `no-houses foe`, `time 180`, `helium 100`: Core B, the hive and the foundry are gone, and the timetable brings no more; not before 3 minutes; and 100 helium banked at the end.
- Lose: `time 720`, `gone 1 landing`: the clock runs out, or the landing is destroyed.
- Units at the start: 5 Mandate; the Quorum none. At most 40 a side.

```toml
foe = "quorum"
clock = 720
buildings = ["refinery"]
units = []
win = ["no-houses foe", "time 180", "helium 100"]
hold = 0                     # the file gives none: 0
lose = ["time 720", "gone 1 landing"]
map = """
................
................
..........rrrrrr
...........rrrrr
..ssssssssssssss
..ssdddddddddsss
..sddddddddddsss
..sddddddddddsss
..sddddddddddsss
..sddddddddddsss
..ssssssssssssss
......c.........
rrrrrrc.........
rrrrrr..........
rrrrrr..........
rrrrrrc.........
"""
timetable = """
0   house landing @landing as landing
0   house panels @panels
0   house core @coreB as core
0   unit 3 trooper @landing
0   unit 2 hauler @landing
0   move @landing
60  raise hive @hive as hive
60  unit 2 mote @hive
60  move @hive
120 say motes
240 raise foundry @foundry as foundry
240 say west
240 unit 2 mote @motes
240 move @motes
300 say counts
330 unit 2 spark @foundry
330 attack @refinery
480 unit 1 stilt @foundry
480 attack @foundry
480 say stilt
"""
[places]
landing = [2, 24]
panels = [2, 28]
refinery = [6, 22]
coreB = [18, 24]
hive = [22, 24]
foundry = [14, 28]
motes = [8, 10]
```

Task:

- Task en: "Refinery field on the dark sand.|Helium comes home by haulers.|Destroy Core B, hive, foundry."
- Task da: "Raffinaderiets felt: mørkt sand.|Helium kommer hjem med høstere.|Ødelæg Kerne B, bistade, støberi."

Briefing, Commander Ines Okafor-Lund (`scenes/mandate-1.scene`):

- Screen 1 (the side, first in the scene) en: "You lead the Mandate.|We are few and costly.|The switch goes back to Earth."
- Screen 1 da: "Du leder Mandatet.|Vi er få og dyre.|Afbryderen skal tilbage."
- Screen 2 en: "Lander Haab is on rock. Good.|We have 400 sand and no helium.|Helium lies in the dark sand."
- Screen 2 da: "Lander Haab står på sten. Godt.|Vi har 400 sand og ingen helium.|Helium ligger i det mørke sand."
- Screen 3 en: "A freight landed south of the sand.|Its core is lit. It counts us.|Destroy it."
- Screen 3 da: "Et fragtskib landede syd for sandet.|Kernen lyser. Den tæller os.|Ødelæg den."
- Screen 4 en: "The refinery stands within six tiles|of the landing. Each brings 56 sand.|A load of dark sand gives 14 helium."
- Screen 4 da: "Raffinaderiet står højst seks felter|fra landingen. Hver bringer 56 sand.|Et læs mørkt sand giver 14 helium."
- Screen 5 en: "Three troopers and two haulers.|Keep them together. No barracks.|Nobody else will come for us."
- Screen 5 da: "Tre astronauter og to høstere.|Hold dem samlet. Ingen kaserne.|Ingen andre kommer for os."

Timetable, in words (seconds from the start):

- 0: the core stands at Core B; the landing and the panels stand; 3 troopers and 2 haulers are at the landing.
- 60: the Quorum raises a hive at its place and makes 2 motes there.
- 120: `say motes`.
- 240: the Quorum raises a foundry at its place; 2 motes go to the motes place (8,10), on the dark sand north of the refinery; `say west`.
- 300: `say counts`.
- 330: 2 sparks come out of the foundry and attack the refinery.
- 480: a stilt comes out of the foundry and attacks the foundry; `say stilt`.

Won and lost:

- Won en: "Core B, hive and foundry: gone.|We count it."
- Won da: "Kerne B, bistade og støberi: væk.|Vi tæller det."
- Lost en: "The landing fell or time ran out.|We count again."
- Lost da: "Landingen faldt, eller tiden løb ud.|Vi tæller igen."

Say lines:

- Say motes en: "Motes on the sand. They take helium."
- Say motes da: "Støvfnug tager helium på mørkt sand."
- Say west en: "The west field is theirs now.|Clear it, or send the haulers far.|Choose quickly."
- Say west da: "Det vestlige felt er deres nu.|Ryd det, eller send høstere langt.|Vælg hurtigt."
- Say counts en: "The core is lit.|Keep our haulers alive."
- Say counts da: "Kernen lyser.|Hold vores høstere i live."
- Say stilt en: "A stilt by the foundry door. Heavy.|Keep the troopers out of its reach.|It walks slowly."
- Say stilt da: "En stylte ved støberiets dør. Tung.|Hold astronauterne væk fra den.|Den går langsomt."

## M2 Raffinaderiet holder / The Refinery Holds

- Day and hour: D2 12:00. Place: south of the dark sand, with the refinery there.
- Clock: 664 s, counting down. Length: about 11 minutes.
- Start: `landing` x1, `refinery` x1, `panels` x1, `trooper` x3, `hauler` x1; 400 sand, 0 helium.
- Quorum start: the hive and the mast (named hive and mast) stand, with 0 sand and 0 helium; 2 motes are at the north place.
- Allowed units: `trooper`.
- Allowed buildings: `barracks`, `gatekeeper`, `refinery`, `panels`.
- Places: `landing` (2, 28), `refinery` (8, 24), `panels` (6, 30), `barracks` (6, 26), `hive` (10, 6), `mast` (16, 2), `foundry` (18, 6), `north` (12, 4), `ne` (22, 4), `guard` (16, 22).
- Win: `time 664`, `houses 1 refinery`, `houses 1 landing`: at 664 s the refinery and the landing both stand.
- Lose: `gone 1 refinery`, `gone 1 landing`: the refinery or the landing is destroyed.
- Units at the start: 3 Mandate and 2 Quorum; at most 40 a side.

```toml
foe = "quorum"
clock = 664
buildings = ["barracks", "gatekeeper", "refinery", "panels"]
units = ["trooper"]
win = ["time 664", "houses 1 refinery", "houses 1 landing"]
hold = 0                     # the file gives none: 0
lose = ["gone 1 refinery", "gone 1 landing"]
map = """
................
..bb...b.bb.....
..bbbb...bbb....
...........c....
..........c.....
..sddddddd.c....
..sddddddddc....
..sdddddddd.c...
..sdddddddd.c...
.sdddddddd..c...
.sddddddddd.c...
..sssssssss.c...
...........c....
rrrrrrrrrrrrr...
rrrrrrrrrrrrr...
rrrrrrrrrrrrr...
"""
timetable = """
0   house landing @landing as landing
0   house refinery @refinery as refinery
0   house panels @panels
0   unit 3 trooper @refinery
0   unit 1 hauler @refinery
0   move @guard
0   house hive @hive as hive
0   house mast @mast as mast
0   unit 2 mote @north
0   move @north
60  unit 2 mote @hive
60  move @north
90 raise foundry @foundry as foundry
90 say foundry
100 unit 2 spark @ne
100 unit 1 stilt @ne
100 attack @refinery
100 say sparks
240 say soon
300 dust 8,18
300 say tiles
380 unit 1 stilt @foundry
380 unit 2 spark @ne
380 attack @refinery
380 say wave
"""
[places]
landing = [2, 28]
refinery = [8, 24]
panels = [6, 30]
barracks = [6, 26]
hive = [10, 6]
mast = [16, 2]
foundry = [18, 6]
north = [12, 4]
ne = [22, 4]
guard = [16, 22]
```

Task:

- Task en: "Build a barracks, then gatekeepers.|Keep the refinery and landing up.|Hold until the clock is at 0."
- Task da: "Byg en kaserne, så portvagter.|Hold raffinaderi og landing oppe.|Hold ud, til uret er nul."

Briefing, Commander Ines Okafor-Lund (`scenes/mandate-2.scene`):

- Screen 1 en: "The refinery stands on dust.|Dark sand lies north of it.|Ours until the count runs out."
- Screen 1 da: "Raffinaderiet står på støv.|Mørkt sand ligger nord for det.|Det er vores, til tællingen er ude."
- Screen 2 en: "There is a mast in the north.|Its reach is eight tiles, we think.|Watch the boulders for them."
- Screen 2 da: "Der står en mast i nord.|Den rækker otte felter, tror vi.|Hold øje med stenene."
- Screen 3 en: "Gatekeepers stop sparks.|Barracks make troopers.|Panels give power by day only."
- Screen 3 da: "Portvagter standser gnister.|Kaserne laver astronauter.|Solpaneler giver strøm om dagen."
- Screen 4 en: "One hauler is here. Send it out only|when the field is quiet. Losing it|costs helium."
- Screen 4 da: "Der er en høster. Send den kun ud,|når marken er stille. Mister vi den,|mister vi helium."

Timetable, in words (seconds from the start):

- 0: the hive and the mast stand; the 3 troopers and the hauler stand at the guard place (16, 22); 2 motes at the north place. The play's first order sends the troopers against the hive (10, 6).
- 60: 2 more motes come from the hive and go north.
- 90: the Quorum raises a foundry at its place; `say foundry`.
- 100: 2 sparks and a stilt from the north-east place attack the refinery; `say sparks`.
- 240: `say soon`.
- 300: the 2 x 2 tiles at (8,18) become dust; `say tiles`.
- 380: a stilt comes out of the foundry and 2 sparks come from the north-east place; all attack the refinery; `say wave`.

Won and lost:

- Won en: "The clock is at 0.|The refinery and the landing held.|We count it."
- Won da: "Uret er nul.|Raffinaderiet og landingen holdt.|Vi tæller det."
- Lost en: "The refinery or the landing fell.|We count again."
- Lost da: "Raffinaderiet eller landingen faldt.|Vi tæller igen."

Say lines:

- Say foundry en: "A foundry goes up in their reach."
- Say foundry da: "Et støberi rejses i deres række."
- Say sparks en: "Sparks and a stilt from north-east.|Gatekeepers!"
- Say sparks da: "Gnister og en stylte fra nordøst.|Portvagter, nu."
- Say tiles en: "A patch by the refinery turns dust.|The field is still rich.|Keep the haulers coming."
- Say tiles da: "Et felt ved raffinaderiet blev støv.|Feltet er stadig rigt.|Hold høstere i gang."
- Say wave en: "Wave two: a stilt and two sparks."
- Say wave da: "Bølge to: en stylte og to gnister."
- Say soon en: "Wave one is close, north-east.|Gatekeepers stop sparks."
- Say soon da: "Bølge et er tæt på, nordøst.|Portvagter stopper gnister."

## M3 Øjet i randen / The Eye on the Rim

- Day and hour: D3 12:00. Place: the Boulder Field and the Rim (Stenmarken and Randen).
- Clock: 1200 s, counting down (the limit is 20 minutes). Length: about 7 minutes (the played win is at 6:53).
- Start: `landing` x1, `refinery` x1, `barracks` x1, `panels` x1, `trooper` x3, `bulwark` x1, `hauler` x2; 400 sand, 0 helium.
- Quorum start: the mast (named mast) at its place, with 2 sparks and 1 stilt beside it; 0 sand and 0 helium. The watcher Øje is not there yet: it comes up on the rim at 240 s, with its guard.
- Allowed units: `bulwark`, `mender`, `hauler`, `trooper`.
- Allowed buildings: `bay`, `barracks`, `gatekeeper`, `refinery`, `panels`.
- Places: `landing` (2, 24), `refinery` (6, 20), `barracks` (6, 26), `panels` (2, 28), `field` (4, 8), `base` (4, 24), `mast` (24, 16), `shaft` (14, 12), `rim` (16, 3), `mid` (12, 13).
- Win: `gone 1 eye`: the watcher Øje is destroyed.
- Lose: `time 1200`, `gone 1 landing`, `no-fighters us`: the clock runs out at 1200 s; or the landing is destroyed; or no fighter of ours is left.
- Units at the start: 6 Mandate and 3 Quorum (the mast's two sparks and a stilt). The watcher and its guard come at 240 s, the waves from 330 s, the 2 Remnant riders at 150 s; at most 40 a side.

```toml
foe = "quorum"
clock = 1200
buildings = ["bay", "barracks", "gatekeeper", "refinery", "panels"]
units = ["bulwark", "mender", "hauler", "trooper"]
win = ["gone 1 eye"]
hold = 0                     # the file gives none: 0
lose = ["time 1200", "gone 1 landing", "no-fighters us"]
map = """
.......c........
.......c........
ssssss.c.b..b...
ssssss.c...b..b.
ssssss.c.......b
ssssss.c..bbb...
ssssss..........
ssssss..........
ssssss.c........
......c.b..bbb..
rrrrrr.c........
rrrrrr.c..b.....
rrrrrr.c........
rrrrrr.c........
rrrrrr.c........
rrrrrr.c........
"""
timetable = """
0   house landing @landing as landing
0   house refinery @refinery as refinery
0   house barracks @barracks
0   house panels @panels
0   unit 3 trooper @field
0   unit 1 bulwark @field
0   unit 2 hauler @field
0   move @field
0   house mast @mast as mast
0   unit 2 spark @mast
0   unit 1 stilt @mast
0   move @mast
150 unit 2 rider @shaft
150 attack @base
150 say riders
210 unit 2 spark @mast
210 unit 1 stilt @mast
210 attack @base
210 say north
240 unit 1 watcher @rim as eye
240 move @rim
240 unit 8 spark @rim
240 move @mid
240 unit 6 stilt @rim
240 unit 1 lance @rim
240 move @mid
240 say eye
330 unit 1 spark @rim
330 attack @base
330 say wave
420 unit 3 spark @rim
420 attack @base
510 unit 4 spark @rim
510 attack @base
600 unit 5 spark @rim
600 attack @base
690 unit 6 spark @rim
690 attack @base
780 unit 7 spark @rim
780 attack @base
870 unit 8 spark @rim
870 attack @base
960 unit 8 spark @rim
960 attack @base
1050 unit 8 spark @rim
1050 attack @base
1140 unit 8 spark @rim
1140 attack @base
"""
[places]
landing = [2, 24]
refinery = [6, 20]
barracks = [6, 26]
panels = [2, 28]
field = [4, 8]
base = [4, 24]
mast = [24, 16]
shaft = [14, 12]
rim = [16, 3]
mid = [12, 13]
```

Task:

- Task en: "Build an army first:|eight fighters. The watcher comes|up on the rim in four minutes."
- Task da: "Byg først en hær:|otte kæmper. Øje kommer op|på randen om fire minutter."

Briefing, Commander Ines Okafor-Lund (`scenes/mandate-3.scene`):

- Screen 1 en: "We are at the rim. It stops wheels|and legs. The gap is our way.|Boulders stop everything."
- Screen 1 da: "Vi er ved randen. Den stopper hjul|og ben. Åbningen er vores vej.|Sten stopper alt."
- Screen 2 en: "The watcher is on a hover frame.|It comes up on the rim in four|minutes. It sees us and calls waves."
- Screen 2 da: "Øje er et svævende øje.|Det ser og kalder bølger.|Om fire minutter er det på randen."
- Screen 3 en: "Build an army first: eight fighters.|Two riders test the base first.|Keep the bulwark whole."
- Screen 3 da: "Byg først en hær: otte kæmper.|To ryttere prøver basen først.|Hold bolværket helt."
- Screen 4 en: "A vehicle bay can be built now.|Bulwarks, menders and haulers|come from it."
- Screen 4 da: "Nu kan vi bygge et værksted.|Bolværk, lappere og høstere|kommer derfra."

Timetable, in words (seconds from the start):

- 0: the mast stands with 2 sparks and 1 stilt beside it, and they hold there; ours are at the field place.
- 150: 2 Remnant riders come out at the shaft place and attack the base; `say riders`.
- 210: a stilt and two sparks come out of the mast and attack the base; `say north`.
- 240: the watcher Øje comes up on the rim in the north-east, with 8 sparks, 6 stilts and a lance beside it. The guard walks to the middle of the field (12, 13) and stands there, so the rim has only Øje; `say eye`.
- 330, then every 90 s: Øje calls a wave to the base: one spark at 330 s, then 3 sparks at 420 s, then one more each time, up to 8 (the waves go on as long as Øje lives; `say wave` at 330).

Won and lost:

- Won en: "The watcher is down.|We count it."
- Won da: "Øje er nede.|Vi tæller det."
- Lost en: "The landing fell, or time ran out.|No fighter is left.|We count again."
- Lost da: "Landingen faldt, eller tiden løb ud.|Ingen kæmper er tilbage.|Vi tæller igen."

Say lines:

- Say riders en: "Two riders come to the base|from the shaft. They shoot from|two tiles. Keep the bulwark whole."
- Say riders da: "To ryttere kommer mod basen|fra skaftet. De skyder fra|to felter. Hold bolværket helt."
- Say north en: "A stilt and two sparks come|from the mast, to the base."
- Say north da: "En stylte og to gnister kommer|fra masten, mod basen."
- Say eye en: "A watcher is on the rim, north-east.|Eight sparks, six stilts, a lance.|It sees our base. It calls waves."
- Say eye da: "Øje er på randen i nordøst.|8 gnister, 6 stylter og en lanse.|Den ser basen. Den kalder bølger."
- Say wave en: "The first wave is on its way|to the base: one spark. Then two|more, and one more every 90 s."
- Say wave da: "Første bølge er på vej mod basen:|en gnist. Så to mere, og en|mere hvert 90. sekund."

## M4 Mastenes nat / The Night of the Masts

- Day and hour: D5 22:40. Place: the Masts Field, with the ridge road and the landing on the Landing Ridge.
- Clock: 496 s, counting down. Length: about 8 minutes.
- Start: `landing` x1, `refinery` x1, `bay` x1, `panels` x1, `driver` x1, `trooper` x4, `bulwark` x2, `hauler` x2; 400 sand, 0 helium.
- Quorum start: masts at mast1, mast2, mast3 and mast5 (named), a hive and a foundry stand; 4 motes at the hive; 2 sparks and 2 stilts at mast5; 0 sand and 0 helium.
- The driver stands from the start and charges for 60 s before its first shot. The player orders it to fire at a place; the task line says it hits once a minute.
- Allowed units: `hopper`, `bulwark`, `mender`, `hauler`, `trooper`, `petrel`.
- Allowed buildings: `pad`, `bay`, `barracks`, `gatekeeper`, `panels`, `refinery`, `driver`.
- Places: `landing` (8, 26), `refinery` (12, 24), `bay` (2, 20), `panels` (2, 28), `pad` (8, 22), `driver` (26, 16), `ridge` (24, 20), `roadN` (24, 14), `field` (10, 14), `mast1` (4, 2), `mast2` (12, 2), `mast3` (20, 2), `mast5` (18, 8), `lattice` (20, 8), `hive` (8, 12), `foundry` (12, 4).
- Win: `time 496`, `houses 1 landing`: at 496 s the landing stands.
- Lose: `gone 1 landing`: the landing is destroyed.
- Units at the start: 8 Mandate and 8 Quorum, plus an ox and 2 Remnant riders from 240 s; at most 40 a side.

```toml
foe = "quorum"
clock = 496
buildings = ["pad", "bay", "barracks", "gatekeeper", "panels", "refinery", "driver"]
units = ["hopper", "bulwark", "mender", "hauler", "trooper", "petrel"]
win = ["time 496", "houses 1 landing"]
hold = 0                     # the file gives none: 0
lose = ["gone 1 landing"]
map = """
..bbb.bbb.bbc...
............c...
..b.....b..bc...
....bb......c...
..ssssss....crrr
..sdddddd...crrr
..sdddddddd.crrr
..sdddddddd.crrr
..sddddddddscrrr
..ssssssssss.rrr
.............rrr
..rrrrrrrrrrcrrr
rrrrrrrrrrrrcrrr
rrrrrrrrrrrrcrrr
rrrrrrrrrrrrcrrr
rrrrrrrrrrrrcrrr
"""
timetable = """
0   house landing @landing as landing
0   house refinery @refinery
0   house bay @bay
0   house panels @panels
0   house driver @driver
0   unit 4 trooper @ridge
0   unit 2 bulwark @ridge
0   unit 2 hauler @ridge
0   move @ridge
0   house mast @mast1
0   house mast @mast2
0   house mast @mast3
0   house mast @mast5
0   house hive @hive
0   house foundry @foundry
0   unit 4 mote @hive
0   move @hive
0   unit 2 spark @mast5
0   unit 2 stilt @mast5
0   move @mast5
100 raise lattice @lattice
150 unit 2 stilt @mast5
150 unit 1 spark @mast5
150 attack @refinery
150 say wave
180 unit 1 lance @foundry
180 move @foundry
240 unit 1 ox @roadN
240 unit 2 rider @roadN
240 attack @refinery
240 say road
260 unit 1 lance @foundry
260 unit 1 watcher @mast5
260 unit 2 spark @foundry
260 attack @landing
260 say second
300 say dark
340 unit 1 stilt @foundry
340 unit 3 spark @foundry
340 attack @landing
360 say morning
"""
[places]
landing = [8, 26]
refinery = [12, 24]
bay = [2, 20]
panels = [2, 28]
pad = [8, 22]
driver = [26, 16]
ridge = [24, 20]
roadN = [24, 14]
field = [10, 14]
mast1 = [4, 2]
mast2 = [12, 2]
mast3 = [20, 2]
mast5 = [18, 8]
lattice = [20, 8]
hive = [8, 12]
foundry = [12, 4]
```

Task:

- Task en: "Power is 20 of 50: build panels.|Panels give nothing in the shadow.|Hold the landing till time is up."
- Task da: "Strøm er 20 af 50: byg solpaneler.|Solpaneler giver intet i skyggen.|Hold landingen, til tiden er ude."

Briefing, Commander Ines Okafor-Lund (`scenes/mandate-4.scene`):

- Screen 1 en: "Four masts stand in the field.|A lattice goes up beside one mast.|A lance comes from the foundry."
- Screen 1 da: "Fire master står i feltet.|Ved en af dem rejses et gitter.|En lanse kommer fra støberiet."
- Screen 2 en: "The Mass Driver is ours: 90 damage|for 100 sand, once a minute.|It charges a minute first."
- Screen 2 da: "Stenkasteren er vores: 90 skade|for 100 sand, et skud i minuttet.|Den lader op et minut først."
- Screen 3 en: "In the shadow the Quorum shoots|faster, and we see two tiles less.|Solar panels give nothing in it."
- Screen 3 da: "I skyggen skyder Kvorum hurtigere,|og vi ser to felter mindre.|Solpanelerne giver intet i den."
- Screen 4 en: "Service Pads can be built now.|Vehicle Bay: petrels and hoppers.|A Service Pad mends its neighbours."
- Screen 4 da: "Servicedæk kan nu bygges. Med det|laver værkstedet stormsvaler|og hoppere. Det lapper naboer."

Timetable, in words (seconds from the start):

- 0: as above; the motes work the hive; the 2 sparks and 2 stilts stand at mast5.
- 100: a lattice is raised beside mast5, at the lattice place.
- 150: 2 stilts and 1 spark come out of mast5 and attack the refinery; `say wave`.
- 180: a lance comes out of the foundry and moves there.
- 240: an ox and 2 Remnant riders come out at the north road place and attack the refinery; `say road`.
- 260: 1 lance comes out of the foundry; a watcher comes to mast5; 2 sparks come out of the foundry; all attack the landing; `say second`.
- 300: `say dark`.
- 340: 1 stilt and 3 sparks come out of the foundry and attack the landing.
- 360: `say morning`.

Won and lost:

- Won en: "The clock is at 0. Morning comes.|The landing stands.|We count it."
- Won da: "Uret er nul. Morgen kommer.|Landingen står.|Vi tæller det."
- Lost en: "The landing is down.|We count again."
- Lost da: "Landingen er nede.|Vi tæller igen."

Say lines:

- Say wave en: "Wave one: two stilts and a spark.|South along the ridge road."
- Say wave da: "Bølge et: to stylter og en gnist.|Syd ad landevejen."
- Say road en: "Two riders and an ox are out.|Riders come out on the road.|Keep the refinery road clear."
- Say road da: "To ryttere og en okse er ude.|Ryttere kommer ud på vejen.|Hold vejen til raffinaderiet fri."
- Say second en: "Wave two: lance, watcher, sparks.|Hold the road."
- Say second da: "Bølge to: lanse, Øje, gnister.|Hold vejen."
- Say dark en: "The dark comes again. Hold the road."
- Say dark da: "Skyggen kommer igen. Hold vejen."
- Say morning en: "Wave three at the landing.|The dark comes again.|Morning is near."
- Say morning da: "Bølge tre ved landingen.|Skyggen kommer igen.|Snart morgen."

## M5 Ud med Ortiz / Ortiz Out

- Day and hour: D7 14:00. Place: a crater ring in the north-east, the road west of it, and the Landing Ridge gate in the south-west. Ortiz hides in the crater; the team lands in the south and clears the way. The map has no dark sand.
- Clock: 904 s, counting down (the limit is 15 minutes). Length: about 7 minutes (the played win is at 6:52).
- Start: `mender` x1 (Ortiz, named ortiz, in the crater), `trooper` x4, `bulwark` x1, `hopper` x2; 0 sand, 0 helium. There is no base.
- Quorum start: 2 sparks at the quorum place and a watcher at the watch place, both 8 tiles or more from the ring; no Quorum building, so no signal reaches them.
- Allowed units: none.
- Allowed buildings: none.
- Places: `ortizring` (25, 7), `drop` (22, 26), `exit` (2, 26), `quorum` (19, 19), `watch` (19, 21), `rally` (22, 18), `road` (14, 13), `roadgap` (16, 13), `riderW` (2, 13), `stiltN` (6, 4), `guard` (4, 18), `gate` (2, 20), `behind` (28, 22).
- Win: `at 1 ortiz @exit`: Ortiz, alive, stands within 2 tiles of the exit.
- Lose: `gone 1 ortiz`, `time 904`: Ortiz dies, or the clock runs out at 904 s.
- Units at the start: 8 Mandate (Ortiz among them) and 3 Quorum; 2 Remnant riders at 210 s; at most 40 a side.
- Ortiz is a mender: a civilian with no gun, so the `army` orders leave her out. She walks at the speed of a wheel, and a rim stops her.

Map: the ring's walls are crater rim (`c`): nothing that walks can go in or out. Hovering sparks and watchers fly over a rim, so the ring keeps out walkers only. The road gap in the boulder wall (`b`) is the short way west; the long way is the south gap, lower down. The gate is a rim across the south-west pocket. A tile search (the rim and the boulders stop walkers) finds the exit only when both the lock and the gate are open.

```toml
foe = "quorum"
clock = 904
buildings = []
units = []
win = ["at 1 ortiz @exit"]
hold = 0                     # the file gives none: 0
lose = ["gone 1 ortiz", "time 904"]
map = """
........b.......
........b.......
........b..cccc.
........b..c..c.
........b..c..c.
........b..cccc.
................
................
........b.......
........b.......
........b.......
ccccc...b.......
....c...........
....c...........
....c...b.......
....c...b.......
"""
timetable = """
0   unit 1 mender @ortizring as ortiz
0   move @ortizring
0   unit 4 trooper @drop
0   unit 1 bulwark @drop
0   unit 2 hopper @drop
0   move @drop
0   unit 2 spark @quorum
0   move @quorum
0   unit 1 watcher @watch
0   move @watch
90  say lock
150 dust 24,10
150 say out
210 unit 2 rider @riderW
210 attack @road
210 say riders
270 unit 2 stilt @stiltN
270 attack @road
270 say stilts
330 stone 90 @roadgap
330 say stone
360 say gate
380 unit 3 spark @guard
380 attack @guard
400 dust 2,22
400 say open
430 unit 3 spark @behind
430 attack @gate
430 say wave
"""
[places]
ortizring = [25, 7]
drop = [22, 26]
exit = [2, 26]
quorum = [19, 19]
watch = [19, 21]
rally = [22, 18]
road = [14, 13]
roadgap = [16, 13]
riderW = [2, 13]
stiltN = [6, 4]
guard = [4, 18]
gate = [2, 20]
behind = [28, 22]
```
Task:

- Task en: "Clear the sparks south of the ring.|Ortiz is the mender in the crater.|Then take her to the exit."
- Task da: "Ryd gnisterne syd for ringen.|Ortiz er reparatøren i krateret.|Før hende til udgangen."

Briefing, Commander Ines Okafor-Lund (`scenes/mandate-5.scene`):

- Screen 1 en: "Ms. Ortiz hid in a crater.|She holds the ledger. Quorum hunts.|We bring her out. Nothing else."
- Screen 1 da: "Fru Ortiz gemte sig i et krater.|Hun har hovedbogen. Kvorum jager.|Vi henter hende. Intet andet."
- Screen 2 en: "No base. No sand here.|4 troopers, a bulwark, 2 hoppers.|Hoppers fly over the rim."
- Screen 2 da: "Ingen base. Intet sand her.|4 astronauter, bolværk, 2 hoppere.|Hoppere flyver over randen."
- Screen 3 en: "The Quorum: two sparks, a watcher.|They stand outside the ring.|The rim stops legs and wheels."
- Screen 3 da: "Kvorum har to gnister og et Øje.|De står uden for ringen.|Randen stopper ben og hjul."
- Screen 4 en: "Riders and stilts come by the road.|A stone falls in the road gap.|The south-west gate opens later."
- Screen 4 da: "Ryttere og stylter kommer ad vejen.|Stenen falder i vejgabet.|Porten i sydvest åbner sig senere."

Timetable, in words (seconds from the start):

- 0: Ortiz is in the crater ring, at ortizring. The team (4 troopers, a bulwark, 2 hoppers) stands at drop, in the south. 2 sparks stand at quorum and a watcher at watch, south-west of the ring and out of its reach.
- 90: the words say that the lock is being cut, and that the Quorum must be cleared away (`say lock`).
- 150: the lock opens: the 2 x 2 tiles at 24,10 become dust; `say out`.
- 210: 2 Remnant riders come along the road from riderW and attack the road place; `say riders`.
- 270: 2 stilts come from stiltN in the north-west and attack the road place; `say stilts`.
- 330: a stone of 90 damage falls on the road gap (3 x 3 tiles round roadgap); `say stone`.
- 360: the words say that the gate will open (`say gate`).
- 380: 3 sparks stand at guard, in front of the gate, and attack there.
- 400: the gate opens: the 2 x 2 tiles at 2,22 become dust; `say open`.
- 430: 3 sparks come from behind, from the behind place in the east, and attack the gate; `say wave`.

Won and lost:

- Won en: "Ortiz is out. The ledger is ours.|We count it."
- Won da: "Ortiz er ude. Hovedbogen er vores.|Vi tæller det."
- Lost en: "Ortiz is gone, or the time ran out.|We count again."
- Lost da: "Ortiz er væk, eller tiden løb ud.|Vi tæller igen."

Say lines:

- Say lock en: "Ortiz is cutting the lock.|Clear the Quorum away."
- Say lock da: "Ortiz skærer låsen op.|Ryd Kvorum væk."
- Say out en: "The ring is open now.|Walk her out, behind the troopers."
- Say out da: "Ringen er åben nu.|Før hende ud, bag astronauterne."
- Say riders en: "Riders come along the road.|They shoot from two tiles.|Let them come to the troopers."
- Say riders da: "Ryttere kommer ad vejen.|De skyder fra to felter.|Lad dem komme til astronauterne."
- Say stilts en: "Stilts come from the north.|They walk slowly: meet them.|Keep Ortiz back until it is clear."
- Say stilts da: "Stylter kommer fra nord.|De går langsomt: mød dem.|Hold Ortiz bag, til vejen er ren."
- Say stone en: "A stone falls on the road gap.|The short way is a trap now.|The long way is south."
- Say stone da: "En sten falder i vejgabet.|Den korte vej er en fælde nu.|Den lange vej går syd om."
- Say gate en: "The landing gate will open.|Sparks guard it, in front.|Be ready to go through."
- Say gate da: "Landingsporten vil åbne.|Gnister vagter den, forrest.|Vær klar til at gå igennem."
- Say open en: "The gate is open.|Take her through, now."
- Say open da: "Porten er åben.|Før hende igennem nu."
- Say wave en: "A wave comes from behind.|Sparks from the east.|Hold the gate for her."
- Say wave da: "En bølge kommer bagfra.|Gnister fra øst.|Hold porten for hende."

## M6 Afbryderen / The Switch

- Day and hour: D9 16:00. Place: Core A on the north edge of the dark sand, the switch in the north dark field; the landing and the refinery on the dust to the south. The vote falls when the clock runs out (904 s).
- Clock: 904 s, counting down. Length: about 8 minutes for the ordinary person, about 5 for the good one (the played win is at 4:55).
- Start: `landing` x1, `refinery` x1, `barracks` x1, `bay` x1, `panels` x1, `pad` x1, `trooper` x4, `bulwark` x2, `hauler` x1, `mender` x1; 400 sand, 120 helium. One trooper is the Commander, named ines.
- Quorum start: the core (named core) stands; 2 sparks and 1 watcher are at the core; 0 sand and 0 helium.
- Allowed units: `hopper`, `bulwark`, `mender`, `hauler`, `trooper`, `petrel`.
- Allowed buildings: `pad`, `bay`, `barracks`, `gatekeeper`, `panels`, `refinery`, `driver`.
- Places: `landing` (8, 24), `refinery` (12, 22), `barracks` (6, 24), `bay` (2, 22), `panels` (2, 28), `pad` (8, 22), `driver` (26, 16), `core` (14, 2), `switch` (15, 7), `northW` (2, 2), `rally` (12, 26).
- Win: `stand 1 @switch`, `time 280`: a fighter of ours stands within 1 tile of the switch, from 280 s on, for 12 s (held 12 s).
- Lose: `time 904`, `no-fighters us`: the clock runs out at 904 s, or no fighter of ours is left.
- Units at the start: 8 Mandate and 3 Quorum; at most 40 a side.

```toml
foe = "quorum"
clock = 904
buildings = ["pad", "bay", "barracks", "gatekeeper", "panels", "refinery", "driver"]
units = ["hopper", "bulwark", "mender", "hauler", "trooper", "petrel"]
win = ["stand 1 @switch", "time 280"]
hold = 12
lose = ["time 904", "no-fighters us"]
map = """
................
....ssddddddss..
...sssddddddsss.
...sddddddddddss
..ssddddddddddss
..sddddddddddddd
..sddddddddddddd
..sdddddddddddds
..ssdddddddddddd
..cccccccc.cccc.
..cccccccc.cccc.
................
................
..bbb...........
..rrrrrrrrrrrrrr
................
"""
timetable = """
0   house landing @landing as landing
0   house refinery @refinery
0   house barracks @barracks
0   house bay @bay
0   house panels @panels
0   house pad @pad
0   unit 1 trooper @landing as ines
0   unit 3 trooper @landing
0   unit 2 bulwark @landing
0   unit 1 hauler @landing
0   unit 1 mender @landing
0   move @rally
0   house core @core as core
0   unit 2 spark @core
0   unit 1 watcher @core
0   move @core
60  say mender
120 say tally
150 unit 2 stilt @northW
150 attack @landing
240 unit 2 spark @northW
240 attack @landing
240 say soon
250 stone 160 @bay
250 say stone
272 say shadow
280 say live
330 unit 2 lance @northW
330 attack @landing
420 unit 2 stilt @northW
420 attack @landing
600 unit 2 lance @northW
600 attack @landing
"""
[places]
landing = [8, 24]
rally = [12, 26]
refinery = [12, 22]
barracks = [6, 24]
bay = [2, 22]
panels = [2, 28]
pad = [8, 22]
driver = [26, 16]
core = [14, 2]
switch = [15, 7]
northW = [2, 2]
```

Task:

- Task en: "Bulwarks to the north field first.|Once it wakes, stand 12 s on it.|Before the clock is at 0."
- Task da: "Bolværkerne til nordfeltet først.|Når den vågner: stå 12 s på den.|Før uret er nul."

Briefing, Commander Ines Okafor-Lund (`scenes/mandate-6.scene`):

- Screen 1 en: "I wrote part of the Quorum's code,|when I was young. Nobody here knows.|An old line I never read aloud."
- Screen 1 da: "Jeg skrev en del af Kvorums kode,|da jeg var ung. Ingen her ved det.|En linje, jeg aldrig har læst højt."
- Screen 2 en: "The switch: in the north dark field.|A trooper who stands twelve seconds|on it takes it. The count stops."
- Screen 2 da: "Afbryderen i nordfeltets mørke sand.|Står en astronaut tolv sekunder der,|tager hun den. Tællingen stopper."
- Screen 3 en: "A stone falls on the Vehicle Bay.|The shadow falls on the north field.|The Vehicle Bay must not be lost."
- Screen 3 da: "En sten falder mod værkstedet.|Skyggen kommer over nordfeltet.|Værkstedet må ikke gå tabt."
- Screen 4 en: "Tally counts 450 for, 450 against.|We can stop the count.|Twelve seconds. Leave the dead."
- Screen 4 da: "Tally tæller 450 for, 450 imod.|Vi kan stoppe den. Tolv sekunder.|Lad de døde ligge."

Timetable, in words (seconds from the start):

- 0: as above; the Quorum units work at the core.
- 60: `say mender`.
- 120: `say tally`.
- 150: 2 stilts come out at the north-west place and attack the landing.
- 240: 2 sparks come out at the north-west place and attack the landing; `say soon`.
- 250: a stone of 160 damage falls on the bay (3 x 3 tiles); `say stone`.
- 272: `say shadow`.
- 280: `say live`.
- 330: 2 lances come out at the north-west place and attack the landing.
- 420: 2 stilts come out at the north-west place and attack the landing.
- 600: 2 lances come out at the north-west place and attack the landing.

Won and lost:

- Won en: "The switch is ours.|450 for, 450 against. Say it again.|The count stops."
- Won da: "Afbryderen er vores.|450 for, 450 imod. Sig det igen.|Tællingen stopper."
- Lost en: "No fighters left, or time is up.|The vote fell.|The count stands."
- Lost da: "Ingen kæmper, eller tiden er ude.|Stemmen faldt.|Tællingen står."

Say lines:

- Say tally en: "Tally: 450 for, 450 against."
- Say tally da: "Tally: 450 for, 450 imod."
- Say shadow en: "Shadow on the north field now."
- Say shadow da: "Skyggen over nordfeltet nu."
- Say stone en: "A stone falls on the Vehicle Bay.|It will live, barely."
- Say stone da: "En sten falder på værkstedet.|Værkstedet lever, knap."
- Say soon en: "The switch wakes soon.|Troopers gather in the north field."
- Say soon da: "Afbryderen vågner snart.|Saml astronauterne i nordfeltet."
- Say live en: "The switch is live now.|Stand twelve seconds on it."
- Say live da: "Afbryderen er tændt nu.|Stå tolv sekunder på den."
- Say mender en: "Menders heal the unit beside them.|4 health a second, standing still.|A service pad heals too, for sand."
- Say mender da: "Lapper heler enheden ved siden af.|4 liv i sekundet, står de stille.|Servicedækket heler også, for sand."

## Later

Not in the core yet (`core/README.md`), so no mission above uses them: boulders that block the view, the kettle's use of helium, a watcher that shows mines. The mines, tunnels, the mole, the Whisper, the hopper's flight, breaking boulders and the Deep Hammer are in the core now; no timetable of the six uses them.

Found texts: one per mission, when a player looks around. They are not in the files or the scenes yet, and the game shows none of them. WORLD 6b should take them, or they go.

- Found, M1, on Plume's ramp at Core B: "Plume cargo: 40 t. Corvane, paid." / "Plume: 40 t. Corvane, betalt."
- Found, M2, under the crate at the refinery: "Bill: paid in advance. Corvane." / "Regning: betalt. Corvane."
- Found, M3, at the mast: "Øje log: shade times, by Corvane." / "Øje-logbog: Corvanes tider."
- Found, M4, on Mast 1: "Cabinet: serviced by Corvane." / "Skab: serviceret af Corvane."
- Found, M5, in the crater's rim: "Ledger 2: sea billed twice. O." / "Hovedbog 2: havet to gange. O."
- Found, M6, on the switch's housing: "Sticker: Call when it is cold." / "Mærkat: Ring, når det er koldt."

## Open points

These are for the lanes that own the scenes and the missions. The page follows the files; the scenes were changed only where noted in the M6 line below.

- `scenes/mandate-2.scene` line 18: "Two haulers are here". The file has one hauler at the refinery (`missions/mandate-2.toml` line 48).
- `scenes/mandate-6.scene` lines 11-12 and 14-15: the gallery lines now say the switch is in the north dark field, and the shadow falls on the north field. The switch is at tile (15,7), 5 tiles south of the core at (14,2) (`missions/mandate-6.toml`, [places]). The map has no gallery. WORLD.md and docs/missions/quorum.md still name the Core A gallery; they are not changed here.
- `scenes/mandate-4.scene` lines 17-18: "A pad mends what stands on it". The core heals units beside a pad (core/README.md, rules as built).
- M2 third wave (540 s: `unit 2 stilt @foundry`, `attack @refinery`, `say third`) is not in the file. With it the play won in 0 to 3 of 5 seeds in the variants tried (6 to 12 troopers, an extra panel, two more gatekeepers, a guard order at 500 to 530 s): two stilts beat the troopers at the refinery. Not added, and `say.third` is not written.
- `scenes/mandate-2.scene` lines 11-12 ("eight tiles"), `scenes/mandate-3.scene` lines 11-12 ("9 tiles", "5 tiles"), `scenes/mandate-4.scene` lines 11-12 ("90 damage for 100 sand, once a minute"): roster numbers, not checked here.
- `missions/mandate-5.toml`: the layout is the lead's new one (a crater ring, a road gap, a south-west gate). WORLD still puts the freight on the dark sand's south edge; M5 no longer does. WORLD is not changed here.
- `missions/mandate-6.toml`, won line: "450 for, 450 against. Say it again.", the same count as the tally and WORLD.md. The file has no "Nine hundred votes"; "nine hundred" is the number of the Quorum's minds (STORY), not of a vote.
