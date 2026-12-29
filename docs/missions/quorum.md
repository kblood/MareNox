# The Quorum campaign (Kvorum)

Speaker: **Tally (Optælleren)**. Six missions, 7 to 20 minutes each (medians, ordinary person). They follow the nine days of `docs/WORLD.md` section 1 (rows Q1-Q6). The player is the vote that is missing: the end screen after Q6 asks (`scenes/end-quorum.scene`).

Conventions used below:
- Map: 16 x 16 letters, each letter 2 x 2 tiles: 32 x 32 tiles. Letters: `.` dust, `s` sand, `d` dark sand, `r` rock, `b` boulder, `c` crater rim, `i` ice. North is the top row. Tile row and column 0 and 31 are walls.
- Places are tiles: x from the west, y from the north.
- Each mission starts with a block of rules, copied from `missions/quorum-N.toml`. It holds the ten keys the page needs. `hold` is 0 where the file gives none.
- Clock: the seconds the screen counts down. It ends nothing by itself; the win and lose lines do.
- Units and buildings are roster ids (`rules/roster.toml`). A timetable line `unit N kind @place` puts N units; `house kind @place` puts a building that stands at once; `move` and `attack` send all units put since the last such order. `march` sends every enemy unit that can shoot to the place, and it attacks there.
- `third = true` (Q2, Q3, Q4 and Q6): things of the Remnant come too, on the Mandate's side.
- Each text screen has at most 3 lines of 36 signs. A `|` in a text is a line break.
- The words of a mission are the file's texts (`[task]`, `[won]`, `[lost]`, `[say.*]`) and its briefing in `scenes/quorum-N.scene`. The found texts are marked Later: no rule in the files gives them yet.

| No. | Name (da / en) | Day, hour | Place | Ends by | Kind | Base at start | New thing |
|---|---|---|---|---|---|---|---|
| Q1 | Kernen lander / The core lands | D1 05:00 | Dark Sand, south edge | 200 helium banked, before the clock is at 0 | collect | core | the field, the hive, the mote |
| Q2 | Mørksandet / The dark sand | D2 06:00 | Dark Sand, west edge | Mandate buildings gone when the clock is at 0 | destroy-all | core and hive | the fight: spark, stilt, foundry, thorn |
| Q3 | Skakten under randen / The shaft under the rim | D3 12:00 | Rim, Boulder Field | Øje and two out, held 200 s, or the clock at 0 | get-out | none | the watcher |
| Q4 | Mastenes nat / The night of the masts | D5 22:40 | Masts Field | masts 1 and 2 standing when the clock is at 0 | defend | masts only | the signal: mast, relay |
| Q5 | Regningen / The invoice | D7 14:00 | Dark Sand edge, Glass Terrace | freight Lagune burnt, or the clock at 0 | destroy-one | core, hive, glass, petals | the Burning Glass, lattice, lance |
| Q6 | Afstemningen / The vote | D9 16:00 | Core A, Dark Sand | Core A standing when the clock is at 0 | hold | core, hive, foundry, masts | none: all is known by Q5 |

---

## Q1. Kernen lander / The core lands

- Day and hour: D1 05:00 (WORLD section 1). Length: 7 min (median, ordinary person).
- Place: Dark Sand, south edge. Kind: collect. Base: core. New: the field, the hive and the mote.

```toml
foe = "mandate"
clock = 448
buildings = ["hive", "petals"]
units = ["mote"]
win = ["helium 200"]
hold = 0                     # the file gives none: 0
lose = ["time 448", "gone 1 core"]
map = """
................
.rrrrrr....rrrr.
................
....ss..........
....ss......bb..
................
..bb............
................
................
........dddddd..
........dddddd..
........dddddd..
........dddddd..
................
...........rrrr.
................
"""
timetable = """
0   house core @core as core
40 say start
100 say signal
130 say power
180 say field
240 unit 1 hauler @road
240 move 21,23
240 say hauler
300 dust 16,24
300 dust 18,24
300 dust 20,24
300 dust 22,24
300 dust 24,24
300 dust 26,24
300 say south
360 say north
390 say shadow
"""
[places]
core = [4, 26]
road = [24, 29]
```

- Clock: 448 s on the screen (the clock steps by 8). It ends nothing; `time 448` in Lose ends the mission.
- Start: `core` x1 at its place. 500 sand, 0 helium.
- Allowed units: `mote`.
- Allowed buildings: `hive`, `petals`.
- Places: `core` (4, 26), `road` (24, 29). The core lands on dust. The road is on the south edge, where the Mandate hauler comes up.
- Win: `helium 200` in the bank.
- Lose: `time 448`, or `gone 1 core`.

What happens (the timetable above):
- 0 s: only the core stands. The Mandate counts from orbit; nothing of theirs is on the ground.
- 240 s: a Mandate hauler comes up to the road and moves to 21, 23, at the field's edge, where the motes' sight reaches it (3 tiles).
- 300 s: six 2 x 2 blocks of dark sand in the field's south row (x 16 to 27, y 24 and 25) become dust. The motes must work the north half.
- The shadow: `night` 0 at the start, and the band of dark rows moves on by itself. At 390 s the shadow is on the south edge (rows 28 to 31, as the status shows), and petals give nothing in it.
- Outside the signal a mote moves at two thirds of its pace; it does not stop. The say at 100 s (`missions/quorum-1.toml`) says so too: beyond the signal, motes are slow.

### Words

