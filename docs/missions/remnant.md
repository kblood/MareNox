# Mare Nox: the campaign of the Remnant (De Efterladte)

Six missions, R1 to R6, of 10 to 25 minutes each. Speakers: **Old Bo** ("this one") and **Signe Marr**. Every text is Danish and English. A text screen is at most 3 lines of 36 signs, and `|` ends a line. Times are sea time (`docs/WORLD.md`, section 1) or the mission's seconds from its start (s).

The rules are in `missions/remnant-1.toml` to `missions/remnant-6.toml` (format: `missions/README.md`). Under each mission heading the block is copied from its file: the keys `foe`, `clock`, `buildings`, `units`, `win`, `hold` (only where the file has it), `lose`, `map`, `places` and `timetable`. The task, the briefing and the words said are copied from the file and from `scenes/remnant-*.scene`. `tools/check_missions.py` checks this page against the files.

## Conventions
- **Map**: 16 x 16 letters, each letter 2 x 2 tiles, so 32 x 32 tiles, north at the top. `.` dust, `s` sand, `d` dark sand, `r` rock, `b` boulder, `c` crater rim. Tile row and column 0 and 31 are walls. The rim stops legs and wheels.
- **Places** are named in the file (`[places]`, tiles as x, y from the west and the north). Some words say "place 2" or "place 3". Those numbers are not in the file, which names places only; the words are kept as they are in the file or the scene.
- **Night**: `night` is the row of the night at the start (`missions/README.md`). R3 starts with 37; the others with 0. The dark seconds that an older version of this page gave came from the 64-row band of `docs/WORLD.md`. They do not belong to these 32-row files and are not given here.
- **Clock**: `clock` is the time the player sees count down, in seconds. It ends nothing; the win and lose lines do. R4 runs one mission second as 10.83 sea seconds (0 s = 22:40), so 1 440 s is 03:00. R5 runs one mission second as 12 sea seconds, so 1 200 s is 14:00 to 18:00.
- **Later**: rules not in the core yet (`core/README.md`, last section) are named here only as "later": tunnels and the mole's digging, ambush, the Whisper's take-over, mines, the hopper's flight, the Deep Hammer's shot, boulders that break and block the view, the kettle's use of helium, the player's saved games. Shafts as one network (a unit that enters one comes out of another) is also later: the files place shafts as buildings only. A hopper, or a hauler with a crate, is set down or set moving by the timetable.

## The six missions

| No. | Name (da / en) | Kind | Way to win | Clock and day | New thing |
|---|---|---|---|---|---|
| R1 | Porten / The gate | defence | time 720 with the minehead standing | 720 s, D1 12:00 | the borer dig-in |
| R2 | Mørksandet / The dark sand | attack | no Mandate building stands | 1 232 s, D2 12:00 | the yard and the ox |
| R3 | Sidste Plads / The last pad | getting somebody out, no base | a mole stands at the pad for 60 s | 1 200 s, D3 18:00 | the mole, with no base |
| R4 | Mastefeltet / The masts field | hold | time 1 440 with two field shafts standing | 1 440 s, D5 22:40 | the Quorum's masts and their army |
| R5 | Fakturaen / The invoice | getting something out | the ledger is within 2 tiles of shaft 1 | 1 200 s, D7 14:00 | nothing new in the file; the crate and the Hammer are later |
| R6 | Ringen / The ring | hold | time 896 with the three ring places free | 904 s, D9 16:00 | the ring places |

R4 counts shafts at the end of its clock; R6 counts free places within 2 tiles of three places, and wins before its clock ends. The two hold missions are not won in the same way.

---

## R1. Porten / The gate (defence)

```toml
foe = "mandate"
clock = 720
buildings = ["minehead", "burrow", "shaft", "kettle"]
units = ["borer", "rider"]
win = ["time 720", "houses 1 minehead"]
lose = ["gone 1 minehead"]
map = """
................
..ssss..........
..ssss..........
..ssss...dd.....
.........dd.....
..........b.....
.......ss.......
cc..ccrrccc..ccc
................
....rr..........
....rr.......rr.
................
.......b........
................
...ss...........
................
"""
timetable = """
0    house minehead @base as minehead
0    house burrow @burrowat as burrow
0    unit 2 borer @sand
0    unit 2 rider @ridge
60   unit 2 trooper @south
60   march @base
60   say troopers
150  unit 1 bulwark @south as bulwark
150  march @base
150  say bulwarks
240  unit 2 trooper @south
240  march @base
240  say more
300  unit 1 hopper @behind as hopper
300  unit 2 trooper @behind
300  march @base
300  say hopper
390  unit 2 trooper @south
390  march @base
390  say again
480  unit 3 trooper @south
480  march @base
480  say four
540  unit 1 bulwark @south as bulwark2
540  march @base
540  say heavy
600  unit 1 petrel @south as petrel
600  march @base
600  say petrel
"""
[places]
base = [12, 4]
burrowat = [16, 4]
sand = [5, 5]
ridge = [13, 12]
south = [15, 28]
behind = [9, 9]
```

