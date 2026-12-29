# Mare Nox: the campaign of the Remnant (De Efterladte)

Six missions, R1 to R6, of 10 to 25 minutes each. Speakers: **Old Bo** ("this one") and **Signe Marr**. Every text is Danish and English. A text screen is at most 3 lines of 36 signs, and `|` ends a line. Times are sea time (`docs/WORLD.md`, section 1) or the mission's seconds from its start (s).

The rules are in `missions/remnant-1.toml` to `missions/remnant-6.toml` (format: `missions/README.md`). Under each mission heading the first block is copied from its file: the keys `foe`, `clock`, `buildings`, `units`, `win`, `hold` (0 where the file gives none), `lose`, `map`, `places` and `timetable`. The texts are copied from the file and from `scenes/remnant-*.scene`. `tools/check_missions.py` checks this page against the files.

## Conventions
- **Map**: 16 x 16 letters, each letter 2 x 2 tiles, so 32 x 32 tiles, north at the top. `.` dust, `s` sand, `d` dark sand, `r` rock, `b` boulder, `c` crater rim, `i` ice. Tile row and column 0 and 31 are walls. The rim stops legs and wheels.
- **Places** are named in the file (`[places]`, tiles as x, y from the west and the north). Some words say "place 2" (R6). That number is not in the file, which names places only; the words are kept as they are in the file or the scene.
- **Night**: `night` is the row of the night at the start (`missions/README.md`). R3 starts with 37; the others with 0. The dark seconds that an older version of this page gave came from the 64-row band of `docs/WORLD.md`. They do not belong to these 32-row files and are not given here.
- **Clock**: `clock` is the time the player sees count down, in seconds. It ends nothing; the win and lose lines do. R4 runs one mission second as 13.54 sea seconds (0 s = 22:40), so 1 152 s is 03:00 (dawn). R5 runs one mission second as 12 sea seconds, so 1 200 s is 14:00 to 18:00.
- **Not in the core yet** (`core/README.md`, last section): boulders that block the view, the kettle's use of helium, a watcher that shows mines. The core has tunnels, the mole's digging, ambush, the Whisper's take-over, mines, the hopper's flight, the Deep Hammer and breaking boulders; the files place shafts as buildings, and a hopper or a hauler with a crate is set down or set moving by the timetable.

## The six missions

| No. | Name (da / en) | Kind | Way to win | Clock and day | New thing |
|---|---|---|---|---|---|
| R1 | Porten / The gate | defence | time 600 with the minehead standing | 600 s, D1 12:00 | the borer dig-in |
| R2 | Mørksandet / The dark sand | attack | no Mandate building stands | 1232 s, D2 12:00 | the yard and the ox |
| R3 | Sidste Plads / The last pad | getting somebody out, no base | a mole on the pad with the pad free for 60 s, not before 300 s | 1200 s, D3 18:00 | the Mandate's guard, the Quorum watcher, two waves |
| R4 | Mastefeltet / The masts field | hold | time 1152 with two field shafts standing | 1152 s, D5 22:40 | the Quorum's masts and their army |
| R5 | Fakturaen / The invoice | getting something out | the ledger is within 2 tiles of shaft 1 | 1200 s, D7 14:00 | nothing new in the file; the crate is not in the core, and the file does not use the Hammer |
| R6 | Ringen / The ring | hold | the three ring places free for 60 s, from time 600 | 1200 s, D9 16:00 | the ring places; the ship comes over them |

R4 counts shafts at the end of its clock; R6 counts free places within 2 tiles of three places, and wins before its clock ends. The two hold missions are not won in the same way.

---

## R1. Porten / The gate (defence)

```toml
foe = "mandate"
clock = 600
buildings = ["minehead", "burrow", "shaft", "kettle", "yard"]
units = ["borer", "rider", "ox"]
win = ["time 600", "houses 1 minehead"]
hold = 0                     # the file gives none: 0
lose = ["gone 1 minehead", "time 608"]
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
60   unit 1 trooper @south
60   unit 1 trooper @behind
60   march @base
60   say troopers
150  unit 1 trooper @south
150  unit 1 trooper @behind
150  march @base
150  say pair
240  unit 1 trooper @south
240  unit 1 trooper @behind
240  march @base
240  say more
300  unit 1 hopper @behind as hopper
300  unit 2 trooper @behind
300  march @base
300  say hopper
390  unit 1 trooper @south
390  unit 1 trooper @behind
390  march @base
390  say again
480  unit 2 trooper @south
480  unit 1 trooper @behind
480  march @base
480  say four
"""
[places]
base = [12, 4]
burrowat = [16, 4]
sand = [5, 5]
ridge = [13, 12]
south = [15, 28]
behind = [9, 9]
```

- Clock: 600 s (ten minutes). The player sees it count down. It ends nothing; the win line does.
- Start: `borer` x2, `rider` x2, `minehead` x1, `burrow` x1, 400 sand.
- Allowed units: `borer`, `ox`, `rider`.
- Allowed buildings: `minehead`, `shaft`, `burrow`, `kettle`, `yard`.
- Places: `base` (12, 4), `burrowat` (16, 4), `sand` (5, 5), `ridge` (13, 12), `south` (15, 28), `behind` (9, 9)
- Win: `time 600`, `houses 1 minehead`: at 600 s the minehead stands.
- Lose: `gone 1 minehead`, `time 608`: the minehead falls, or the clock ends first. The win at 600 s comes before time 608, so that part is not reached.
- Day and hour: D1 12:00, Minehome gate on the Rim. Night 0.
- Task
  - da: "Ryttere til porten først.|Porten er klippegabet i randen.|Hold den, til uret er nul."
  - en: "Riders to the gate first.|The gate is the rock gap in the rim.|Hold it until the clock is at 0."