- Task. EN: "A hive on dust by the dark sand.|Motes bank helium: 200 before|the clock is at 0." DA: "En bistade på støv ved mørkt sand.|Støvfnuggene banker 200 helium|før uret er nul."
- Side line, first in scenes/quorum-1.scene. EN: "You lead the Quorum.|We count, and we think." DA: "Du leder Kvorum.|Vi tæller, og vi tænker."
- Briefing 1 (scenes/quorum-1.scene). EN: "You lead the Quorum.|We count, and we think." DA: "Du leder Kvorum.|Vi tæller, og vi tænker."
- Briefing 2 (scenes/quorum-1.scene). EN: "Core B is down on the south edge.|We count it, and it counts us.|All of it starts from one core." DA: "Kerne B står på sydkanten.|Vi tæller den, og den tæller os.|Alt begynder med en kerne."
- Briefing 3 (scenes/quorum-1.scene). EN: "Dark sand: 1 helium per 4 sand.|Helium thinks. Sand only pays.|The hive keeps the motes at work." DA: "Mørkt sand: 1 helium pr. 4 sand.|Helium tænker. Sand betaler kun.|Bistaden holder støvfnuggene i gang."
- Briefing 4 (scenes/quorum-1.scene). EN: "Put the hive on dust by the field.|The motes work the field.|A mote outside signal moves slowly." DA: "Sæt bistaden på støv ved marken.|Støvfnuggene arbejder på marken.|Uden signal går støvfnug langsomt."
- Briefing 5 (scenes/quorum-1.scene). EN: "A Mandate ship counts us from orbit.|A hauler comes up the south edge.|Let it. We have the field first." DA: "Mandatskibet tæller os oppefra.|En høster kommer op ad sydkanten.|Lad den. Vi har marken først."
- At 40 s, say `start`. EN: "Hive inside the core's signal.|Field beyond it, on dark sand.|The hive makes three motes." DA: "Bistaden inden for kernens signal.|Marken uden for, på mørk sand.|Bistaden laver tre støvfnug."
- At 100 s, say `signal`. EN: "Beyond the signal, motes are slow.|Three motes: each carries 6 sand.|Each 4 sand is 1 helium." DA: "Uden signal går støvfnug langsomt.|Tre støvfnug: hvert bærer 6 sand.|Pr. 4 sand er der 1 helium."
- At 130 s, say `power`. EN: "The core makes 20 power.|A hive uses 8. Petals make 24.|Petals give nothing in the shadow." DA: "Kernen laver 20 strøm.|Bistaden bruger 8. Solblade 24.|Solblade giver intet i skyggen."
- At 180 s, say `field`. EN: "Field: 12 x 8 tiles of dark sand.|Keep the motes on it.|Helium is what we bank." DA: "Marken: 12 x 8 felter mørk sand.|Hold støvfnuggene på den.|Helium er det, banken tæller."
- At 240 s, say `hauler`. EN: "A Mandate hauler comes up south.|It takes sand at the field's edge.|Nothing here can stop it yet." DA: "En høster fra Mandatet kommer op.|Den tager sand ved marken.|Intet her kan stoppe den endnu."
- At 300 s, say `south`. EN: "The south rows are dust now.|The hauler has taken them.|Work the north half." DA: "De sydligste rækker er støv nu.|Høsteren har taget dem.|Arbejd på den nordlige halvdel."
- At 360 s, say `north`. EN: "The hauler still stands on the edge.|Count the north half, and fast." DA: "Høsteren står stadig ved kanten.|Tæl den nordlige halvdel, hurtigt."
- At 390 s, say `shadow`. EN: "The shadow is on the south edge now.|Petals give nothing in it.|Motes see one tile less." DA: "Skyggen er nu ved sydkanten.|Solblade giver intet der.|Støvfnuggene ser et felt mindre."
- Won. EN: "Two hundred helium in the bank.|We count it." DA: "200 helium i banken.|Vi tæller det."
- Lost. EN: "The count is short.|We count again." DA: "Tællingen er for lav.|Vi tæller igen."

- Later: a radio found at the Corvane office on Dark Sand (no place in the file yet). EN: "Shadow hire per pass: the Quorum." DA: "Skygge-leje pr. passage, til Kvorum."

---

## Q2. Mørksandet / The dark sand

- Day and hour: D2 06:00 (WORLD section 1). Length: 16 min (median, ordinary person).
- Place: Dark Sand, west edge, with the Mandate landing on the rock. Kind: destroy-all. Base: core and hive. New: the fight: spark, stilt, foundry, thorn.

```toml
foe = "mandate"
clock = 960
buildings = ["hive", "petals", "foundry", "thorn"]
units = ["mote", "spark", "stilt"]
win = ["no-houses foe", "time 960"]
hold = 0                     # the file gives none: 0
lose = ["time 968", "gone 1 core"]
map = """
................
..bb......bb....
................
rrrrr..sssss....
rrrrr..sssss....
rrrr..dddddd....
rrrr..dddddd....
rrrr..dddddd....
....ddddddd.....
....dddddd......
rr..ddddddd.....
rrr.............
rrrr......bb....
rrrr............
rrrr............
................
"""
timetable = """
0   house core @core as core
0   house landing @landing as landing
0   house hive @hive as hive
0   unit 4 mote @hive
0   unit 2 hauler @landing
0   unit 2 trooper @landing
60  say start
150 say refinery
180 house refinery @refinery as refinery
300 say borer
300 unit 1 borer @field
330 say sand
360 say next
420 house barracks @barracks as barracks
480 say barracks
600 unit 4 trooper @wave
600 march @hive
600 say wave
780 unit 4 trooper @wave
780 march @hive
840 unit 3 trooper @wave
840 march @hive
900 unit 2 trooper @wave
900 march @hive
"""
[places]
core = [24, 4]
landing = [2, 12]
refinery = [18, 22]
barracks = [2, 15]
field = [12, 16]
hive = [24, 12]
wave = [2, 17]
```