- **Day and hour**: D1 12:00, Minehome gate on the Rim. Clock 720 s (12 minutes). Sand 400, ours. Night 0.
- **Task**
  - da: `Hold porten, til skyggen|er gået een gang over havet.|Minen må ikke falde.`
  - en: `Hold the gate until the shade|has crossed the sea once.|The minehead must not fall.`
- **Briefing (Old Bo)**
  - screen 1, da: `Denne her står ved porten.|Mandatets folk kommer op ad randen.|De vil til åbningerne.`
  - screen 1, en: `This one stands at the gate.|Mandate troopers climb the rim.|They want the gaps.`
  - screen 2, da: `Porten står midt på randen.|Åbningerne mod vest og øst|er også veje. Hold dem åbne.`
  - screen 2, en: `The gate is mid-rim.|The gaps west and east|are roads too. Keep them open.`
  - screen 3, da: `Grav borerne ned. Sand kommer|hjem under jorden.|Det er ikke meget. Det er nok.`
  - screen 3, en: `Dig the borers in. Sand comes|home under the ground.|It is not much. It is enough.`
  - screen 4, da: `Rytterne er hurtige og dør let.|Brug dem mod de første,|og hold borerne i jorden.`
  - screen 4, en: `Riders are fast and die easily.|Use them on the first ones,|and keep the borers under.`
- **Places** (tiles x, y)
  - `base` (12, 4): the minehead.
  - `burrowat` (16, 4): the burrow.
  - `sand` (5, 5): where the borers are sent.
  - `ridge` (13, 12): where the riders wait and attack from.
  - `south` (15, 28): the south edge, where the Mandate troopers come up.
  - `behind` (9, 9): the landing behind the rim, for the hopper.
- **Start units**: `borer` 2 at `sand`; `rider` 2 at `ridge`.
- **Start buildings**: `minehead` at `base`; `burrow` at `burrowat`.
- **Allowed units**: `borer`, `rider`. **Allowed buildings**: `minehead`, `shaft`, `burrow`, `kettle`.
- **Enemy (Mandate)**: the timetable above gives the times. Troopers, bulwarks and a petrel come from `south` and march to `base`. At 300 s a `hopper` and `trooper` 2 are set down at `behind`. The hopper's flight is later.
- **Events** (the words said, from the timetable)
  - 60 s, da: `Astronauter ved porten.|Tæl dem.`
  - 60 s, en: `Troopers at the gate.|Count them.`
  - 150 s, da: `Et bolværk er på randvejen.|Det er langsomt og slår hårdt.`
  - 150 s, en: `A bulwark is on the rim road.|It is slow, and it hits hard.`
  - 240 s, da: `Flere astronauter kommer op.|Porten er ikke den eneste vej.`
  - 240 s, en: `More troopers come up the road.|The gate is not the only way.`
  - 300 s, da: `To astronauter kommer op bag randen.|Porten er ikke den eneste vej.`
  - 300 s, en: `Two troopers come up behind the rim.|The gate is not the only way.`
  - 390 s, da: `Syd-vejen er fuld igen.|Rytterne til porten.`
  - 390 s, en: `The south road is full again.|Riders, to the gate.`
  - 480 s, da: `Tre astronauter ved porten.|Hold borerne i jorden.`
  - 480 s, en: `Three troopers at the gate.|Keep the borers under.`
  - 540 s, da: `Et bolværk er på vejen.|Rytterne dør hurtigt mod det.`
  - 540 s, en: `A bulwark is on the road.|Riders die fast against it.`
  - 600 s, da: `En stormsvale står på syd-vejen.|Den skyder fra otte felter.`
  - 600 s, en: `A petrel stands on the south road.|It shoots from eight tiles.`
- **Win**: `time 720` and `houses 1 minehead`: at 720 s the minehead stands. **Lose**: `gone 1 minehead`: the minehead falls.
- **Surprise (300 s)**: the hopper and two troopers land behind the rim, so the gate is not the only way up.
- **Found on the wall (Corvane)**
  - da: `Portafgift: 1 astronaut, 40 sand. | Faktureret til begge sider.`
  - en: `Gate toll: 1 trooper, 40 sand. | Billed to both sides.`

---

## R2. Mørksandet / The dark sand (attack)