- Briefing (Old Bo)
  - side (first in the scene), da: "Du leder De Efterladte.|Vi graver, gemmer os og genbruger."
  - side (first in the scene), en: "You lead the Remnant.|We dig, hide and reuse."
  - screen 1, da: "Du leder De Efterladte.|Vi graver, gemmer os og genbruger."
  - screen 1, en: "You lead the Remnant.|We dig, hide and reuse."
  - screen 2, da: "Denne her står ved porten.|Mandatets folk kommer op ad randen.|De vil til åbningerne."
  - screen 2, en: "This one stands at the gate.|Mandate troopers climb the rim.|They want the gaps."
  - screen 3, da: "Porten står midt på randen.|Åbningerne mod vest og øst|er også veje. Hold dem åbne."
  - screen 3, en: "The gate is mid-rim.|The gaps west and east|are roads too. Keep them open."
  - screen 4, da: "Grav borerne ned. Sand kommer|hjem under jorden.|Det er ikke meget. Det er nok."
  - screen 4, en: "Dig the borers in. Sand comes|home under the ground.|It is not much. It is enough."
  - after screen 4, da: "Rytterne er hurtige og dør let.|Brug dem mod de første,|og hold borerne i jorden."
  - after screen 4, en: "Riders are fast and die easily.|Use them on the first ones,|and keep the borers under."
- Text when won
  - da: "Skyggen er gået over havet.|Minen står."
  - en: "The shade has crossed the sea.|The minehead stands."
- Text when lost
  - da: "Minen er faldet.|Åbningerne står åbne for dem."
  - en: "The minehead has fallen.|The gaps are open to them."
- What the places are: `base` is the minehead; `burrowat` the burrow; `sand` where the borers are sent; `ridge` where the riders wait and attack from; `south` the south edge, where the Mandate troopers come up; `behind` the landing behind the rim, for the hopper.
- Enemy (Mandate): the timetable above gives the times. Troopers come from `south` at 60, 150, 240, 390 and 480 s and march to `base`: one each time, two at 480 s. At each of those times one more trooper comes to `behind`, by the other road. At 300 s a hopper and two troopers are set down at `behind`. The timetable sets the hopper down; its flight is not played.
- Events (the words said, from the timetable)
  - 60 s, da: "Astronauter ved porten.|Tæl dem."
  - 60 s, en: "Troopers at the gate.|Count them."
  - 150 s, da: "To astronauter mere kommer op.|Rytterne til porten."
  - 150 s, en: "Two more troopers come up the road.|Riders, to the gate."
  - 240 s, da: "Flere astronauter kommer op.|Porten er ikke den eneste vej."
  - 240 s, en: "More troopers come up the road.|The gate is not the only way."
  - 300 s, da: "En hopper bringer to astronauter.|De kommer op bag randen.|Porten er ikke den eneste vej."
  - 300 s, en: "A hopper brings two troopers.|They come up behind the rim.|The gate is not the only way."
  - 390 s, da: "Sydvejen er fuld igen.|Rytterne til porten."
  - 390 s, en: "The south road is full again.|Riders, to the gate."
  - 480 s, da: "Tre astronauter ved porten.|Hold ryttere ved porten."
  - 480 s, en: "Three troopers at the gate.|Keep the riders on the gate."