- Clock: 960 s on the screen. It ends nothing by itself; the win and lose lines do.
- Start: `core` x1, `hive` x1, `mote` x4 in the hive. 400 sand, 0 helium.
- Allowed units: `mote`, `spark`, `stilt`.
- Allowed buildings: `hive`, `petals`, `foundry`, `thorn`.
- Places: `core` (24, 4), `landing` (2, 12), `refinery` (18, 22), `barracks` (2, 15), `field` (12, 16), `hive` (24, 12), `wave` (2, 17): open dust, 2 tiles south of the barracks.
- Win: `no-houses foe` and `time 960`, both at once: the Mandate has no building left when the clock is at 0.
- Lose: `time 968`, or `gone 1 core`.

What happens (the timetable above):
- 0 s: the Mandate landing stands on the rock. Two haulers and two troopers stand beside it.
- 180 s: a Mandate refinery stands at `refinery`. It is their store of sand.
- 300 s: the words say that something digs under the field, as the borer comes in.
- 300 s: a Remnant borer is put at `field`. The words say it takes sand from the tiles within 2, and that nothing is seen.
- 420 s: a Mandate barracks stands at `barracks`.
- 600 s and 780 s: four troopers come out at `wave`, 2 tiles south of the barracks, and march for the hive. They do not appear on the barracks tile.
- 840 s and 900 s: three more troopers, then two, come out at `wave` and march for the hive. The fight goes on after the barracks falls.
- The shadow: `night` 0 at the start. The file has no other shadow line.

### Words

- Task. EN: "Build a foundry on dust by the hive.|Destroy every Mandate building.|Keep them down until the clock is 0." DA: "Byg et støberi på støv ved bistaden.|Ødelæg alle Mandatets bygninger.|Hold dem nede til uret er nul."
- Briefing 1 (scenes/quorum-2.scene). EN: "The Mandate is down on the rock.|They want the dark sand's helium.|We count them, then we stop them." DA: "Mandatet er landet på klippen.|De vil have helium fra mørkt sand.|Vi tæller dem, så stopper vi dem."
- Briefing 2 (scenes/quorum-2.scene). EN: "Sparks swarm. Keep three together.|Fast beats long, long beats heavy,|heavy beats fast. Learn that first." DA: "Gnister i flok. Hold tre sammen.|Hurtig slår lang, lang slår tung,|tung slår hurtig. Lær det først."
- Briefing 3 (scenes/quorum-2.scene). EN: "Stilts in front, sparks beside.|Put the foundry on dust by the hive.|Thorns guard what you have." DA: "Stylter forrest, gnister ved siden.|Sæt støberiet på støv ved bistaden.|Torne vogter det, du har."
- At 60 s, say `start`. EN: "Sparks swarm: keep three together.|Fast beats long, long beats heavy,|heavy beats fast. Learn that first." DA: "Gnister i flok: hold tre sammen.|Hurtig slår lang, lang slår tung,|tung slår hurtig. Lær det først."
- At 150 s, say `refinery`. EN: "The Mandate's refinery goes up.|It is their store of sand.|Take it down: it counts for them." DA: "Mandatets raffinaderi bygges nu.|Det er deres lager af sand.|Tag det: det tæller for dem."
- At 300 s, say `borer`. EN: "Something digs under the field.|Nothing is seen. No cause counted.|The motes come back light." DA: "Noget graver under marken.|Intet ses. Ingen årsag tælles.|Støvfnuggene kommer halvtomme hjem."
- At 330 s, say `sand`. EN: "Sand goes missing under the field.|A borer takes it from 2 tiles off.|Find it, and shoot it." DA: "Sand forsvinder under marken.|En bor tager den fra 2 felter væk.|Find den, og skyd den."
- At 360 s, say `next`. EN: "Next: the barracks, west edge.|Stilts hold the front.|Sparks shoot from behind them." DA: "Næst: kasernen ved vestkanten.|Stylter holder forfronten.|Gnister skyder bagved."
- At 480 s, say `barracks`. EN: "The barracks is on the west edge.|Its troopers come out in fours.|Stilts first, sparks behind them." DA: "Kasernen står ved vestkanten.|Dens astronauter kommer ud i fire.|Stylter først, gnister bagved."
- At 600 s, say `wave`. EN: "Four troopers march for the hive.|They count the hive as a target.|Keep the sparks together." DA: "Fire astronauter går mod bistaden.|De tæller bistaden som mål.|Hold gnisterne samlet."
- Won. EN: "Their three buildings are gone.|We count zero Mandate buildings." DA: "Deres tre bygninger er væk.|Vi tæller nul Mandat-bygninger."
- Lost. EN: "The core falls.|Or time runs out with one standing." DA: "Kernen falder.|Eller tiden er ude, mens en står."

- Later: a radio found at the landing on the rock (no place in the file yet). EN: "Corvane owns the sand. Clause 4." DA: "Corvane ejer sanden. Punkt 4."

---

## Q3. Skakten under randen / The shaft under the rim

- Day and hour: D3 12:00 (WORLD section 1). Length: 7 min (median, ordinary person).
- Place: The Rim, Boulder Field. Kind: get-out. Base: none. Nothing can be built here. New: the watcher (Øje) shows what hides.

```toml
foe = "mandate"
clock = 600
buildings = []
units = []
win = ["at 3 eye s1 s2 st @exit"]
hold = 200
lose = ["time 600", "gone 1 eye"]
map = """
................
....bbbbb.......
....b...b.c.....
....b...b.c.....
....b.....c.....
....b...b.c.....
....b...b.c.....
....bbbbb.c.....
..........c.....
..........c.....
....bbbb..c.....
..........c.....
..........c.....
..........c.....
................
................
"""
timetable = """
0   unit 1 watcher @start as eye
0   unit 1 spark @start as s1
0   unit 1 spark @start as s2
0   unit 1 stilt @start as st
0   unit 1 trooper @guard
0   house shaft @sh3 as sh3
0   house shaft @sh4 as sh4
40  say start
80  say guard
120 say riders
120 unit 1 rider @sh3
120 march @exit
200 unit 1 trooper @sh4
200 unit 1 trooper @sh3
200 march @exit
200 say four
380 say hold
"""
[places]
start = [11, 9]
guard = [24, 14]
sh3 = [20, 4]
sh4 = [20, 24]
exit = [27, 22]
```