```toml
foe = "mandate"
clock = 1232
buildings = ["minehead", "burrow", "yard", "shaft", "kettle"]
units = ["borer", "rider", "ox"]
win = ["no-houses foe"]
lose = ["gone 1 minehead", "time 1232"]
map = """
...cssssssssssss
...cssssssssssss
...cssssssssssss
...cssssssssssss
...csssssddddsss
...cssssdddddddd
...cssssdddddddd
...rssssdddddddd
...rsssdddddddds
...csssssddddsss
...cssbssssssssb
...cssssbbssssss
...cssrrrrrrrrss
...cssrrrrrrrrss
...cssssssssssss
...cssssssssssss
"""
timetable = """
0    house minehead @base as minehead
0    house burrow @burrowat as burrow
0    unit 3 borer @fsand
0    unit 2 rider @gate
0    house refinery @refinery as refinery
0    house barracks @barracks as barracks
0    unit 2 hauler @haulers
0    unit 4 trooper @refspot
0    unit 2 mote @motes
60   say haulers
150  unit 2 trooper @barracks
150  say barracks
240  say yard
300  unit 1 bulwark @barracks as bulwark
300  march @refinery
300  say bulwark
600  unit 1 hopper @behind as hopper
600  unit 2 trooper @behind
600  march @base
600  say hopper
900  unit 2 trooper @barracks
900  march @base
900  say haulers2
"""
[places]
base = [2, 13]
burrowat = [2, 18]
yardat = [2, 22]
gate = [5, 15]
fsand = [10, 20]
refinery = [17, 11]
refspot = [18, 9]
barracks = [14, 25]
haulers = [19, 15]
motes = [16, 3]
behind = [4, 8]
```

- **Day and hour**: D2 12:00, Dark Sand, the Mandate refinery on the field. Clock 1 232 s (20 minutes 32 seconds). Sand 400, ours. Night 0. The Quorum motes are the third side (`third = true`).
- **Task**
  - da: `Ødelæg alle Mandatets bygninger|på Mørksandet.`
  - en: `Destroy every Mandate building|on the Dark Sand.`
- **Briefing (Signe Marr)**
  - screen 1, da: `Mørksandet er deres nu.|Vi har gravet under dem.|Helium kommer hjem.`
  - screen 1, en: `The dark sand is theirs now.|We dug under them.|The helium comes home.`
  - screen 2, da: `Deres raffinaderi står oven på os.|Høsterne kommer for at hente.|Lad dem komme.`
  - screen 2, en: `Their refinery stands on top of us.|The haulers come to fetch.|Let them come.`
  - screen 3, da: `Skrotpladsen laver okser.|En okse slår et hus hårdt.|Byg den nu.`
  - screen 3, en: `The scrapyard makes oxen.|An ox hits a house hard.|Build it now.`
  - screen 4, da: `Kvorums støvfnug er ved nordkanten.|De bærer sand og rører ikke ved os.|Lad dem være.`
  - screen 4, en: `Quorum motes are at the north edge.|They carry sand and leave us alone.|Leave them be.`
- **Places** (tiles x, y)
  - `base` (2, 13): the minehead.
  - `burrowat` (2, 18): the burrow.
  - `yardat` (2, 22): where the yard is built in the play.
  - `gate` (5, 15): the riders at the start.
  - `fsand` (10, 20): the dark sand where the borers start.
  - `refinery` (17, 11): the Mandate refinery.
  - `refspot` (18, 9): the troopers at the refinery at the start.
  - `barracks` (14, 25): the Mandate barracks.
  - `haulers` (19, 15): the Mandate haulers at the start.
  - `motes` (16, 3): the Quorum motes at the north edge.
  - `behind` (4, 8): the landing behind the minehead, for the hopper.
- **Start units**: `borer` 3 at `fsand`; `rider` 2 at `gate`. Mandate, at 0 s: `hauler` 2 at `haulers`, `trooper` 4 at `refspot`, `mote` 2 (third side) at `motes`.
- **Start buildings**: `minehead` at `base`; `burrow` at `burrowat`. Mandate, at 0 s: `refinery` at `refinery`, `barracks` at `barracks`.
- **Allowed units**: `borer`, `rider`, `ox`. **Allowed buildings**: `minehead`, `shaft`, `burrow`, `kettle`, `yard`.
- **Play** (shows that it can be won): build a `yard` at 2, 22; make 6 `ox`; send the oxen at the refinery and the barracks; the riders attack at the gate.
- **Enemy (Mandate)**: two troopers stand at `barracks` at 150 s, and a bulwark leaves `barracks` at 300 s for `refinery`. At 600 s a `hopper` and two troopers are set down at `behind` and march to `base`. At 900 s two troopers march from `barracks` to `base`. The hopper's flight is later.
- **Events** (the words said, from the timetable)
  - 60 s, da: `Høstere på Mørksandet.|Vores borere er under dem.`
  - 60 s, en: `Haulers on the dark sand.|Our borers are under them.`
  - 150 s, da: `Kasernen laver to astronauter.|De kommer ud ved plads 3.`
  - 150 s, en: `The barracks makes two troopers.|They come out at place 3.`
  - 240 s, da: `Skrotpladsen laver okser.|En okse slår et hus hårdt.`
  - 240 s, en: `The yard makes oxen.|An ox hits a building hard.`
  - 300 s, da: `Et bolværk forlader kasernen.|Det går mod Mørksandet.`
  - 300 s, en: `A bulwark leaves the barracks.|It goes for the dark sand.`
  - 600 s, da: `To astronauter kommer op|bag minen. Vend dig om.`
  - 600 s, en: `Two troopers come up|behind the minehead. Turn round.`
  - 900 s, da: `Raffinaderiet får kun lidt sand.|Hold øje med høsterne.`
  - 900 s, en: `The refinery gets little sand now.|Watch the haulers.`