- Surprise (300 s): the hopper and two troopers land behind the rim, so the gate is not the only way up.
- Found on the wall (Corvane)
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
hold = 0                     # the file gives none: 0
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
0    unit 2 trooper @refspot
0    attack @refspot
0    house minehead @base as minehead
0    house burrow @burrowat as burrow
0    unit 3 borer @fsand
0    unit 2 rider @gate
0    house refinery @refinery as refinery
0    house barracks @barracks as barracks
0    house gatekeeper @gk1
0    house gatekeeper @gk2
0    house gatekeeper @gk3
0    unit 2 hauler @haulers
0    unit 2 mote @motes
60   say haulers
150  unit 1 trooper @barracks
150  march @refinery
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
gk1 = [20, 13]
gk2 = [23, 20]
gk3 = [13, 9]
behind = [4, 8]
```

- Clock: 1232 s (20 minutes 32 seconds). The clock ends nothing; the win line does.
- Start: `borer` x3, `rider` x2, `minehead` x1, `burrow` x1, 400 sand.
- Allowed units: `borer`, `rider`, `ox`.
- Allowed buildings: `minehead`, `shaft`, `burrow`, `kettle`, `yard`.
- Places: `base` (2, 13), `burrowat` (2, 18), `yardat` (2, 22), `gate` (5, 15), `fsand` (10, 20), `refinery` (17, 11), `refspot` (18, 9), `barracks` (14, 25), `haulers` (19, 15), `motes` (16, 3), `gk1` (20, 13), `gk2` (23, 20), `gk3` (13, 9), `behind` (4, 8)
- Win: `no-houses foe`: no Mandate building stands.
- Lose: `gone 1 minehead`, `time 1232`: the minehead falls, or the clock ends first.
- Day and hour: D2 12:00, Dark Sand, the Mandate refinery on the field. Night 0. The Quorum motes are the third side (`third = true`).
- Task
  - da: "Byg skrotplads først.|Okser bryder portvagterne.|Så ødelæg Mandatets huse."
  - en: "Build a Scrapyard first.|Its oxen break gatekeepers.|Then raze all Mandate houses."
- Briefing (Signe Marr)
  - screen 1, da: "Det mørke sand er deres nu.|Vi har gravet under dem.|Helium kommer hjem."
  - screen 1, en: "The dark sand is theirs now.|We dug under them.|The helium comes home."
  - screen 2, da: "Deres raffinaderi står oven på os.|Høsterne kommer for at hente.|Lad dem komme."
  - screen 2, en: "Their refinery stands on top of us.|The haulers come to fetch.|Let them come."
  - screen 3, da: "Skrotpladsen laver okser.|En okse slår et hus hårdt.|Byg den nu."
  - screen 3, en: "The Scrapyard makes oxen.|An ox hits a building hard.|Build it now."
  - screen 4, da: "Kvorums støvfnug er ved nordkanten.|De bærer sand og rører ikke ved os.|Lad dem være."
  - screen 4, en: "Quorum motes are at the north edge.|They carry sand and leave us alone.|Leave them be."
- Text when won
  - da: "Intet Mandathus står tilbage.|Det mørke sand er vores nu."
  - en: "No Mandate house is left.|The dark sand is ours now."
- Text when lost
  - da: "Minen er faldet.|Eller tiden er ude.|Mandatet holder mørkt sand."
  - en: "The minehead has fallen.|Or the time is up.|The Mandate holds the dark sand."
- What the places are: `base` the minehead; `burrowat` the burrow; `yardat` where the yard is built in the play; `gate` the riders at the start; `fsand` the dark sand where the borers start; `refinery` and `refspot` the Mandate refinery and its troopers; `barracks` the Mandate barracks; `haulers` the Mandate haulers; `motes` the Quorum motes at the north edge; `behind` the landing behind the minehead.
- Start, Mandate, at 0 s: `hauler` 2 at `haulers`, `trooper` 2 at `refspot`, `mote` 2 (third side) at `motes`, `refinery` at `refinery`, `barracks` at `barracks`.
- Play (shows that it can be won): build a yard at `yardat`, make 6 oxen, send them at the refinery and the barracks; the riders attack at the gate.
- Enemy (Mandate): one trooper stands at `barracks` at 150 s, and a bulwark leaves `barracks` at 300 s for `refinery`. At 600 s a hopper and two troopers are set down at `behind` and march to `base`. At 900 s two troopers march from `barracks` to `base`. The timetable sets the hopper down; its flight is not played.
- Events (the words said, from the timetable)
  - 60 s, da: "Høstere på mørkt sand.|Vores borere arbejder ved dem."
  - 60 s, en: "Haulers on the dark sand.|Our borers work beside them."
  - 150 s, da: "Kasernen laver en astronaut.|Den kommer ud ved siden af den."
  - 150 s, en: "The barracks makes a trooper.|It comes out beside it."
  - 240 s, da: "Skrotpladsen laver okser.|En okse slår et hus hårdt."
  - 240 s, en: "The Scrapyard makes oxen.|An ox hits a building hard."
  - 300 s, da: "Et bolværk forlader kasernen.|Det går mod mørkt sand."
  - 300 s, en: "A bulwark leaves the barracks.|It goes for the dark sand."
  - 600 s, da: "En hopper bringer to astronauter.|De kommer op bag minen.|Vend dig om."
  - 600 s, en: "A hopper brings two troopers.|They come up behind the minehead.|Turn round."
  - 900 s, da: "To astronauter forlader kasernen.|De går mod minen.|Vær klar."
  - 900 s, en: "Two troopers leave the barracks.|They march on the minehead.|Be ready."
- Surprise (600 s): the hopper's troopers land behind the minehead, so the army must turn back before the refinery falls.
- Found in the refinery office (Corvane)
  - da: `Raffinaderi 2, mørksand: | 14 helium pr. læs. | Faktureret til Mandatet.`
  - en: `Refinery 2, dark sand: | 14 helium a load. | Billed to the Mandate.`

---

## R3. Sidste Plads / The last pad (getting somebody out, no base)

```toml
foe = "mandate"
clock = 1200
buildings = []
units = ["mole", "rider"]
win = ["at 1 mole @pad", "free 3 @pad", "time 300"]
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
0    unit 2 trooper @pad
0    unit 1 bulwark @pad
0    move @pad
0    unit 1 watcher @eye
0    move @eye
0    unit 2 trooper @patrol
0    move @patrol
0    unit 1 mole @start as mole
0    unit 2 rider @start
0    move @start
20   say pad
60   say friends
180  unit 2 thrower @shaft
180  unit 1 ox @shaft
180  move @shaft
180  say fetch
180  unit 2 trooper @ne
180  move @eastgap
180  say eastgap
270  say hold
300  unit 1 trooper @landing
300  attack @pad
300  say wave1
390  unit 1 trooper @landing
390  attack @pad
390  say wave2
"""
[places]
start = [5, 5]
hide = [4, 24]
shaft = [6, 26]
patrol = [3, 9]
pad = [25, 23]
eye = [25, 18]
eastgap = [26, 16]
landing = [15, 28]
ne = [27, 6]
```

- Clock: 1200 s (20 minutes). The clock ends nothing; the win line does.
- Start: `mole` x1, `rider` x2, 0 sand. No base: nothing may be built.
- Allowed units: `mole`, `rider`.
- Allowed buildings: none.
- Places: `start` (5, 5), `hide` (4, 24), `shaft` (6, 26), `patrol` (3, 9), `pad` (25, 23), `eye` (25, 18), `eastgap` (26, 16), `landing` (15, 28), `ne` (27, 6)
- Win: `at 1 mole @pad`, `free 3 @pad`, `time 300`; 60 s when hold is 60: the mole stands at the Last Pad and no enemy stands within 3 tiles of it for 60 seconds, and not before 300 s.
- Lose: `gone 1 mole`, `time 1200`: the mole dies, with Signe in it, or the clock ends first.
- Day and hour: D3 18:00, Minehome and the Rim. Night 37. The Quorum's watcher and the Mandate are the enemy (`third = true`). The mole and the riders are sent with move orders; the core digs (10 ticks a tile) and the riders ride under with the mole.
- Task
  - da: "Muldvarpen Signe graver mod pladsen.|Pladsen er i sydøst-hjørnet.|Ryd den, og hold den et minut."
  - en: "Signe (the mole) digs to the pad.|The pad is in the south-east corner.|Clear it, and hold it one minute."
- Briefing (Signe Marr)
  - screen 1, da: "Jeg har set Jorden gennem en hjelm.|Nu vil jeg tale på en åben kanal.|Det er imod listen."
  - screen 1, en: "I have seen Earth through a helmet.|I want to talk on an open channel.|That breaks the list."
  - screen 2, da: "Muldvarpen tager Signe.|To ryttere graver med den.|Den graver til skjul i sydvest."
  - screen 2, en: "The mole takes Signe.|Two riders dig with it.|It digs to the hide, south-west."
  - screen 3, da: "To kastere og en okse kommer op.|Astronauter holder øståbningen.|Brug ikke den korte vej."
  - screen 3, en: "Two throwers and an ox come up.|Troopers hold the east gap.|Do not take the short way."
  - screen 4, da: "Astronauter vogter pladsen.|Et bolværk står der også.|Vent på vennerne."
  - screen 4, en: "Mandate troopers guard the pad.|A bulwark stands there too.|Wait for the friends."
- Text when won
  - da: "Signe står på Sidste Plads.|Hun lever, og navnene fortsætter."
  - en: "Signe is on the Last Pad.|She is alive, and the names go on."
- Text when lost
  - da: "Muldvarpen er tabt, og Signe med.|Eller uret er løbet ud.|Navnene bliver ikke læst."
  - en: "The mole is lost, and Signe with it.|Or the clock has run out.|The names are not read."
- What the places are: `start` is north of the rim, west; `hide` is in the south-west, out of the enemy's sight; `shaft` is the friends' shaft in the south-west; `patrol` is a Mandate trooper pair on the west side; `pad` is the Last Pad, a rock ring in the south-east, the goal; `eye` is where the Quorum watcher stands, 5 tiles north of the pad, so it sees a unit that hides there but is not within 3 tiles of it; `eastgap` is the east rim gap, and `ne` is where the east-gap troopers come from, north of the rim; `landing` is the south edge, where the waves come up.
- Enemy at 0 s: the Mandate guard stands at `pad` (`trooper` x2 and a `bulwark`, `move` orders), `trooper` x2 at `patrol`, and the Quorum `watcher` at `eye`.
- Enemy and friends, by time: at 0 s the Mandate guard stands at `pad` (2 troopers and a bulwark, `move` orders) and the Quorum watcher at `eye`. At 180 s two throwers and an ox come up at `shaft` (ours), and two troopers come from `ne` to `eastgap`. At 300 s one trooper comes from `landing` with `attack` to `pad`, and at 390 s one more does (the two waves; each has one trooper).
- Events (the words said, from the timetable)
  - 20 s, da: "Astronauter og bolværk har pladsen.|Et Øje fra Kvorum ser fra nord."
  - 20 s, en: "Troopers and a bulwark hold the pad.|A Quorum watcher sees from north."
  - 60 s, da: "To kastere og en okse kommer snart.|Vent på dem. Hold muldvarpen skjult."
  - 60 s, en: "Two throwers and an ox come up soon.|Wait for them. Keep the mole hidden."
  - 180 s, da: "Kastere og okse er i sydvest.|Hent dem."
  - 180 s, en: "Throwers and the ox are south-west.|Fetch them."
  - 180 s, da: "Astronauter går til øståbningen.|Den ligger midt i østmuren.|Den korte vej til pladsen er set."
  - 180 s, en: "Troopers walk to the east gap.|It is in the east wall, mid-map.|The short way to the pad is watched."
  - 270 s, da: "Pladsen er ikke fri endnu. Ryd den.|Hold pladsen i et minut.|To bølger kommer."
  - 270 s, en: "The pad is not free yet. Clear it.|Hold the pad for one minute.|Two waves come to it."
  - 300 s, da: "En astronaut kommer til pladsen.|Mød den med vennerne."
  - 300 s, en: "A trooper comes to the pad.|Meet it with the friends."
  - 390 s, da: "Den anden bølge er på vej.|Hold pladsen."
  - 390 s, en: "The second wave is on its way.|Hold the pad."
- Mole and riders: they wait at `hide` until the first wave has come to the pad and the pad has been calm for 10 seconds; then the mole digs to the pad last. The riders go with it.

---

## R4. Mastefeltet / The masts field (hold)

```toml
foe = "quorum"
clock = 1152
buildings = ["minehead", "shaft", "burrow", "yard", "kettle"]
units = ["borer", "rider", "ox"]
win = ["time 1152"]
hold = 0                     # the file gives none: 0
lose = ["gone 2 sh4 sh5 sh6", "time 1160"]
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
0    unit 3 stilt @p7
0    attack @p7
0    unit 4 spark @p7 as sparks
0    say masts
60   unit 2 stilt @p7
60   unit 1 lance @p7
100  say soon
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
800  unit 3 lance @p7 as lances
800  attack @p4
800  say wave
1000 unit 4 stilt @p7 as stilts
1000 attack @p6
1000 say stilts
1100 unit 4 stilt @p7
1100 attack @p5
1100 say again
1144 say dawn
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

- Clock: 1152 s (19 minutes 12 seconds). The clock ends nothing; the win line does.
- Start: `borer` x2, `ox` x2, `rider` x2, `shaft` x3, `minehead` x1, `burrow` x1, `yard` x1, 800 sand.
- Allowed units: `borer`, `rider`, `ox`.
- Allowed buildings: `minehead`, `shaft`, `kettle`, `burrow`, `yard`.
- Places: `p1` (6, 3), `p2` (16, 3), `p3` (26, 3), `p4` (6, 7), `sandat` (19, 8), `p5` (16, 7), `p6` (26, 7), `p7` (16, 28), `p8` (16, 14), `field` (16, 9), `lat` (18, 27), `burrowat` (4, 2), `mh` (10, 7), `yardat` (22, 2)
- Win: `time 1152`: at 1152 s the clock ends and the mission is won.
- Lose: `gone 2 sh4 sh5 sh6`, `time 1160`: two of the three field shafts are destroyed, or the clock ends first. The win at 1152 s comes before time 1160, so that part is not reached.
- Day and hour: D5 22:40 to D6 03:00, the Masts Field on the north side. Night 0. The enemy is the Quorum; the Mandate stone is the third side (`third = true`). The clock is 1152 s here, so dawn is 1152 s on the mission clock.
- Task
  - da: "Hold to af de tre feltskakter|oppe, til uret er nul.|Randen ved marken åbner sig."
  - en: "Keep two of the three field shafts|standing until the clock is at 0.|The rim by the field opens."
- Briefing (Old Bo)
  - screen 1, da: "Denne her tæller navnene.|I natten ser alle et felt mindre."
  - screen 1, en: "This one counts the names.|At night everybody sees|one tile less."
  - screen 2, da: "Masterne er Kvorums eneste hær.|Bryd signalet, så kravler de.|Mast 3 står for tæt på skakterne."
  - screen 2, en: "The masts are the Quorum's army.|Break the signal, and they crawl.|Mast 3 stands too close to shafts."
  - screen 3, da: "En sten fra Mandatet kommer.|Vi kan ikke standse det.|Hold skakterne, mens mast 3 falder."
  - screen 3, en: "A Mandate stone is coming.|We cannot stop it.|Hold the shafts while Mast 3 falls."
  - screen 4, da: "Skakterne står i en række.|Hold mindst to af dem.|Det er nok."
  - screen 4, en: "The shafts stand in a row.|Keep at least two of them.|That is enough."
- Text when won
  - da: "Daggry. To feltskakter står.|Navnene fortsætter."
  - en: "Dawn. Two field shafts stand.|The names go on."
- Text when lost
  - da: "Færre end to feltskakter står.|Navnene bliver ikke læst."
  - en: "Fewer than two field shafts stand.|The names are not read."
- What the places are: `p1`, `p2` and `p3` are the Quorum's mast sites; `p4`, `p5` and `p6` are our field shafts, standing at the start; `p7` is the Quorum's road in the south, with its mast and the lattice `lat`; `p8` is the relay place, south of the rim; `field` is where our army gathers; `sandat` is where the borers are put; `mh`, `burrowat` and `yardat` are the minehead, the burrow and the yard.
- Start, Quorum, at 0 s: `mast` at `p1`, `p2`, `p3` and `p7`; `lattice` at `lat`; `spark` 4 and `stilt` 3 at `p7`, attacking.
- Enemy (Quorum): the timetable above gives the times. At 139 s the rim gap by the field becomes dust (a scripted mole). The stone at 554 s falls on the mast at `p3`. The second wave comes up at 800 s; stilts come at 1000 s and again at 1100 s.
- Events (the words said, from the timetable)
  - 0 s, da: "Masterne er Kvorums eneste hær.|Bryd signalet, så kravler de."
  - 0 s, en: "The masts are the Quorum's army.|Break the signal, and they crawl."
  - 100 s, da: "Randen ved marken åbner snart.|Stil hæren på marken."
  - 100 s, en: "The rim by the field will open soon.|Put the army on the field."
  - 139 s, da: "Åbningen ved marken er åben."
  - 139 s, en: "The rim gap by the field is open."
  - 200 s, da: "Et Øje ser feltet.|Hold skakterne oppe."
  - 200 s, en: "A watcher sees the field.|Keep the shafts standing."
  - 300 s, da: "Et relæ bærer signalet|over randen."
  - 300 s, en: "A relay carries the signal|over the rim."
  - 554 s, da: "En sten fra Mandatet kommer.|Mast 3 falder under den."
  - 554 s, en: "A Mandate stone is coming.|Mast 3 will fall to it."
  - 800 s, da: "Gnist og lanse kommer igennem.|Hold skakterne."
  - 800 s, en: "Spark and lance come through.|Hold the shafts."
  - 1000 s, da: "Fire stylter til kommer nordpå.|Skakterne skal holde."
  - 1000 s, en: "Four more stilts come north.|The shafts must hold."
  - 1100 s, da: "Fire til kommer nordpå igen.|Hold skakterne."
  - 1100 s, en: "Four more come north again.|Hold the shafts."
  - 1144 s, da: "Daggry nærmer sig. Natten går.|Tæl skakterne."
  - 1144 s, en: "Dawn is near. The night is going.|Count the shafts."
- Surprise (554 s): the stone falls on the mast at `p3`, and the Quorum's second wave comes at 800 s.
- Shade: `night` is 0 in the file. The scene says that at night everybody sees one tile less.
- Found on the mast (Corvane)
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
hold = 0                     # the file gives none: 0
lose = ["gone 1 ledger", "time 1200"]
map = """
................
................
....ssssss......
....ssssss......
..dddddddd......
..dddddddd.bb...
..dddddddd......
cccccccccccccccc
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
0    move @ramp
0    unit 1 trooper @north
0    attack @north
60   say ortiz
180  unit 2 trooper @south
180  attack @ramp
180  say ramp
300  say soon
390  dust 8,14
390  say gap
1000 say lagune
"""
[places]
base = [4, 2]
burrowat = [8, 2]
sand = [10, 6]
ramp = [10, 18]
south = [10, 22]
s1 = [8, 10]
s2 = [24, 10]
north = [12, 10]
```

- Clock: 1200 s. The Lagune leaves at 18:00 (one mission second is 12 sea seconds). The clock ends nothing; the win line does.
- Start: `borer` x2, `rider` x2, `ox` x1, `minehead` x1, `burrow` x1, `shaft` x2, 400 sand.
- Allowed units: `borer`, `rider`, `ox`.
- Allowed buildings: `minehead`, `shaft`, `burrow`, `yard`, `kettle`, `den`.
- Places: `base` (4, 2), `burrowat` (8, 2), `sand` (10, 6), `ramp` (10, 18), `south` (10, 22), `s1` (8, 10), `s2` (24, 10), `north` (12, 10)
- Win: `at 1 ledger @s1`: the ledger is within 2 tiles of shaft 1 before the clock ends.
- Lose: `gone 1 ledger`, `time 1200`: the ledger is lost, or the clock ends first.
- Day and hour: D7 14:00, Dark Sand edge, the Corvane ramp. Night 0. Third side: `third = true`.
- Task
  - da: "Vent på, at randåbningen åbner.|Så går hovedbog-oksen til skakt 1.|Ryd astronauten nord for randen."
  - en: "Wait for the rim gap to open.|Then the ledger ox goes to shaft 1.|Clear the trooper north of the rim."
- Briefing (Signe Marr)
  - screen 1, da: "Hovedbogen står på rampen.|Corvane skriver os ned også.|Vi tager den."
  - screen 1, en: "The ledger sits on the ramp.|Corvane writes us down too.|We take it."
  - screen 2, da: "Sergent Adu: fire mand ved rampen.|Han lovede: ingen skud mod skakter.|Vi ser, om han holder."
  - screen 2, en: "Sergeant Adu: four men at the ramp.|He promised: no fire at shafts.|We shall see if he keeps it."
  - screen 3, da: "En okse bærer hovedbogen.|Hold den i live hele vejen.|Så ind i skakten."
  - screen 3, en: "An ox carries the ledger.|Keep it alive the whole way.|Then into the shaft."
  - screen 4, da: "Hovedbogen i skakten før Lagunen.|Tiden går, og sandet kommer hjem.|Lad borerne arbejde."
  - screen 4, en: "Into the shaft before Lagune leaves.|Time runs, and the sand comes home.|Let the borers work."
- Text when won
  - da: "Hovedbogen er i skakten.|Lagunen går uden den."
  - en: "The ledger is in the shaft.|The Lagune goes without it."
- Text when lost
  - da: "Hovedbogen er tabt.|Eller tiden er ude.|Den bliver hos Corvane."
  - en: "The ledger is lost.|Or the time is up.|It stays with Corvane."
- What the places are: `base` the minehead; `burrowat` the burrow; `sand` where the borers are sent; `ramp` the Corvane ramp, held by the Mandate's four troopers, where the ledger starts; `s1` shaft 1 north of the rim gap, the goal; `s2` shaft 2 north of the rim, east; `north` the Mandate guard north of the rim gap.
- Start, Mandate, at 0 s: `trooper` 4 at `ramp`, attacking, and `trooper` 1 at `north`, attacking. The ledger is an ox in the file, named `ledger`.
- Enemy (Mandate): the timetable above gives the times. The four troopers hold the ramp. At 180 s two more troopers come to `south`, open ground south of the ramp, and attack `ramp`. The trooper at `north` stands on the far side of the rim, where the rim gap is closed until 390 s; our army has to clear it first. The army makes six riders before it attacks the north guard. The crate that a hauler carries is not in the core. The Hammer is in the core; this file does not use it.
- Events (the words said, from the timetable)
  - 60 s, da: "Ortiz: I henhold til aftalen|faktureres havet."
  - 60 s, en: "Ortiz: As per our agreement,|the sea is billed."
  - 180 s, da: "To astronauter går til rampen.|Hold hovedbogen tilbage."
  - 180 s, en: "Two troopers go to the ramp.|Keep the ledger back."
  - 300 s, da: "Randåbningen åbner snart.|Hold hovedbogen på rampen."
  - 300 s, en: "The rim gap will open soon.|Keep the ledger on the ramp."
  - 390 s, da: "Randåbningen er åben.|Før hovedbogen nordpå nu."
  - 390 s, en: "The rim gap is open.|Take the ledger north now."
  - 1000 s, da: "Lagunen begynder at laste.|Der er lidt tid tilbage."
  - 1000 s, en: "The Lagune starts loading.|Little time is left on the clock."
- Play (shows that it can be won): six riders are made and the army attacks the north guard until no Mandate unit is within 4 tiles of it; then, at 390 s, the ledger is sent to `s1`.
- Found in the Corvane ledger (page 14)
  - da: `Hovedbog s. 14: Minen, aktiv, 2049. | Pladser: 60, usolgt.`
  - en: `Ledger p. 14: Minehome, asset, 2049. | Seats: 60, unsold.`

---

## R6. Ringen / The ring (hold)

```toml
foe = "mandate"
clock = 1200
buildings = ["minehead", "shaft", "burrow", "yard", "kettle", "den", "nailer"]
units = ["borer", "rider", "ox", "thrower", "mole", "whisper"]
win = ["time 600", "free 2 @p1", "free 2 @p2", "free 2 @p3"]
hold = 60
lose = ["time 1200", "gone 1 minehead"]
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
60   unit 2 trooper @p5
60   attack @p2
120  say whisper
200  unit 3 trooper @p5
200  attack @p1
200  say hop
240  say walls
300  unit 2 bulwark @p5
300  attack @p4
380  say petrel
400  unit 2 petrel @p5
400  attack @p4
430  say warn
450  stone 90 @p2
450  say stone
480  say troop
500  unit 4 trooper @p5
500  attack @p4
540  say soon
600  unit 2 bulwark @p1
600  unit 3 trooper @p1
600  attack @p1
600  say over
700  unit 5 trooper @p2
700  attack @p2
800  unit 2 bulwark @p3
800  unit 3 trooper @p3
800  attack @p3
900  unit 2 bulwark @p1
900  unit 3 trooper @p1
900  attack @p1
1000 unit 5 trooper @p2
1000 attack @p2
1100 unit 2 bulwark @p3
1100 unit 3 trooper @p3
1100 attack @p3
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
mid = [17, 12]
```

- Clock: 1200 s. The ship is over the ring at 600 s, and the win is a hold: the three places must be free for 60 s from then (75 looks). The names are read; the ship comes and leaves empty. Night 0. Third side: `third = true`.
- Start: `borer` x2, `rider` x2, `ox` x2, `thrower` x1, `mole` x1, `whisper` x1, `minehead` x1, `burrow` x1, `yard` x1, 400 sand. No shaft stands at the start.
- Allowed units: `borer`, `rider`, `ox`, `thrower`, `mole`, `whisper`.
- Allowed buildings: `minehead`, `shaft`, `burrow`, `yard`, `kettle`, `den`, `nailer`.
- Places: `p1` (12, 7), `p2` (16, 9), `p3` (20, 7), `p4` (14, 18), `p5` (22, 26), `p6` (4, 27), `rimgap` (16, 22), `burrowat` (22, 18), `yardat` (18, 18), `sandat` (8, 18), `mid` (17, 12)
- Win: `time 600`, `free 2 @p1`, `free 2 @p2`, `free 2 @p3`, hold 60 s: from 600 s, for 60 s, no Mandate unit is within 2 tiles of any of the three ring places. The scripted play wins at about 680 s.
- Lose: `time 1200`, `gone 1 minehead`: the clock ends first, or the minehead falls.
- Day and hour: D9 16:00, the Last Pad.
- Task
  - da: "Byg en hær først.|Hold ringens tre pladser fri:|vest, midt og øst, på nordmuren."
  - en: "Build an army first.|Keep the ring's three places clear:|west, middle, east, north wall."
- Briefing (Old Bo)
  - screen 1, da: "Skibet kommer, og det går tomt.|Navnene læses, et efter et.|Denne her står på ringen igen."
  - screen 1, en: "The ship comes and leaves empty.|The names are read, one by one.|This one stands on the ring again."
  - screen 2, da: "Mandatets astronauter kommer op.|Vi har tre pladser. Hold dem.|Ingen skyder efter børn."
  - screen 2, en: "Mandate troopers come up here.|We have three places. Hold them.|Nobody shoots at children."
  - screen 3, da: "Vesna læser hvert navn to gange.|Det tager længere end skibet.|Det er meningen."
  - screen 3, en: "Vesna reads each name twice.|It takes longer than the ship.|That is the point."
  - screen 4, da: "En sten fra Mandatet rammer plads 2.|Vi holder de to andre pladser.|Hold dem."
  - screen 4, en: "A Mandate stone hits place 2.|We hold the other two places.|Hold them."
- Text when won
  - da: "De tre pladser er vores.|Navnene er læst op."
  - en: "The three places are ours.|The names are read."
- Text when lost
  - da: "Minen er faldet, eller tiden er ude.|Navnene bliver ikke læst."
  - en: "The minehead fell, or time ran out.|The names are not read."
- What the places are: `p1`, `p2` and `p3` are the three ring places, inside the rock ring; the stone lands on `p2` at 450 s. `p4` is the minehead site, south of the ring, where our army starts. `p5` is the Mandate's landing, south of the rim. `p6` is the Landing Ridge, where the Mandate starts. `mid` is the middle of the ring, where the army waits between attacks, off the stone's tiles on `p2`; `rimgap` the gap in the rim; `burrowat`, `yardat` and `sandat` the burrow, the yard and the borers' sand.
- Start, Mandate, at 0 s: `trooper` 4 at `p6`, attacking.
- Enemy (Mandate): the timetable above gives the times. Troopers are set down at `p5`: 2 at 60 s, 3 at 200 s, 4 at 500 s, and they attack `p2`, `p1` and `p4`. Two bulwarks are set down at `p5` at 300 s and attack `p4`. Two petrels stand at `p5` at 400 s and shoot at `p4`. From 600 s, one group every 100 s goes to `p1`, `p2`, `p3`, `p1`, `p2`, `p3` in turn: 600 s, 2 bulwarks and 3 troopers; 700 s, 5 troopers; 800 s, 2 bulwarks and 3 troopers; 900 s, 2 bulwarks and 3 troopers; 1000 s, 5 troopers; 1100 s, 2 bulwarks and 3 troopers. The timetable sets the hoppers down; their flight is not played.
- Events (the words said, from the timetable)
  - 60 s, da: "Skibet er på radaren.|Det er tomt, og det kommer."
  - 60 s, en: "The ship is on the radar.|It is empty, and it is coming."
  - 120 s, da: "Hvisker overtager en maskine.|En maskine under halvt liv|tages på 4 s, inden for 3 felter."
  - 120 s, en: "The whisper takes over a machine.|A machine under half health|falls to it in 4 s, within 3 tiles."
  - 200 s, da: "Mandatets astronauter kommer op.|Vi har tre pladser. Hold dem."
  - 200 s, en: "Mandate troopers come up here.|Hold the three places: west,|middle and east, on the north wall."
  - 240 s, da: "To bolværker kommer til minen.|Hold okserne ved den."
  - 240 s, en: "Two bulwarks come to the minehead.|Keep the oxen by it."
  - 380 s, da: "To stormsvaler står på syd-siden.|De skyder fra otte felter."
  - 380 s, en: "Two petrels stand on the south side.|They shoot from eight tiles."
  - 430 s, da: "Om 20 sekunder rammer en sten|plads 2. Flyt dine fra den."
  - 430 s, en: "A stone hits place 2 in 20 seconds.|Move your units off place 2."
  - 450 s, da: "En sten fra Mandatet rammer plads 2.|Vi holder de to andre pladser."
  - 450 s, en: "A Mandate stone hits place 2.|We hold the other two places."
  - 480 s, da: "Fire astronauter kommer til minen.|Hold hæren ved den."
  - 480 s, en: "Four troopers come to the minehead.|Keep the army by it."
  - 540 s, da: "Skibet er over ringen om et minut.|Stil hæren ved pladserne."
  - 540 s, en: "The ship will be over the ring|in one minute. Get the army ready."
  - 600 s, da: "Skibet er over ringen.|Hold alle tre pladser fri.|I et minut."
  - 600 s, en: "The ship is over the ring.|Keep all three places clear.|For a minute."
- Surprise (450 s): the stone hits `p2` with 90 damage, scripted. The Mass Driver is in the core (Mandate, M4); this stone is scripted.
- Found at the ring (Corvane)
  - da: `Ringafgift: faktureret pr. navn, | til De Efterladte.`
  - en: `Ring fee: billed per name read, | to the Remnant.`

---

## Not used by the files, and not in the core
- The ledger's crate is lifted by a rider and carried by a hauler (R5). Not in the core yet. The file makes the ledger an ox.
- A passenger in the mole, Signe (R3). The core carries up to two riders with a mole; the file has the mole alone.
- The hoppers' flight (R1, R2, R6). The core flies them; the files set their troopers down at a place.
- The mole's digging and the shafts as one network. The core has both; the files use the mole in R3 and R6, and place shafts as buildings.
- The Whisper's take-over and ambush. The core has both. R6 sets a whisper down at `p4`, and the file says what it does at 120 s (`say whisper`: a machine under half health falls to it in 4 s, within 3 tiles). No mission file uses ambush.
- The Deep Hammer's shot. The core has it; R5 does not use it. The file uses a scripted `stone` in R4 and R6.
- The kettle's use of helium, and the cracks in shafts (R4). Not in the core yet.