- Clock: 600 s on the screen. It ends nothing; `time 600` in Lose ends the mission.
- Start: `watcher` x1 (Øje), `spark` x2 and `stilt` x1 at `start`. 0 sand, 0 helium.
- Allowed units: none.
- Allowed buildings: none.
- Places: `start` (11, 9), `guard` (24, 14), `sh3` (20, 4), `sh4` (20, 24), `exit` (27, 22). The boulders stop all units.
- Win: `at 3 eye s1 s2 st @exit`, held for 200 s: three of Øje, the two sparks and the stilt within 2 tiles of the exit.
- Lose: `time 600`, or `gone 1 eye` (Øje is destroyed).

What happens (the timetable above):
- 0 s: a Mandate trooper stands still at `guard`. Two Remnant shafts stand in the rim at `sh3` and `sh4`.
- 120 s: a rider comes up out of shaft 3 and marches for the exit.
- 200 s: a trooper comes up out of shaft 4 and a trooper out of shaft 3. Both march for the exit.
- The shadow: `night` 0 at the start; the file has no other shadow line.

### Words

- Task. EN: "Go round the rim's end to the east.|Get the watcher and two out there.|Keep it alive. Hold the exit 200 s." DA: "Gå rundt om randens ende mod øst.|Få Øje og to andre ud der.|Øje må ikke dø. Hold udgangen 200 s."
- Briefing 1 (scenes/quorum-3.scene). EN: "Øje, our watcher, has seen a shaft.|A trooper stood still. Others came.|No base here. Nothing can be built." DA: "Øje, vores udkig, har set en skakt.|En astronaut stod stille. Flere kom.|Her er ingen base. Intet kan bygges."
- Briefing 2 (scenes/quorum-3.scene). EN: "The Remnant hear every move here.|Two shafts stand in the rim.|Walk slowly. Riders come from them." DA: "De Efterladte hører hver bevægelse.|To skakter står i randen.|Gå langsomt. Ryttere kommer fra dem."
- Briefing 3 (scenes/quorum-3.scene). EN: "Øje sees 9 tiles round it.|Hover crosses the rim; legs cannot.|Go east round the end of the rim." DA: "Øjet ser 9 felter om sig.|Svæv over randen. Ben kan ikke.|Gå øst om enden af randen."
- At 40 s, say `start`. EN: "The watcher sees 9 tiles round it.|Hover crosses the rim; legs cannot.|Exit: east of the rim, south part." DA: "Øjet ser 9 felter om sig.|Svæv over randen. Ben kan ikke.|Udgang: øst for randen, syd."
- At 80 s, say `guard`. EN: "A trooper stands north of the path.|Sparks shoot it. The watcher waits." DA: "En astronaut står nord for stien.|Gnister skyder den; Øje bliver bag."
- At 120 s, say `riders`. EN: "A rider comes up out of shaft 3.|It is fast, and goes for the exit.|Let the sparks meet it there." DA: "En rytter kommer op af skakt 3.|Den er hurtig, mod udgangen.|Lad gnisterne møde den der."
- At 200 s, say `four`. EN: "Two troopers rise: shafts 3 and 4.|They come to the exit too.|Hold it until they are down." DA: "To astronauter fra skakt 3 og 4.|De kommer også til udgangen.|Hold den, til de er nede."
- At 380 s, say `hold`. EN: "The watcher and two reach the exit.|Hold them there for 200 s.|Then the watcher and two are out." DA: "Øje og to står nu ved udgangen.|Hold dem der i 200 s.|Så er Øje og to ude."
- Won. EN: "The watcher and two are out.|East, past the rim." DA: "Øje og to andre er ude.|Mod øst, forbi randen."
- Lost. EN: "The watcher is lost.|Or the clock runs out first." DA: "Øje er tabt.|Eller uret løber ud først."

- Later: a radio found at the south shaft wall (no place in the file yet). EN: "Shaft 9 is not on the invoice." DA: "Skakt 9 står ikke på fakturaen."

---

## Q4. Mastenes nat / The night of the masts

- Day and hour: D5 22:40 (WORLD section 1). Length: 16 min (median, ordinary person). Dawn comes when the clock is at 0; the win is `time 960`.
- Place: Masts Field. Kind: defend. Base: masts only. There is no core in this mission. New: the signal: mast and relay.

```toml
foe = "mandate"
clock = 960
buildings = ["mast", "petals"]
units = []
win = ["time 960"]
hold = 0                     # the file gives none: 0
lose = ["time 968", "gone 1 mast1 mast2"]
map = """
................
.bb.........bb..
................
....bb......bb..
................
..............rr
................
.........ssss...
rrrrrrrrrrrrrr..
rrrrrrrrrrrrrr..
................
....ss..........
...........bb...
................
................
................
"""
timetable = """
0   house mast @mast1 as mast1
0   house mast @mast2 as mast2
0   house petals @pet1 as pet1
0   house petals @pet2 as pet2
0   unit 3 stilt @army
0   unit 2 lance @army
0   unit 2 spark @army
0   move @army
0   unit 1 watcher @army
0   unit 1 relay @army
0   move @army
0   say start
150 say ridge
150 unit 1 bulwark @road
150 unit 1 trooper @road
150 attack @mid
200 say mole
200 unit 1 rider @mast2
200 hunt mast2
240 say hop
240 unit 1 hopper @hop
240 unit 2 trooper @hop
240 attack @mid
320 say wait
330 unit 2 trooper @road
330 move @road
400 say road
400 march @mid
460 say rider
460 unit 1 rider @mast1
460 hunt mast1
560 say pass
600 unit 1 bulwark @road
600 hunt mast1
720 unit 2 trooper @road
720 move @road
840 say watch
840 march @mast2
860 say second
860 unit 1 rider @mast1
860 hunt mast1
900 say dawn
900 march @mast2
"""
[places]
mast1 = [8, 18]
mast2 = [16, 18]
army = [14, 28]
mid = [12, 18]
road = [2, 28]
hop = [28, 4]
pet1 = [10, 20]
pet2 = [18, 20]
```