- **Win**: `no-houses foe`: no Mandate building stands. **Lose**: `gone 1 minehead` (the minehead falls), or `time 1232` (the clock ends).
- **Surprise (600 s)**: the hopper's troopers land behind the minehead, so the army must turn back before the refinery falls.
- **Found in the refinery office (Corvane)**
  - da: `Raffinaderi 2, mørksand: | 14 helium pr. læs. | Faktureret til Mandatet.`
  - en: `Refinery 2, dark sand: | 14 helium a load. | Billed to the Mandate.`

---

## R3. Sidste Plads / The last pad (getting somebody out, no base)

```toml
foe = "mandate"
clock = 1200
buildings = []
units = ["mole", "rider"]
win = ["at 1 mole @pad"]
hold = 60
lose = ["gone 1 mole", "time 1200"]
map = """
................
...ssss.........
..ssssss........
..sssss.........
................
................
................
cc..ccc..ccc..cc
................
...bbb..........
...bb.......rrr.
...bbbb....r..r.
........b..r..r.
...........rrrr.
................
................
"""
timetable = """
0    unit 1 mole @start as mole
0    unit 2 rider @start
0    unit 3 trooper @patrol
60   say signe
120  unit 1 watcher @eye as watcher
120  say watcher
150  unit 2 trooper @landing
150  say landing
180  unit 3 trooper @eastgap
180  unit 2 trooper @road
180  say eastgap
200  say shade
280  unit 2 trooper @pad
280  say pad
"""
[places]
start = [5, 12]
pad = [25, 23]
patrol = [10, 20]
landing = [15, 28]
eye = [26, 10]
eastgap = [26, 16]
road = [8, 26]
mid = [21, 17]
```

- **Day and hour**: D3 18:00, Minehome and the Rim. Clock 1 200 s (20 minutes). Sand 0. No base: nothing may be built. Night 37. The Quorum's watcher and the Mandate are the enemy (`third = true`).
- **Task**
  - da: `Led Signe sikkert til Sidste Plads|i muldvarpen. Undgå øståbningen.`
  - en: `Get Signe alive to the Last Pad|in the mole. Avoid the east gap.`
- **Briefing (Signe Marr)**
  - screen 1, da: `Jeg har set Jorden gennem en hjelm.|Nu vil jeg tale på en åben kanal.|Det er imod listen.`
  - screen 1, en: `I have seen Earth through a helmet.|I want to talk on an open channel.|That breaks the list.`
  - screen 2, da: `Muldvarpen tager Signe.|To ryttere venter ved randen.|Fra veståbningen til Sidste Plads.`
  - screen 2, en: `The mole takes Signe.|Two riders wait at the rim.|Via the west gap to the Last Pad.`
  - screen 3, da: `Øståbningen er tæt på vejen.|Midteråbningen er stille.|Brug den, hvis du kan.`
  - screen 3, en: `The east gap is close to the road.|The middle gap is quiet.|Use it if you can.`
  - screen 4, da: `Mandatets astronauter patruljerer.|I skyggen ser de to felter mindre.|Vent på skyggen.`
  - screen 4, en: `Mandate troopers patrol in pairs.|In shade they see 2 tiles less.|Wait for the shade.`
- **Places** (tiles x, y)
  - `start` (5, 12): the mole and the two riders, just north of the west rim gap.
  - `pad` (25, 23): the Last Pad, a rock ring in the south-east. The goal.
  - `patrol` (10, 20): the troopers patrol the Boulder Field.
  - `landing` (15, 28): the Mandate landing, south edge.
  - `eye` (26, 10): where the Quorum watcher stands.
  - `eastgap` (26, 16): the east rim gap, close to the Mandate road.
  - `road` (8, 26): the Mandate road.
  - `mid` (21, 17): the middle rim gap, quiet.
- **Start units**: `mole` 1 at `start` (Signe is in it; she is a passenger, and a passenger is later); `rider` 2 at `start`. Mandate, at 0 s: `trooper` 3 at `patrol`.
- **Start buildings**: none.
- **Allowed units**: `mole`, `rider`. **Allowed buildings**: none.
- **Enemy (Mandate and one Quorum watcher)**: the timetable above gives the times. The watcher (the Quorum's Øje) is at `eye` from 120 s. Troopers come to `landing`, `eastgap`, `road` and `pad`. The mole walks through the rim gaps, since there are no tunnels yet.
- **Events** (the words said, from the timetable)
  - 60 s, da: `Signe er i muldvarpen.|To ryttere venter ved randen.`
  - 60 s, en: `Signe is in the mole.|Two riders wait at the rim.`
  - 120 s, da: `Et Kvorum-øje ser randen.|Øståbningen er registreret.`
  - 120 s, en: `A Quorum eye sees the rim.|The east gap is counted.`
  - 150 s, da: `To astronauter kommer op|ved sydkanten.`
  - 150 s, en: `Two troopers come up|at the south edge.`
  - 180 s, da: `Astronauter går til øståbningen.|De står der og holder øje.`
  - 180 s, en: `Troopers walk to the east gap.|They stand there and watch.`
  - 200 s, da: `Skyggen er over randen.|Gå nu.`
  - 200 s, en: `The shade is over the rim.|Go now.`
  - 280 s, da: `To astronauter står på Sidste Plads.|Hold muldvarpen væk.`
  - 280 s, en: `Two troopers wait at the Last Pad.|Keep the mole off them.`
- **Win**: `at 1 mole @pad` with `hold = 60`: the mole stands at `pad` for 60 seconds before the clock ends. **Lose**: `gone 1 mole`, or `time 1200`.
- **Surprise (120 s)**: the watcher sees the east gap, so the road there is watched.
- **Shade**: `night` is 37 in the file. The scene says that in the shade the Mandate sees 2 tiles less, and it says: wait for the shade.

---

## R4. Mastefeltet / The masts field (hold)

```toml
foe = "quorum"
clock = 1440
buildings = ["minehead", "shaft", "burrow", "yard", "kettle"]
units = ["borer", "rider", "ox"]
win = ["time 1440"]
lose = ["gone 2 sh4 sh5 sh6"]
map = """
........b....b..
..b..b....b.....
....b.b....b..bb
.b.....bssbb....
........ssss....
ccccccccrccccccc
................
................
................
....rr..r.......
................
...........sss..
..........sssss.
................
................
................
"""
timetable = """
0    house minehead @mh as mh
0    house burrow @burrowat
0    house yard @yardat
0    house shaft @p4 as sh4
0    house shaft @p5 as sh5
0    house shaft @p6 as sh6
0    house mast @p1
0    house mast @p2
0    house mast @p3
0    house mast @p7
0    house lattice @lat
0    unit 2 borer @sandat
0    unit 2 ox @p5
0    unit 2 rider @p5
0    move @p5
0    unit 2 stilt @p7
0    attack @p7
0    unit 4 spark @p7 as sparks
0    say masts
60   unit 2 stilt @p7
60   unit 1 lance @p7
139  dust 16,10
139  say mole
200  unit 1 watcher @p8
200  say watcher
300  attack @field
300  unit 1 relay @p8
300  say relay
554  stone 90 @p3
554  say stone
800  unit 4 spark @p7
800  unit 2 lance @p7 as lances
800  attack @p4
800  say wave
1000 unit 2 stilt @p7 as stilts
1000 attack @p6
1000 say stilts
1400 say dawn
"""
[places]
p1 = [6, 3]
p2 = [16, 3]
p3 = [26, 3]
p4 = [6, 7]
sandat = [19, 8]
p5 = [16, 7]
p6 = [26, 7]
p7 = [16, 28]
p8 = [16, 14]
field = [16, 9]
lat = [18, 27]
burrowat = [4, 2]
mh = [10, 7]
yardat = [22, 2]
```

- **Day and hour**: D5 22:40 to D6 03:00, the Masts Field on the north side. Clock 1 440 s (0 s = 22:40; 1 440 s = 03:00). Sand 400, ours. Night 0. The enemy is the Quorum, and the Mandate stone is the third side (`third = true`).
- **Task**
  - da: `Hold mindst to skakter under feltet|til kl. 03:00.`
  - en: `Keep at least two field shafts|standing until 03:00.`
- **Briefing (Old Bo)**
  - screen 1, da: `Denne her tæller navnene.|I natten ser alle et felt mindre.`
  - screen 1, en: `This one counts the names.|At night everybody sees|one tile less.`
  - screen 2, da: `Masterne er Kvorums eneste hær.|Bryd signalet, så kravler de.|Mast 3 står for tæt på skakterne.`
  - screen 2, en: `The masts are the Quorum's army.|Break the signal, and they crawl.|Mast 3 stands too close to shafts.`
  - screen 3, da: `En sten fra Mandatet kommer.|Vi kan ikke standse det.|Hold skakterne, mens mast 3 falder.`
  - screen 3, en: `A Mandate stone is coming.|We cannot stop it.|Hold the shafts while Mast 3 falls.`
  - screen 4, da: `Skakterne står i en række.|Hold mindst to af dem.|Det er nok.`
  - screen 4, en: `The shafts stand in a row.|Keep at least two of them.|That is enough.`
- **Places** (tiles x, y)
  - `p1` (6, 3): the Quorum's Mast 1 site.
  - `p2` (16, 3): the Quorum's Mast 2 site.
  - `p3` (26, 3): the Quorum's Mast 3 site.
  - `p4` (6, 7): field shaft 4, standing at the start.
  - `p5` (16, 7): field shaft 5, standing at the start.
  - `p6` (26, 7): field shaft 6, standing at the start.
  - `p7` (16, 28): the Quorum's road in the south, with its mast and its army.
  - `p8` (16, 14): the relay place, south of the rim.
  - `field` (16, 9): where our army gathers.
  - `sandat` (19, 8): where the borers are put.
  - `lat` (18, 27): the lattice beside the mast at `p7`.
  - `burrowat` (4, 2), `mh` (10, 7), `yardat` (22, 2): the burrow, the minehead and the yard.
- **Start units**: `borer` 2 at `sandat`; `ox` 2 and `rider` 2 at `p5` (moved to `p5`). Quorum, at 0 s: `spark` 4 and `stilt` 2 at `p7`, attacking.
- **Start buildings**: `minehead` at `mh`; `burrow` at `burrowat`; `yard` at `yardat`; `shaft` at `p4`, `p5` and `p6`. Quorum, at 0 s: `mast` at `p1`, `p2`, `p3` and `p7`; `lattice` at `lat`.
- **Allowed units**: `borer`, `rider`, `ox`. **Allowed buildings**: `minehead`, `shaft`, `kettle`, `burrow`, `yard`.
- **Enemy (Quorum)**: the timetable above gives the times. The stone at 554 s falls on the mast at `p3`. The second wave comes up at 800 s and the last stilts at 1 000 s.
- **Events** (the words said, from the timetable)
  - 0 s, da: `Masterne er Kvorums eneste hær.|Bryd signalet, så kravler de.`
  - 0 s, en: `The masts are the Quorum's army.|Break the signal, and they crawl.`
  - 139 s, da: `Åbningen ved marken er åben.`
  - 139 s, en: `The rim gap by the field is open.`
  - 200 s, da: `Et Øje ser feltet.|Hold skakterne oppe.`
  - 200 s, en: `A watcher sees the field.|Keep the shafts standing.`
  - 300 s, da: `Et relæ bærer signalet|over randen.`
  - 300 s, en: `A relay carries the signal|over the rim.`
  - 554 s, da: `En sten fra Mandatet kommer.|Mast 3 falder for den.`
  - 554 s, en: `A Mandate stone is coming.|Mast 3 falls for it.`
  - 800 s, da: `Gnist og lanse kommer igennem.|Hold skakterne.`
  - 800 s, en: `Spark and lance come through.|Hold the shafts.`
  - 1000 s, da: `To stylter til kommer nordpå.|Skakterne skal holde.`
  - 1000 s, en: `Two more stilts come north.|The shafts must hold.`
  - 1400 s, da: `Kl. 03:00 nærmer sig. Natten går.|Tæl skakterne.`
  - 1400 s, en: `03:00 is near. The night is going.|Count the shafts.`
- **Win**: `time 1440`: at 1 440 s the clock ends and the mission is won. **Lose**: `gone 2 sh4 sh5 sh6`: two of the three field shafts are destroyed. The shafts are the names `sh4`, `sh5` and `sh6`.
- **Surprise (554 s)**: the stone falls on the mast at `p3`, and the Quorum's second wave comes at 800 s.
- **Shade**: `night` is 0 in the file. The scene says that at night everybody sees one tile less.
- **Found on the mast (Corvane)**
  - da: `Mast 3 faktura: 50 sand, Kvorum. | Mast 1 og 2 solgt til begge sider.`
  - en: `Mast 3 invoice: 50 sand to Quorum. | Masts 1 and 2 sold to both sides.`

---

## R5. Fakturaen / The invoice (getting something out)

```toml
foe = "mandate"
clock = 1200
buildings = ["minehead", "shaft", "burrow", "yard", "kettle", "den"]
units = ["borer", "rider", "ox"]
win = ["at 1 ledger @s1"]
lose = ["gone 1 ledger", "time 1200"]
map = """
................
................
....ssssss......
....ssssss......
..dddddddd......
..dddddddd.bb...
..dddddddd......
cccc.ccccccc.ccc
................
....rrrr........
....rrrr........
................
..dddddddddd....
..dddddddddd....
........ssss....
................
"""
timetable = """
0    house minehead @base as minehead
0    house burrow @burrowat as burrow
0    house shaft @s1
0    house shaft @s2
0    unit 4 trooper @ramp
0    attack @ramp
0    unit 2 borer @sand
0    move @sand
0    unit 2 rider @base
0    move @base
0    unit 1 ox @ramp as ledger
60   say ortiz
400  unit 2 trooper @road
400  say road
1000 say lagune
"""
[places]
base = [4, 2]
burrowat = [8, 2]
sand = [10, 6]
ramp = [10, 18]
s1 = [8, 14]
s2 = [24, 14]
road = [20, 20]
```

- **Day and hour**: D7 14:00, Dark Sand edge, the Corvane ramp. Clock 1 200 s: the Lagune leaves at 18:00. Sand 400, ours. Night 0. Third side: `third = true`.
- **Task**
  - da: `Få hovedbogen ned i en skakt|før Lagunen går kl. 18.`
  - en: `Get the ledger into a shaft|before the Lagune leaves at 18:00.`
- **Briefing (Signe Marr)**
  - screen 1, da: `Hovedbogen står på rampen.|Corvane skriver os ned også.|Vi tager den.`
  - screen 1, en: `The ledger sits on the ramp.|Corvane writes us down too.|We take it.`
  - screen 2, da: `Adu har fire mand ved rampen.|Han lovede: ingen skud mod skakter.|Vi regner med det.`
  - screen 2, en: `Adu has four men at the ramp.|He promised: no fire at shafts.|We count on that.`
  - screen 3, da: `En rytter kan bære kassen.|Stå stille, mens den løftes.|Så ind i skakten.`
  - screen 3, en: `A rider can carry the crate.|Stand still while it is lifted.|Then into the shaft.`
  - screen 4, da: `Hovedbogen skal væk før Lagunen.|Tiden går, og sandet kommer hjem.|Lad borerne arbejde.`
  - screen 4, en: `The ledger goes before the Lagune.|Time runs, and the sand comes home.|Let the borers work.`
- **Places** (tiles x, y)
  - `base` (4, 2): the minehead.
  - `burrowat` (8, 2): the burrow.
  - `sand` (10, 6): where the borers are sent.
  - `ramp` (10, 18): the Corvane ramp. The Mandate's four troopers hold it, and the ledger starts here.
  - `s1` (8, 14): shaft 1, on the rim, west. The goal: the ledger must be within 2 tiles of it.
  - `s2` (24, 14): shaft 2, on the rim, east.
  - `road` (20, 20): the Mandate road, where two troopers come at 400 s.
- **Start units**: `borer` 2 at `sand`; `rider` 2 at `base`; `ox` 1 at `ramp`, named `ledger`. The ledger is an ox in the file. Mandate, at 0 s: `trooper` 4 at `ramp`, attacking.
- **Start buildings**: `minehead` at `base`; `burrow` at `burrowat`; `shaft` at `s1` and `s2`.
- **Allowed units**: `borer`, `rider`, `ox`. **Allowed buildings**: `minehead`, `shaft`, `burrow`, `yard`, `kettle`, `den`.
- **Enemy (Mandate)**: the timetable above gives the times. The troopers hold the ramp; two more come to `road` at 400 s. The crate that a hauler carries, the Hammer and the whisper's take-over are later.
- **Events** (the words said, from the timetable)
  - 60 s, da: `Ortiz: I henhold til aftalen|faktureres havet.`
  - 60 s, en: `Ortiz: As per our agreement,|the sea is billed.`
  - 400 s, da: `To astronauter kommer op ad vejen.|De holder øje med skakten.`
  - 400 s, en: `Two troopers come up the road.|They watch the shaft.`
  - 1000 s, da: `Lagunen begynder at laste.|Ca. 200 sekunder tilbage.`
  - 1000 s, en: `The Lagune starts loading.|About 200 seconds left.`
- **Win**: `at 1 ledger @s1`: the ledger is within 2 tiles of `s1` before the clock ends. **Lose**: `gone 1 ledger`, or `time 1200`.
- **Play** (shows that it can be won): the army attacks the ramp until no Mandate unit is within 4 tiles of it; then, at 420 s, the ledger is sent to `s1`.
- **Found in the Corvane ledger (page 14)**
  - da: `Hovedbog s. 14: Minen, aktiv, 2049. | Pladser: 60, usolgt.`
  - en: `Ledger p. 14: Minehome, asset, 2049. | Seats: 60, unsold.`

---

## R6. Ringen / The ring (hold)

```toml
foe = "mandate"
clock = 904
buildings = ["minehead", "shaft", "burrow", "yard", "kettle", "den", "nailer"]
units = ["borer", "rider", "ox", "thrower", "mole", "whisper"]
win = ["time 896", "free 2 @p1", "free 2 @p2", "free 2 @p3"]
lose = ["time 904", "gone 1 minehead"]
map = """
................
................
....rrrrrrrr....
....r......r....
....r......r....
....r......r....
....rrrr..rr....
................
..ssss..........
..ssss..........
................
cccccccc.ccccccc
................
.rrrr...........
.rrrr...........
................
"""
timetable = """
0    house minehead @p4 as minehead
0    house burrow @burrowat as burrow
0    house yard @yardat
0    unit 4 trooper @p6
0    attack @p6
0    unit 2 rider @p4
0    move @p4
0    unit 2 ox @p4
0    move @p4
0    unit 2 borer @sandat
0    unit 1 thrower @p4
0    unit 1 mole @p4
0    unit 1 whisper @p4
0    move @p4
60   say ship
200  unit 4 trooper @p5
200  attack @p5
200  say hop
300  unit 2 bulwark @p6
300  move @p5
450  stone 90 @p2
450  say stone
500  unit 4 trooper @p1
500  attack @p1
650  unit 1 petrel @p5
650  attack @p2
650  say petrel
"""
[places]
p1 = [12, 7]
p2 = [16, 9]
p3 = [20, 7]
p4 = [14, 18]
p5 = [22, 26]
p6 = [4, 27]
rimgap = [16, 22]
burrowat = [22, 18]
yardat = [18, 18]
sandat = [8, 18]
mid = [16, 10]
```

- **Day and hour**: D9 16:00, the Last Pad. The names are read; the ship comes and leaves empty. Clock 904 s. The win is looked at first, at 896 s: that is the step of 8 s nearest to the 900 s of the story. Sand 400, ours. Night 0. Third side: `third = true`.
- **Task**
  - da: `Hold de tre pladser på ringen fri|for Mandatet i femten minutter,|mens navnene læses.`
  - en: `Keep the three ring places clear|of Mandate units for 15 minutes,|while the names are read.`
- **Briefing (Old Bo)**
  - screen 1, da: `Skibet kommer, og det går tomt.|Navnene læses, et efter et.|Denne her står på ringen igen.`
  - screen 1, en: `The ship comes and leaves empty.|The names are read, one by one.|This one stands on the ring again.`
  - screen 2, da: `Mandatets astronauter kommer op.|Vi har tre pladser. Hold dem.|Ingen skyder efter børn.`
  - screen 2, en: `Mandate troopers come up here.|We have three places. Hold them.|Nobody shoots at children.`
  - screen 3, da: `Vesna læser hvert navn to gange.|Det tager længere end skibet.|Det er meningen.`
  - screen 3, en: `Vesna reads each name twice.|It takes longer than the ship.|That is the point.`
  - screen 4, da: `En sten fra Mandatet rammer plads 2.|Vi holder de to andre pladser.|Hold dem.`
  - screen 4, en: `A Mandate stone hits place 2.|We hold the other two places.|Hold them.`
- **Places** (tiles x, y)
  - `p1` (12, 7): ring place 1, inside the rock ring.
  - `p2` (16, 9): ring place 2, inside the rock ring. The stone lands here at 450 s.
  - `p3` (20, 7): ring place 3, inside the rock ring.
  - `p4` (14, 18): the minehead site, south of the ring. Our army starts here.
  - `p5` (22, 26): the Mandate's landing, south of the rim.
  - `p6` (4, 27): the Landing Ridge, where the Mandate starts.
  - `mid` (16, 10): the middle of the ring.
  - `rimgap` (16, 22): the gap in the rim.
  - `burrowat` (22, 18), `yardat` (18, 18), `sandat` (8, 18): the burrow, the yard and the borers' sand.
- **Start units**: `borer` 2 at `sandat`; `rider` 2, `ox` 2, `thrower` 1, `mole` 1 and `whisper` 1 at `p4`. Mandate, at 0 s: `trooper` 4 at `p6`, attacking.
- **Start buildings**: `minehead` at `p4`; `burrow` at `burrowat`; `yard` at `yardat`. No shaft stands at the start.
- **Allowed units**: `borer`, `rider`, `ox`, `thrower`, `mole`, `whisper`. **Allowed buildings**: `minehead`, `shaft`, `burrow`, `yard`, `kettle`, `den`, `nailer`.
- **Enemy (Mandate)**: the timetable above gives the times. Troopers are set down at `p5` at 200 s and at `p1` at 500 s; two bulwarks are set down at `p6` at 300 s and move to `p5`; a petrel stands at `p5` at 650 s and shoots at `p2`. The hoppers' flight is later.
- **Events** (the words said, from the timetable)
  - 60 s, da: `Skibet er på radaren.|Det er tomt, og det kommer.`
  - 60 s, en: `The ship is on the radar.|It is empty, and it is coming.`
  - 200 s, da: `Mandatets astronauter kommer op.|Vi har tre pladser. Hold dem.`
  - 200 s, en: `Mandate troopers come up here.|We have three places. Hold them.`
  - 450 s, da: `En sten fra Mandatet rammer plads 2.|Vi holder de to andre pladser.`
  - 450 s, en: `A Mandate stone hits place 2.|We hold the other two places.`
  - 650 s, da: `En stormsvale står på syd-siden.|Den skyder fra otte felter.`
  - 650 s, en: `A petrel stands on the south side.|It shoots from eight tiles.`
- **Win**: `time 896`, `free 2 @p1`, `free 2 @p2`, `free 2 @p3`: at 896 s no Mandate unit is within 2 tiles of any of the three ring places. **Lose**: `time 904`, or `gone 1 minehead`.
- **Surprise (450 s)**: the stone hits `p2` with 90 damage, scripted. The Mass Driver that throws it is later.

---

## Later (not in the core yet)
- The ledger's crate is lifted by a rider and carried by a hauler (R5). The file makes the ledger an ox.
- A passenger in the mole, Signe (R3). The file has the mole alone.
- The hoppers' flight (R1, R2, R3, R6). The files set their troopers down at a place.
- The mole's digging, and the shafts as one network (R3, R4, R5, R6).
- The whisper's take-over of a hauler (R5), and ambush: a rider that stands still is hard to see (R3, R5).
- The Deep Hammer's shot (R5) and the Mass Driver (R6). The files use a scripted `stone` and a `dust` line.
- The kettle's use of helium, and the cracks in shafts (R4).