- Clock: 960 s on the screen. It ends nothing by itself; the win and lose lines do.
- Start: `mast` x2 at `mast1` and `mast2`; `petals` x2 at `pet1` and `pet2`; `stilt` x3, `lance` x2, `spark` x2, `watcher` x1 and `relay` x1 at `army`. 400 sand, 0 helium.
- Allowed units: none.
- Allowed buildings: `mast`, `petals`.
- Places: `mast1` (8, 18), `mast2` (16, 18), `army` (14, 28), `mid` (12, 18), `road` (2, 28), `hop` (28, 4), `pet1` (10, 20), `pet2` (18, 20).
- Win: `time 960`, dawn: when the clock is at 0. A mast lost before then is a loss first.
- Lose: `time 968`, or `gone 1 mast1 mast2`: one of mast 1 and mast 2 is destroyed.

What happens (the timetable above):
- 0 s: two masts (`mast1`, `mast2`) and two petals (`pet1`, `pet2`) stand. The petals by the masts make the power; in shadow they give nothing.
- 150 s: a bulwark and a trooper come up at `road` and attack towards `mid`.
- 200 s: a rider comes up under mast 2 and goes for it.
- 240 s: a hopper is set down at `hop` with two troopers; they attack towards `mid`.
- 330 s: a trooper stands at the road. It marches for `mid` at 400 s.
- 460 s: a rider comes up under mast 1 and goes for it.
- 600 s: a bulwark comes up at the road and goes for mast 1.
- 720 s: a trooper stands at the road. It marches for mast 2 at 840 s.
- 860 s: a rider comes up under mast 1 and goes for it.
- The shadow: the words at 840 s say it lies over the masts (the masts are in shadow from 112 s to 208 s, then 464 s to 560 s, then 816 s to 912 s).


### Words

- Task. EN: "Keep masts 1 and 2 standing.|Petals by the masts make power.|Hold until the clock is at 0." DA: "Hold mast 1 og 2 stående.|Solblade ved masterne giver strøm.|Hold til uret er nul."
- Briefing 1 (scenes/quorum-4.scene). EN: "The sea goes dark again and again.|In the dark the Quorum thinks best.|Our units shoot faster then." DA: "Havet bliver mørkt igen og igen.|I mørket tænker Kvorum bedst.|Vores enheder skyder hurtigere."
- Briefing 2 (scenes/quorum-4.scene). EN: "The masts are our one army.|Break one, and a piece of it breaks.|Keep masts 1 and 2: the signal." DA: "Masterne er hele vores hær.|Brækker man en, går en del af den.|Hold mast 1 og 2: signalet."
- Briefing 3 (scenes/quorum-4.scene). EN: "Bulwarks come down the ridge.|We do not know what comes after.|Stand firm." DA: "Bolværkene kommer ned ad ryggen.|Vi ved ikke hvad der kommer efter.|Stå fast."
- At 0 s, say `start`. EN: "Keep the army between masts 1 and 2.|Petals by the masts make the power.|In shadow the petals give nothing." DA: "Hold hæren mellem mast 1 og 2.|Solblade ved masterne giver strøm.|I skyggen giver solblade intet."
- At 150 s, say `ridge`. EN: "Bulwark and a trooper up the ridge.|They come from the south-west road.|Meet them between the masts." DA: "Bolværk, en astronaut op ad ryggen.|De kommer fra sydvestvejen.|Mød dem mellem masterne."
- At 200 s, say `mole`. EN: "A rider comes up under mast 2.|It comes out of the ground there.|Keep the army on it." DA: "En rytter kommer op under mast 2.|Den kommer op af jorden der.|Hold hæren på den."
- At 240 s, say `hop`. EN: "A hopper flies in from north-east.|Troopers come with it.|They come to the middle from there." DA: "En hopper flyver ind fra nordøst.|Astronauter kommer med den.|De kommer til midten derfra."
- At 320 s, say `wait`. EN: "Nothing comes for a while.|The army holds the middle.|Count the masts: two must stand." DA: "Intet kommer et stykke tid.|Hæren holder midten.|Tæl masterne: to skal stå."
- At 400 s, say `road`. EN: "Troopers walk the south-west road.|They come to the army.|Shoot first, then close in." DA: "Astronauter går ad sydvestvejen.|De kommer til hæren.|Skyd først, og gå så nærmere."
- At 460 s, say `rider`. EN: "Another rider comes from the ground.|It comes up under mast 1.|Stand with the army." DA: "Endnu en rytter kommer op af jorden.|Den kommer op under mast 1.|Stå med hæren."
- At 560 s, say `pass`. EN: "A bulwark comes up the road again.|It goes for mast 1 from the west.|Hold the army round the masts." DA: "Et bolværk kommer igen ad vejen.|Det går mod mast 1 fra sydvest.|Hold hæren rundt om masterne."
- At 840 s, say `watch`. EN: "The shadow is over the masts.|Petals give nothing in it.|Watch the south-west road." DA: "Skyggen er over masterne.|Solblade giver intet i den.|Hold øje med sydvestvejen."
- At 860 s, say `second`. EN: "A rider comes up under mast 1.|It goes for the mast.|Stand with the army." DA: "En rytter kommer op under mast 1.|Den går mod masten.|Stå med hæren."
- At 900 s, say `dawn`. EN: "Dawn comes when the clock is at 0.|Masts 1 and 2 must stand until then.|Keep the army by them." DA: "Daggry kommer, når uret er nul.|Mast 1 og 2 må stå til da.|Hold hæren hos dem."
- Won. EN: "Mast 1 and 2 stand at dawn.|The signal holds. We count it." DA: "Mast 1 og 2 står ved daggry.|Signalet holder. Vi tæller det."
- Lost. EN: "Mast 1 or 2 is lost.|The signal is lost with it." DA: "Mast 1 eller 2 er tabt.|Signalet går tabt med den."

- Later: a radio found at mast 1 (no place in the file yet). EN: "On lease from Corvane. Billed." DA: "Lejet af Corvane. Faktureres."

---

## Q5. Regningen / The invoice

- Day and hour: D7 14:00 (the Lagune lands; WORLD section 1). Length: 7 min (median, ordinary person).
- Place: Dark Sand edge, with the Glass Terrace. Kind: destroy-one. Base: core, hive, glass and petals; the Burning Glass stands at 0 s, and charges only with power and sun. New: the Burning Glass, the lattice and the lance.

```toml
foe = "mandate"
clock = 720
buildings = ["hive", "petals", "foundry", "thorn", "mast", "lattice"]
units = ["mote", "spark", "stilt", "watcher", "relay", "lance"]
win = ["gone 1 freight"]
hold = 0                     # the file gives none: 0
lose = ["time 720", "at 1 freight @south"]
map = """
................
................
..ss............
..ssssssss......
..ssdddd.sss.rr.
..ssddddddsss.rr
..ssddddddsr..rr
..ssddddddss....
..ssddddddss.bb.
..ssddddddss....
..ssddddddss....
..ssddddddss....
..ssssssssss....
..sss...........
....bb..........
................
"""
timetable = """
0   house core @core as core
0   house hive @hive as hive
0   house glass @glass as glass
0   house petals @petal as petal
0   unit 4 mote @hive
0   unit 2 stilt @hive
0   unit 2 spark @hive
0   move @hive
0   unit 1 watcher @hive
0   unit 1 lance @hive
0   say start
112 say shadow
170 move @hive
170 unit 3 trooper @west
170 attack @glass
208 say sun
270 say raid
290 unit 4 trooper @west
290 unit 2 bulwark @west
290 unit 1 petrel @west
290 attack @glass
380 unit 1 hauler @landing as freight
380 say landed
380 unit 2 bulwark @west
380 unit 1 petrel @west
380 say escort
464 say south
470 move @south
470 say leaves
"""
[places]
core = [10, 2]
hive = [18, 4]
glass = [16, 8]
petal = [12, 4]
landing = [12, 26]
south = [14, 30]
west = [1, 18]
guard = [14, 10]
```

- Clock: 720 s on the screen. The lose at 720 s is `time 720`.
- Start: `core` x1, `hive` x1, `glass` x1 and `petals` x1 at their places; `mote` x4, `stilt` x2, `spark` x2, `watcher` x1 and `lance` x1 at `hive`. 400 sand, 0 helium.
- Allowed units: `mote`, `spark`, `stilt`, `watcher`, `relay`, `lance`.
- Allowed buildings: `hive`, `petals`, `foundry`, `thorn`, `mast`, `lattice`.
- Places: `core` (10, 2), `hive` (18, 4), `glass` (16, 8), `petal` (12, 4), `landing` (12, 26), `south` (14, 30), `west` (1, 18), `guard` (14, 10).
- Win: `gone 1 freight`: the freight Lagune is destroyed.
- Lose: `time 720`, or `at 1 freight @south`: the freight is within 2 tiles of the south edge.

What happens (the timetable above):
- 0 s: the glass stands, not yet charged. It charges only while there is power for it and the glass is in sun: it stops while power is short. No line of the timetable says when it is charged; the words at 0 s say it needs power and sun. Once charged it fires 160 on 3 x 3 tiles, in the sun.
- 112 s: the words say the shadow covers the glass. 208 s: the glass is in the sun again.
- 170 s: three troopers come from `west` and attack the glass. The glass is not yet charged; the fighters must hold it.
- 290 s: a second raid from `west` at the glass: four troopers, two bulwarks and a petrel. A glass that is lost cannot burn the freight.
- 380 s: a Mandate freight, Lagune, lands at `landing` and loads.
- 380 s: two bulwarks and a petrel come in at `west`.
- 464 s: the words say the shadow is on the glass again.
- 470 s: `move @south`: the freight and the units put since the last order go to the south edge.

### Words

- Task. EN: "Burn the freight Lagune in the sun.|Stop it before the south edge.|Do it before the clock is at 0." DA: "Brænd fragten Lagune i solen.|Stop den før sydkanten.|Gør det, før uret er nul."
- Briefing 1 (scenes/quorum-5.scene). EN: "Lagune lands on our edge.|A freight, with a ledger on board.|Our Burning Glass is ready in 3 min." DA: "Fragten Lagune lander ved kanten.|Fra Corvane, med en hovedbog.|Brændglasset er klart om 3 min."
- Briefing 2 (scenes/quorum-5.scene). EN: "Burning Glass and target in sun.|Four seconds, on a square of 3 by 3.|Shoot the freight while it loads." DA: "Brændglas og mål skal være i solen.|Fire sekunder, på 3 x 3 felter.|Skyd fragten, mens den laster."
- Briefing 3 (scenes/quorum-5.scene). EN: "Escort comes from the west soon.|Two bulwarks, a petrel. Do not wait.|The sun does not wait either." DA: "Eskorten kommer fra vest snart.|To bolværker og en stormsvale.|Vent ikke. Solen venter heller ikke."
- At 0 s, say `start`. EN: "Keep the Burning Glass in the sun.|It needs power and sun to charge.|Watch the west: the escort comes." DA: "Hold Brændglasset i solen.|Det lader kun op med strøm og sol.|Hold øje mod vest: eskorten kommer."
- At 112 s, say `shadow`. EN: "The shadow covers the Burning Glass.|It cannot fire into shadow.|It will be back in the sun soon." DA: "Skyggen dækker Brændglasset nu.|Det skyder ikke ind i skyggen.|Det kommer snart tilbage i solen."
- At 170 s, the first raid comes (see above). The words that said the glass was charged at 180 s are gone: no line says when it is charged.
- At 208 s, say `sun`. EN: "The Burning Glass is in sun again.|It can fire now, at what is in sun." DA: "Brændglasset er i solen igen.|Det kan skyde nu, på alt i solen."
- At 270 s, say `raid`. EN: "Save the shot: it is for Lagune.|Four troopers, two bulwarks.|A petrel flies behind them." DA: "Gem skuddet: det er til Lagune.|Fire astronauter, to bolværker.|En stormsvale flyver bagved."
- At 380 s, say `landed`. EN: "Lagune is down on the sand edge.|It loads for 90 s, then goes south.|The ledger is in it." DA: "Lagune er landet ved kanten.|Den laster i 90 sekunder, så sydpå.|Hovedbogen er i kassen."
- At 380 s, say `escort`. EN: "Two bulwarks and a petrel come in.|From the west, with the freight.|The Burning Glass does not wait." DA: "Eskorten kommer fra vest nu.|De kører med fragten sydpå.|Brændglasset venter ikke på dem."
- At 464 s, say `south`. EN: "The shadow is on the Burning Glass.|It cannot fire into shadow.|The freight must burn before." DA: "Skyggen er på Brændglasset igen.|Det skyder ikke ind i skyggen.|Fragten må brændes før."
- At 470 s, say `leaves`. EN: "Lagune moves south with the ledger.|A moving freight is hard to burn.|Stop it now if you can." DA: "Lagune kører sydpå med hovedbogen.|Et bevægeligt mål er svært at ramme.|Stop den, mens du kan."
- Won. EN: "Lagune is burnt. The ledger is lost.|We count one freight less." DA: "Lagune er brændt. Hovedbogen tabt.|Vi tæller en fragt mindre."
- Lost. EN: "Lagune got away with the ledger.|We will be billed for it, again." DA: "Lagune slap væk med hovedbogen.|Vi bliver faktureret for det igen."

- Later: a radio found in the Glass Terrace hut (no place in the file yet). EN: "Manifest: one ledger. Do not open." DA: "Manifest: én hovedbog. Åbnes ikke."

---

## Q6. Afstemningen / The vote

- Day and hour: D9 16:00, the hour of the vote. The count closes when the clock is at 0. Length: 20 min (median, ordinary person; the clock at 0).
- Place: Core A, Dark Sand, north edge. Kind: hold. Base: core, hive, foundry and two masts. New: none. Everything in it was taught by Q5.

```toml
foe = "mandate"
clock = 1200
buildings = ["hive", "petals", "foundry", "thorn", "mast", "lattice"]
units = ["mote", "spark", "stilt", "watcher", "relay", "lance"]
win = ["time 1200"]
hold = 0                     # the file gives none: 0
lose = ["time 1208", "gone 1 core"]
map = """
................
..........b.....
..ssssssssssss..
..ss.sssssssss..
..ssddddddddssss
..ssddddddddssrr
..ssddddddddsrss
..ssddddddddsrss
..ssddddddddssrr
..ssddddddddssss
..ssddddddddssss
..ssddddddddssss
rrssddddddddsscc
rrsssssssssssccc
rrrrrrrrssssccc.
rrrrrrrrr.......
"""
timetable = """
0   house core @core as core
0   house foundry @foundry as foundry
0   house hive @hive as hive
0   house mast @mast5 as mast5
0   house mast @mast6 as mast6
0   unit 4 mote @hive
0   unit 4 stilt @army
0   unit 2 lance @army
0   unit 2 spark @army
0   unit 1 watcher @army
0   unit 1 relay @army
0   say start
120 say ridge
120 unit 2 bulwark @ridge
120 unit 4 trooper @ridge
120 march @core
240 say hop
240 unit 1 hopper @ridge
240 unit 2 trooper @ridge
240 march @core
248 say shadow
360 say shaft
360 unit 4 rider @shaft
360 march @core
500 unit 1 bulwark @ridge
500 unit 1 trooper @ridge
500 march @core
520 say south
530 say wall
530 unit 3 bulwark @gate
540 dust 26,12
540 dust 26,14
540 march @core
540 say open
600 march @core
968 say back
1000 unit 2 bulwark @ridge
1000 unit 2 trooper @ridge
1000 march @core
"""
[places]
core = [14, 2]
hive = [8, 6]
foundry = [18, 2]
army = [14, 12]
mast5 = [8, 18]
mast6 = [20, 18]
ridge = [1, 28]
gate = [29, 13]
shaft = [24, 20]
```

- Clock: 1200 s on the screen. The count closes when it is out, and the win is `time 1200`.
- Start: `core` x1, `hive` x1, `foundry` x1, `mast` x2 at `mast5` and `mast6`, `mote` x4, `stilt` x4, `lance` x2, `spark` x2, `watcher` x1 and `relay` x1. 400 sand, 0 helium.
- Allowed units: `mote`, `spark`, `stilt`, `watcher`, `relay`, `lance`.
- Allowed buildings: `hive`, `petals`, `foundry`, `thorn`, `mast`, `lattice`. No glass.
- Places: `core` (14, 2), `hive` (8, 6), `foundry` (18, 2), `army` (14, 12), `mast5` (8, 18), `mast6` (20, 18), `ridge` (1, 28), `gate` (29, 13), `shaft` (24, 20).
- Win: `time 1200`: Core A stands when the count closes.
- Lose: `time 1208`, or `gone 1 core`: Core A is destroyed.

What happens (the timetable above):
- 0 s: the army stands at `army`; masts 5 and 6 stand in the south of the field.
- 120 s: two bulwarks and four troopers come up the ridge at `ridge` and march for the core.
- 240 s: a hopper and two troopers come from the ridge and march for the core.
- 248 s: the words say the shadow lies over Core A.
- 360 s: four riders come up out of the shaft at `shaft` and march for the core.
- 500 s: a bulwark and a trooper come from the ridge and march for the core.
- 520 s: the shadow is back from the south.
- 530 s: three bulwarks wait behind the rock in the east, at `gate`. The words say the rock is a wall.
- 540 s: two tiles of the east rock become dust (26, 12 and 26, 14); the bulwarks come through and march for the core. A second march order at 600 s sends the units put since the last order to the core.
- 968 s: the words say Core A is in the shadow again.
- 1000 s: two bulwarks and two troopers come from the ridge and march for the core.
- After the count the end screen asks the player for the last vote (`scenes/end-quorum.scene`).

### Words

- Task. EN: "Keep the army by Core A.|Core A holds the signal: keep it.|Hold until the clock is at 0." DA: "Hold hæren hos Kerne A.|Kerne A holder signalet: hold det.|Hold til uret er nul."
- Briefing 1 (scenes/quorum-6.scene). EN: "We count 450 for, 450 against.|The count ends when the clock is 0.|You are the vote not yet counted." DA: "Vi tæller 450 for, 450 imod.|Tællingen lukkes, når uret er nul.|Du er stemmen, der endnu mangler."
- Briefing 2 (scenes/quorum-6.scene). EN: "The Mandate comes up the ridge.|The Remnant come up from the rim.|Both want the count to stop." DA: "Mandatet kommer op ad ryggen.|De Efterladte kommer op fra randen.|Begge vil standse tællingen."
- Briefing 3 (scenes/quorum-6.scene). EN: "Masts 5 and 6 stand in the south.|Their signal is ours to keep.|Motes stay near the core." DA: "Master 5 og 6 står i syd.|Deres signal er vores at holde.|Støvfnuggene holder sig ved kernen."
- At 0 s, say `start`. EN: "Army: ten tiles south of Core A.|Power comes from petals by day.|Core A holds the signal. Keep it." DA: "Hær: ti felter syd for Kerne A.|Strøm kommer fra solblade om dagen.|Kerne A holder signalet. Hold det."
- At 120 s, say `ridge`. EN: "The Mandate comes up the ridge.|Two bulwarks and four troopers.|They count the core." DA: "Mandatet kommer op ad ryggen.|To bolværker og fire astronauter.|De tæller kernen."
- At 240 s, say `hop`. EN: "A hopper flies in from the ridge.|Two troopers come with it.|Stand the army between." DA: "En hopper flyver ind fra ryggen.|To astronauter kommer med den.|Stil hæren imellem."
- At 248 s, say `shadow`. EN: "The shadow lies over Core A now.|Petals give nothing in it.|Hold the army by the core." DA: "Skyggen ligger nu over Kerne A.|Solblade giver intet i den.|Hold hæren ved kernen."
- At 360 s, say `shaft`. EN: "Four riders come up at the shaft.|They come out of the ground there.|Hold the army by the core." DA: "Fire ryttere kommer op ved skakten.|De kommer op af jorden der.|Hold hæren ved kernen."
- At 520 s, say `south`. EN: "The shadow is back from the south.|The count is nearly closed.|Core A must stand." DA: "Skyggen kommer op fra syd igen.|Tællingen er næsten lukket.|Kerne A må stå."
- At 530 s, say `wall`. EN: "The rock in the east is a wall.|It opens as dust, in a little while.|Bulwarks wait behind it." DA: "Klippen i øst er en mur.|Den åbnes til støv om lidt.|Bolværker venter bag den."
- At 540 s, say `open`. EN: "The east wall is dust now.|Bulwarks come through the gap.|Hold the army by the core." DA: "Muren i øst er støv nu.|Bolværker kommer gennem hullet.|Hold hæren ved kernen."
- At 968 s, say `back`. EN: "The shadow is over Core A again.|It closes when the clock is at 0.|Tally waits for the last vote." DA: "Kerne A er i skyggen igen.|Tællingen lukkes til sidst.|Optælleren venter på stemmen."
- Won. EN: "Core A stands when the clock is 0." DA: "Kerne A står, når uret er nul."
- Lost. EN: "Core A is down.|The count closes without us.|Tally has no more to say." DA: "Kerne A er nede.|Tællingen lukkes uden os.|Optælleren har intet mere at sige."

- Later: a radio found in the Core A gallery (no place in the file yet). EN: "Vale: whichever way, we bill." DA: "Vale: Uanset udfald, faktureres."

---

## Open points

- The found texts need a rule that places them; no file has one yet.
- Q5: the margin is 2.2 or more, not the 1.15 to 1.5 band. The glass kills the freight in one shot, so the escort does not change the result.
- Q6: the clock is 1200 s, not the 960 s of the holding-out rule; the lose `time 1208` comes after the win at 1200.
- Q2, Q3, Q5 and Q6: the ordinary person's wins are outside the old per-kind bands (see the test output).
