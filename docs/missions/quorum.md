# The Quorum campaign (Kvorum)

Speaker: **Tally (Optælleren)**. Six missions, 10 to 25 minutes each. They follow the nine days of `docs/WORLD.md` section 1 (rows Q1-Q6). The player is the vote that is missing: the end screen after Q6 asks (`scenes/end-quorum.scene`).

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
| Q1 | Kernen lander / The core lands | D1 05:00 | Dark Sand, south edge | 200 helium banked, or 720 s | collect | core | the field, the hive, the mote |
| Q2 | Mørksandet / The dark sand | D2 06:00 | Dark Sand, west edge | Mandate buildings gone, at 900 s | destroy-all | core and hive | the fight: spark, stilt, foundry, thorn |
| Q3 | Skakten under randen / The shaft under the rim | D3 12:00 | Rim, Boulder Field | Øje and two out, held 150 s, or 600 s | get-out | none | the watcher |
| Q4 | Mastenes nat / The night of the masts | D5 22:40 | Masts Field | masts 1 and 2 standing at 1500 s | defend | masts only | the signal: mast, relay |
| Q5 | Regningen / The invoice | D7 14:00 | Dark Sand edge, Glass Terrace | freight Lagune burnt, or 720 s | destroy-one | core, hive, glass, petals | the Burning Glass, lattice, lance |
| Q6 | Afstemningen / The vote | D9 16:00 | Core A, Dark Sand | Core A standing at 1200 s | hold | core, hive, foundry, masts | none: all is known by Q5 |

---

## Q1. Kernen lander / The core lands

- Day and hour: D1 05:00 (WORLD section 1). Length: 12 min.
- Place: Dark Sand, south edge. Kind: collect. Base: core. New: the field, the hive and the mote.

```toml
foe = "mandate"
clock = 720
buildings = ["hive", "petals"]
units = ["mote"]
win = ["helium 200"]
hold = 0                     # the file gives none: 0
lose = ["time 720", "gone 1 core"]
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
180 say field
240 unit 1 hauler @road
240 move 24,24
240 say hauler
300 dust 16,24
300 dust 18,24
300 dust 20,24
300 dust 22,24
300 dust 24,24
300 dust 26,24
300 say south
360 say north
510 say shadow
"""
[places]
core = [4, 26]
road = [24, 29]
```

- Clock: 720 s on the screen. It ends nothing; `time 720` in Lose ends the mission.
- Start: `core` x1 at its place. 500 sand, 0 helium.
- Allowed units: `mote`.
- Allowed buildings: `hive`, `petals`.
- Places: `core` (4, 26), `road` (24, 29). The core lands on dust. The road is on the south edge, where the Mandate hauler comes up.
- Win: `helium 200` in the bank.
- Lose: `time 720`, or `gone 1 core`.

What happens (the timetable above):
- 0 s: only the core stands. The Mandate counts from orbit; nothing of theirs is on the ground.
- 240 s: a Mandate hauler comes up to the road and moves to 24, 24, at the field's edge.
- 300 s: six 2 x 2 blocks of dark sand in the field's south row (x 16 to 27, y 24 and 25) become dust. The motes must work the north half.
- The shadow: `night` 0 at the start. It moves one tile row north every 8 s; at 510 s the shadow is on the field's south, and petals give nothing in it.
- Outside the signal a mote moves at two thirds of its pace; it does not stop. The say at 100 s (`missions/quorum-1.toml`) still says motes stop, and the briefing says moves slowly: that file text needs a fix.

### Words

- Task. EN: "Raise a hive on dust, by the field.|The motes are your workers.|Bank 200 helium in 12 minutes." DA: "Rejs en bistade på støv ved marken.|Støvfnugene er dine arbejdere.|Få 200 helium i banken på 12 min."
- Side line, first in scenes/quorum-1.scene. EN: "You lead the Quorum.|We count, and we think." DA: "Du leder Kvorum.|Vi tæller, og vi tænker."
- Briefing 1 (scenes/quorum-1.scene). EN: "Core B is down on the south edge.|We count it, and it counts us.|All of it starts from one core." DA: "Kerne B står på sydkanten.|Vi tæller den, og den tæller os.|Alt begynder med en kerne."
- Briefing 2 (scenes/quorum-1.scene). EN: "Dark sand: 1 helium per 4 sand.|Helium thinks. Sand only pays.|The hive keeps the motes at work." DA: "Mørkt sand: 1 helium pr. 4 sand.|Helium tænker. Sand betaler kun.|Bistaden holder fnuggene i gang."
- Briefing 3 (scenes/quorum-1.scene). EN: "Put the hive on dust by the field.|The motes work the field.|A mote outside signal moves slowly." DA: "Sæt bistaden på støv ved marken.|Fnuggene arbejder på marken.|Et fnug uden signal går langsomt."
- Briefing 4 (scenes/quorum-1.scene). EN: "A Mandate ship counts us from orbit.|A hauler comes up the south edge.|Let it. We have the field first." DA: "Mandatskibet tæller os oppefra.|En høster kommer op ad sydkanten.|Lad den. Vi har marken først."
- At 40 s, say `start`. EN: "Hive inside the core's signal.|Field beyond it, on dark sand.|The hive keeps four motes." DA: "Bistaden inden for kernens signal.|Marken uden for, på mørk sand.|Bistaden holder fire fnug."
- At 100 s, say `signal`. EN: "Beyond the signal, motes are slow.|Three motes: each carries 6 sand.|Each 4 sand is 1 helium." DA: "Uden for signal er fnug langsomme.|Tre fnug: hvert bærer 6 sand.|Pr. 4 sand er der 1 helium."
- At 180 s, say `field`. EN: "Field: 12 x 8 tiles of dark sand.|Keep the motes on it.|Helium is what we bank." DA: "Marken: 12 x 8 felter mørk sand.|Hold fnuggene på den.|Helium er det, banken tæller."
- At 240 s, say `hauler`. EN: "A Mandate hauler comes up south.|It takes sand at the field's edge.|Nothing here can stop it yet." DA: "En høster fra Mandatet kommer op.|Den tager sand ved marken.|Intet her kan stoppe den endnu."
- At 300 s, say `south`. EN: "The south rows are dust now.|The hauler has taken them.|Work the north half." DA: "De sydligste rækker er støv nu.|Høsteren har taget dem.|Arbejd på den nordlige halvdel."
- At 360 s, say `north`. EN: "The south rows are dust now.|The hauler still stands on the edge.|Count the north half, and fast." DA: "De sydlige rækker er støv nu.|Høsteren står stadig ved kanten.|Tæl den nordlige halvdel, hurtigt."
- At 510 s, say `shadow`. EN: "The shadow is on the field's south.|Petals give nothing in it.|Motes see one tile less." DA: "Skyggen er nu over markens syd.|Solblade giver intet der.|Fnuggene ser et felt mindre."
- Won. EN: "Two hundred helium in the bank.|We count it." DA: "200 helium i banken.|Vi tæller det."
- Lost. EN: "The count is short.|We count again." DA: "Tællingen er for lav.|Vi tæller igen."

- Later: a radio found at the Corvane office on Dark Sand (no place in the file yet). EN: "Shadow hire per pass: the Quorum." DA: "Skygge-leje pr. passage, til Kvorum."

---

## Q2. Mørksandet / The dark sand

- Day and hour: D2 06:00 (WORLD section 1). Length: 15 min.
- Place: Dark Sand, west edge, with the Mandate landing on the rock. Kind: destroy-all. Base: core and hive. New: the fight: spark, stilt, foundry, thorn.

```toml
foe = "mandate"
clock = 904
buildings = ["hive", "petals", "foundry", "thorn"]
units = ["mote", "spark", "stilt"]
win = ["no-houses foe", "time 900"]
hold = 0                     # the file gives none: 0
lose = ["time 904", "gone 1 core"]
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
240 say borer
300 unit 1 borer @field
300 say sand
360 say next
420 house barracks @barracks as barracks
480 say barracks
600 unit 4 trooper @barracks
600 march @hive
600 say wave
780 unit 4 trooper @barracks
780 march @hive
"""
[places]
core = [24, 4]
landing = [2, 12]
refinery = [18, 22]
barracks = [2, 15]
field = [12, 16]
hive = [24, 12]
```

- Clock: 904 s on the screen. The win is at 900 s; the lose is at 904 s.
- Start: `core` x1, `hive` x1, `mote` x4 in the hive. 400 sand, 0 helium.
- Allowed units: `mote`, `spark`, `stilt`.
- Allowed buildings: `hive`, `petals`, `foundry`, `thorn`.
- Places: `core` (24, 4), `landing` (2, 12), `refinery` (18, 22), `barracks` (2, 15), `field` (12, 16), `hive` (24, 12).
- Win: `no-houses foe` and `time 900`, both at once: the Mandate has no building left when 900 s have run.
- Lose: `time 904`, or `gone 1 core`.

What happens (the timetable above):
- 0 s: the Mandate landing stands on the rock. Two haulers and two troopers stand beside it.
- 180 s: a Mandate refinery stands at `refinery`. It is their store of sand.
- 240 s: the words say that something digs under the field.
- 300 s: a Remnant borer is put at `field`. The words say it takes sand from the tiles within 2, and that nothing is seen.
- 420 s: a Mandate barracks stands at `barracks`.
- 600 s and 780 s: four troopers come out of the barracks and march for the hive.
- The shadow: `night` 0 at the start. The file has no other shadow line.

### Words

- Task. EN: "Destroy every Mandate building.|Hold the core for about 15 minutes." DA: "Ødelæg alle Mandatets bygninger.|Hold kernen i ca. 15 minutter."
- Briefing 1 (scenes/quorum-2.scene). EN: "The Mandate is down on the rock.|They want the dark sand's helium.|We count them, then we stop them." DA: "Mandatet er landet på klippen.|De vil have helium fra mørkt sand.|Vi tæller dem, så stopper vi dem."
- Briefing 2 (scenes/quorum-2.scene). EN: "Sparks swarm. Keep three together.|Fast beats long, long beats heavy,|heavy beats fast. Learn that first." DA: "Gnister i flok. Hold tre sammen.|Hurtig slår lang, lang slår tung,|tung slår hurtig. Lær det først."
- Briefing 3 (scenes/quorum-2.scene). EN: "Stilts in front, sparks beside.|Put the foundry on dust by the hive.|Thorns guard what you have." DA: "Stylter forrest, gnister ved siden.|Sæt støberiet på støv ved bistaden.|Torne vogter det, du har."
- At 60 s, say `start`. EN: "Sparks swarm: keep three together.|Fast beats long, long beats heavy,|heavy beats fast. Learn that first." DA: "Gnister i flok: hold tre sammen.|Hurtig slår lang, lang slår tung,|tung slår hurtig. Lær det først."
- At 150 s, say `refinery`. EN: "The Mandate's refinery goes up.|It is their store of sand.|Take it down: it counts for them." DA: "Mandatets raffinaderi bygges nu.|Det er deres lager af sand.|Tag det: det tæller for dem."
- At 240 s, say `borer`. EN: "Something digs under the field.|Nothing is seen. No cause counted.|The motes come back light." DA: "Noget graver under marken.|Intet ses. Ingen årsag tælles.|Fnuggene kommer halvtomme tilbage."
- At 300 s, say `sand`. EN: "Sand goes missing under the field.|A borer takes it from 2 tiles off.|Find it, and shoot it." DA: "Sand forsvinder under marken.|En bor tager den fra 2 felter væk.|Find den, og skyd den."
- At 360 s, say `next`. EN: "A barracks is next, by the landing.|Stilts hold the front.|Sparks shoot from behind them." DA: "En kaserne er næste, ved landingen.|Stylter holder forfronten.|Gnister skyder bagved."
- At 480 s, say `barracks`. EN: "The barracks stands by the landing.|Its troopers come out in fours.|Stilts first, sparks behind them." DA: "Kasernen står ved landingen.|Dens astronauter kommer ud i fire.|Stylter først, gnister bagved."
- At 600 s, say `wave`. EN: "Four troopers march for the hive.|They count the hive as a target.|Keep the sparks together." DA: "Fire astronauter går mod bistaden.|De tæller bistaden som mål.|Hold gnisterne samlet."
- Won. EN: "Their three buildings are gone.|We count zero Mandate buildings." DA: "Deres tre bygninger er væk.|Vi tæller nul Mandat-bygninger."
- Lost. EN: "The core falls.|Or time runs out with one standing." DA: "Kernen falder.|Eller tiden er ude, mens en står."

- Later: a radio found at the landing on the rock (no place in the file yet). EN: "Corvane owns the sand. Clause 4." DA: "Corvane ejer sanden. Punkt 4."

---

## Q3. Skakten under randen / The shaft under the rim

- Day and hour: D3 12:00 (WORLD section 1). Length: 10 min.
- Place: The Rim, Boulder Field. Kind: get-out. Base: none. Nothing can be built here. New: the watcher (Øje) shows what hides.

```toml
foe = "mandate"
clock = 600
buildings = []
units = []
win = ["at 3 eye s1 s2 @exit"]
hold = 150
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
0   unit 1 stilt @start
0   unit 1 trooper @guard
0   house shaft @sh3 as sh3
0   house shaft @sh4 as sh4
40  say start
80  say guard
120 say riders
120 unit 1 rider @sh3
120 march @start
200 unit 1 rider @sh4
200 march @start
200 say four
"""
[places]
start = [11, 9]
guard = [24, 22]
sh3 = [20, 4]
sh4 = [20, 24]
exit = [27, 22]
```

- Clock: 600 s on the screen. It ends nothing; `time 600` in Lose ends the mission.
- Start: `watcher` x1 (Øje), `spark` x2 and `stilt` x1 at `start`. 0 sand, 0 helium.
- Allowed units: none.
- Allowed buildings: none.
- Places: `start` (11, 9), `guard` (24, 22), `sh3` (20, 4), `sh4` (20, 24), `exit` (27, 22). The boulders stop all units.
- Win: `at 3 eye s1 s2 @exit`, held for 150 s: Øje and both sparks within 2 tiles of the exit.
- Lose: `time 600`, or `gone 1 eye` (Øje is destroyed).

What happens (the timetable above):
- 0 s: a Mandate trooper stands still at `guard`. Two Remnant shafts stand in the rim at `sh3` and `sh4`.
- 120 s: a rider comes up out of shaft 3 and goes for `start`.
- 200 s: a rider comes up out of shaft 4 and goes for `start`.
- The shadow: `night` 0 at the start; the file has no other shadow line.

### Words

- Task. EN: "Get Øje and two more out, east.|Hold the exit 2 and a half minutes.|Øje must live. You have 10 minutes." DA: "Før Øje og to andre ud mod øst.|Hold udgangen i 2 1/2 minut.|Øje må ikke dø. Du har 10 minutter."
- Briefing 1 (scenes/quorum-3.scene). EN: "Øje has seen a shaft in the rim.|A trooper stood still. Others came.|No base here. Nothing can be built." DA: "Øje har set en skakt i randen.|En astronaut stod stille. Flere kom.|Her er ingen base. Intet kan bygges."
- Briefing 2 (scenes/quorum-3.scene). EN: "The Remnant hear every move here.|Two shafts stand in the rim.|Walk slowly. Riders come from them." DA: "De Efterladte hører hver bevægelse.|To skakter står i randen.|Gå langsomt. Ryttere kommer fra dem."
- Briefing 3 (scenes/quorum-3.scene). EN: "Øje sees 9 tiles round it.|Hover crosses the rim; legs cannot.|Go east round the end of the rim." DA: "Øjet ser 9 felter om sig.|Svæv over randen. Ben kan ikke.|Gå øst om enden af randen."
- At 40 s, say `start`. EN: "Øje sees 9 tiles round it.|Hover crosses the rim; legs cannot.|Go east through the gap in the ring." DA: "Øjet ser 9 felter om sig.|Svæv over randen. Ben kan ikke.|Gå øst gennem åbningen i ringen."
- At 80 s, say `guard`. EN: "A trooper stood by the exit.|Sparks shoot it; Øje stays behind." DA: "En astronaut stod ved udgangen.|Gnister skyder den; Øje bliver bag."
- At 120 s, say `riders`. EN: "A rider comes up out of shaft 3.|It is fast, and comes to our start.|Leave the start to it." DA: "En rytter kommer op af skakt 3.|Den er hurtig, mod vores start.|Forlad starten til den."
- At 200 s, say `four`. EN: "Another rider comes out of shaft 4.|It comes to the same place.|Hold the exit until it passes." DA: "En rytter kommer op af skakt 4.|Den kommer til samme sted.|Hold udgangen, til den er forbi."
- Won. EN: "Øje and two more are out.|East, past the rim." DA: "Øje og to andre er ude.|Mod øst, forbi randen."
- Lost. EN: "Øje is lost.|Or the ten minutes run out." DA: "Øje er tabt.|Eller de ti minutter løber ud."

- Later: a radio found at the south shaft wall (no place in the file yet). EN: "Shaft 9 is not on the invoice." DA: "Skakt 9 står ikke på fakturaen."

---

## Q4. Mastenes nat / The night of the masts

- Day and hour: D5 22:40 (WORLD section 1). Length: 25 min. Dawn comes at 1500 s, about 03:10 on the sea.
- Place: Masts Field. Kind: defend. Base: masts only. There is no core in this mission. New: the signal: mast and relay.

```toml
foe = "mandate"
clock = 1504
buildings = ["mast"]
units = []
win = ["time 1500"]
hold = 0                     # the file gives none: 0
lose = ["gone 1 mast1 mast2"]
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
150 unit 2 trooper @road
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
600 unit 2 bulwark @road
600 hunt mast1
660 say pass
720 unit 2 trooper @road
720 move @road
780 say watch
840 march @mast2
900 say second
900 unit 1 rider @mast1
900 hunt mast1
960 say watch
1072 say third
1200 unit 1 bulwark @road
1200 attack @mid
1260 say near
1440 say dawn
"""
[places]
mast1 = [8, 18]
mast2 = [16, 18]
army = [14, 24]
mid = [12, 18]
road = [2, 28]
hop = [28, 4]
```

- Clock: 1504 s on the screen. The win is dawn, `time 1500`.
- Start: `mast` x2 at `mast1` and `mast2`; `stilt` x3, `lance` x2, `spark` x2, `watcher` x1 and `relay` x1 at `army`. 0 sand, 0 helium.
- Allowed units: none.
- Allowed buildings: `mast`.
- Places: `mast1` (8, 18), `mast2` (16, 18), `army` (14, 24), `mid` (12, 18), `road` (2, 28), `hop` (28, 4).
- Win: `time 1500`, dawn. A mast lost before then is a loss first.
- Lose: `gone 1 mast1 mast2`: one of mast 1 and mast 2 is destroyed.

What happens (the timetable above):
- 150 s: a bulwark and two troopers come up at `road` and attack towards `mid`.
- 200 s: a rider comes up under mast 2 and goes for it.
- 240 s: a hopper is set down at `hop` with two troopers; they attack towards `mid`.
- 330 s: two more troopers stand at the road. They march for `mid` at 400 s.
- 460 s: a rider comes up under mast 1 and goes for it.
- 600 s: two bulwarks come up at the road and go for mast 1.
- 720 s: two troopers stand at the road. They march for mast 2 at 840 s.
- 900 s: a rider comes up under mast 1 and goes for it.
- 1200 s: a bulwark comes up at the road and attacks towards `mid`.
- 1260 s and 1440 s: the words say that dawn is near.
- The shadow: the words at 780, 960 and 1072 s say it lies over the masts.


### Words

- Task. EN: "Keep masts 1 and 2 standing.|Until dawn, about 25 minutes." DA: "Hold mast 1 og 2 stående.|Til daggry, om ca. 25 minutter."
- Briefing 1 (scenes/quorum-4.scene). EN: "The sea goes dark again and again.|In the dark the Quorum thinks best.|Our units shoot faster then." DA: "Havet bliver mørkt igen og igen.|I mørket tænker Kvorum bedst.|Vores enheder skyder hurtigere."
- Briefing 2 (scenes/quorum-4.scene). EN: "The masts are our one army.|Break one, and a piece of it breaks.|Keep masts 1 and 2: the signal." DA: "Masterne er hele vores hær.|Brækker man en, går en del af den.|Hold mast 1 og 2: signalet."
- Briefing 3 (scenes/quorum-4.scene). EN: "Bulwarks come down the ridge.|We do not know what comes after.|Stand firm." DA: "Bolværkene kommer ned ad ryggen.|Vi ved ikke hvad der kommer efter.|Stå fast."
- At 0 s, say `start`. EN: "The shadow comes over the masts.|In shadow, the Quorum thinks best.|Keep the army between masts 1 and 2." DA: "Skyggen kommer over masterne.|I skyggen tænker Kvorum bedst.|Hold hæren mellem mast 1 og 2."
- At 150 s, say `ridge`. EN: "Bulwark, troopers up the ridge.|They come from the south-west road.|Meet them between the masts." DA: "Bolværk og astronauter op ad ryggen.|De kommer fra sydvestvejen.|Mød dem mellem masterne."
- At 200 s, say `mole`. EN: "A rider comes up under mast 2.|It comes out of the ground there.|Keep the army on it." DA: "En rytter kommer op under mast 2.|Den kommer op af jorden der.|Hold hæren på den."
- At 240 s, say `hop`. EN: "A hopper flies in from north-east.|Troopers come with it.|They come to the middle from there." DA: "En hopper flyver ind fra nordøst.|Astronauter kommer med den.|De kommer til midten derfra."
- At 320 s, say `wait`. EN: "Nothing comes for a while.|The army holds the middle.|Count the masts: two must stand." DA: "Intet kommer et stykke tid.|Hæren holder midten.|Tæl masterne: to skal stå."
- At 400 s, say `road`. EN: "Troopers walk the south-west road.|They come to the army.|Shoot first, then close in." DA: "Astronauter går ad sydvestvejen.|De kommer til hæren.|Skyd først, og gå så nærmere."
- At 460 s, say `rider`. EN: "Another rider comes from the ground.|It comes up under mast 1.|Stand with the army." DA: "Endnu en rytter kommer op af jorden.|Den kommer op under mast 1.|Stå med hæren."
- At 660 s, say `pass`. EN: "Bulwarks come up the road again.|They come to the army at mid.|Hold the army round the masts." DA: "Bolværker kommer igen ad vejen.|De kommer til hæren ved midten.|Hold hæren rundt om masterne."
- At 780 s, say `watch`. EN: "The shadow is over the masts.|Quorum guns reload faster in it.|Watch the south-west road." DA: "Skyggen er over masterne.|Kvorums våben skyder hurtigt i den.|Hold øje med sydvestvejen."
- At 900 s, say `second`. EN: "A rider comes up under mast 1.|It goes for the mast.|Stand with the army." DA: "En rytter kommer op under mast 1.|Den går mod masten.|Stå med hæren."
- At 960 s, say `watch`. EN: "The shadow is over the masts.|Quorum guns reload faster in it.|Watch the south-west road." DA: "Skyggen er over masterne.|Kvorums våben skyder hurtigt i den.|Hold øje med sydvestvejen."
- At 1072 s, say `third`. EN: "The shadow is on the masts again.|Dawn comes at 1500 seconds.|Keep both masts standing." DA: "Skyggen er på masterne igen.|Daggry kommer ved 1500 sekunder.|Hold begge master stående."
- At 1260 s, say `near`. EN: "Keep both masts up.|Dawn is at 1500 seconds.|Hold on." DA: "Hold begge master oppe.|Daggry er ved 1500 sekunder.|Hold ud."
- At 1440 s, say `dawn`. EN: "Dawn is close.|Masts 1 and 2 must still stand.|Hold on." DA: "Daggry er tæt på.|Mast 1 og 2 skal stadig stå.|Hold ud."
- Won. EN: "Mast 1 and 2 stand at dawn.|The signal holds. We count it." DA: "Mast 1 og 2 står ved daggry.|Signalet holder. Vi tæller det."
- Lost. EN: "Mast 1 or 2 is lost.|The signal is lost with it." DA: "Mast 1 eller 2 er tabt.|Signalet går tabt med den."

- Later: a radio found at mast 1 (no place in the file yet). EN: "On lease from Corvane. Billed." DA: "Lejet af Corvane. Faktureres."

---

## Q5. Regningen / The invoice

- Day and hour: D7 14:00 (the Lagune lands; WORLD section 1). Length: 12 min.
- Place: Dark Sand edge, with the Glass Terrace. Kind: destroy-one. Base: core, hive, glass and petals; the Burning Glass stands at 0 s and is charged after 180 s. New: the Burning Glass, the lattice and the lance.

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
208 say sun
379 move @hive
380 unit 1 hauler @landing as freight
380 say landed
400 unit 2 bulwark @west
400 unit 1 petrel @west
400 say escort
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
guard = [10, 18]
```

- Clock: 720 s on the screen. The lose at 720 s is `time 720`.
- Start: `core` x1, `hive` x1, `glass` x1 and `petals` x1 at their places; `mote` x4, `stilt` x2, `spark` x2, `watcher` x1 and `lance` x1 at `hive`. 400 sand, 0 helium.
- Allowed units: `mote`, `spark`, `stilt`, `watcher`, `relay`, `lance`.
- Allowed buildings: `hive`, `petals`, `foundry`, `thorn`, `mast`, `lattice`.
- Places: `core` (10, 2), `hive` (18, 4), `glass` (16, 8), `petal` (12, 4), `landing` (12, 26), `south` (14, 30), `west` (1, 18), `guard` (10, 18).
- Win: `gone 1 freight`: the freight Lagune is destroyed.
- Lose: `time 720`, or `at 1 freight @south`: the freight is within 2 tiles of the south edge.

What happens (the timetable above):
- 0 s: the glass stands, not yet charged. It is charged at 180 s, three minutes, as the briefing says. The say at 0 s still says it is charged already: that file text needs a fix. Once charged it fires 160 on 3 x 3 tiles, in the sun.
- 112 s: the words say the shadow covers the glass. 208 s: the glass is in the sun again.
- 380 s: a Mandate freight, Lagune, lands at `landing` and loads.
- 400 s: two bulwarks and a petrel come in at `west`.
- 464 s: the words say the shadow is on the glass again.
- 470 s: `move @south`: the freight and the units put since the last order go to the south edge.

### Words

- Task. EN: "Burn the freight Lagune in the sun.|Stop it before the south edge." DA: "Brænd fragten Lagune i solen.|Stop den før sydkanten."
- Briefing 1 (scenes/quorum-5.scene). EN: "Lagune lands on our edge.|A freight, with a ledger on board.|Our glass is ready in three minutes." DA: "Fragten Lagune lander ved kanten.|Fra Corvane, med en hovedbog.|Glasset er klart om tre minutter."
- Briefing 2 (scenes/quorum-5.scene). EN: "Glass and target both in sun.|Four seconds, on a square of 3 by 3.|Shoot the freight while it loads." DA: "Glas og mål skal være i solen.|Fire sekunder, på 3 x 3 felter.|Skyd fragten, mens den laster."
- Briefing 3 (scenes/quorum-5.scene). EN: "Escort comes from the west soon.|Two bulwarks, a petrel. Do not wait.|The sun does not wait either." DA: "Eskorten kommer fra vest snart.|To bolværker og en stormsvale.|Vent ikke. Solen venter heller ikke."
- At 0 s, say `start`. EN: "Our glass stands. Three minutes to|charge. It fires 160 on 3 by 3.|Keep it in the sun. Watch the west." DA: "Vores glas står. Det lades på tre|minutter. Det skyder 160 på 3 x 3.|Hold det i solen. Hold øje mod vest."
- At 112 s, say `shadow`. EN: "The shadow covers the glass now.|The glass cannot fire into shadow.|It will be back in the sun soon." DA: "Skyggen dækker glasset nu.|Glasset skyder ikke ind i skyggen.|Det kommer snart tilbage i solen."
- At 208 s, say `sun`. EN: "The glass is in the sun again.|It can fire now, at what is in sun." DA: "Glasset er i solen igen.|Det kan skyde nu, på alt i solen."
- At 380 s, say `landed`. EN: "Lagune is down on the sand edge.|It loads for 90 s, then goes south.|The ledger box is in it." DA: "Lagune er landet ved kanten.|Den laster i 90 sekunder, så sydpå.|Hovedbogen er i kassen."
- At 400 s, say `escort`. EN: "Two bulwarks and a petrel come in.|From the west, with the freight.|The glass does not wait for them." DA: "Eskorten kommer fra vest nu.|De kører med fragten sydpå.|Glasset venter ikke på dem."
- At 464 s, say `south`. EN: "The shadow is on the glass again.|The glass cannot fire into shadow.|The freight must burn before." DA: "Skyggen er på glasset igen.|Glasset skyder ikke ind i skyggen.|Fragten må brændes før."
- At 470 s, say `leaves`. EN: "Lagune moves south with the ledger.|A moving freight is hard to burn.|Stop it now if you can." DA: "Lagune kører sydpå med hovedbogen.|Et bevægeligt mål er svært at ramme.|Stop den, mens du kan."
- Won. EN: "Lagune is burnt. The ledger is lost.|We count one freight less." DA: "Lagune er brændt. Hovedbogen tabt.|Vi tæller en fragt mindre."
- Lost. EN: "Lagune is gone with the ledger.|We will be billed for it, again." DA: "Lagune er væk med hovedbogen.|Vi bliver faktureret for det igen."

- Later: a radio found in the Glass Terrace hut (no place in the file yet). EN: "Manifest: one ledger. Do not open." DA: "Manifest: én hovedbog. Åbnes ikke."

---

## Q6. Afstemningen / The vote

- Day and hour: D9 16:00, the hour of the vote. The count closes when the clock is out. Length: 20 min (1200 s).
- Place: Core A, Dark Sand, north edge. Kind: hold. Base: core, hive, foundry and two masts. New: none. Everything in it was taught by Q5.

```toml
foe = "mandate"
clock = 1200
buildings = ["hive", "petals", "foundry", "thorn", "mast", "lattice"]
units = ["mote", "spark", "stilt", "watcher", "relay", "lance"]
win = ["time 1200"]
hold = 0                     # the file gives none: 0
lose = ["gone 1 core"]
map = """
................
..........b.....
..ssssssssssss..
..ss.sssssssss..
..ssddddddddssss
..ssddddddddssss
..ssddddddddssss
..ssddddddddssss
..ssddddddddssss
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
shaft = [24, 20]
```

- Clock: 1200 s on the screen. The count closes when it is out, and the win is `time 1200`.
- Start: `core` x1, `hive` x1, `foundry` x1, `mast` x2 at `mast5` and `mast6`, `mote` x4, `stilt` x4, `lance` x2, `spark` x2, `watcher` x1 and `relay` x1. 400 sand, 0 helium.
- Allowed units: `mote`, `spark`, `stilt`, `watcher`, `relay`, `lance`.
- Allowed buildings: `hive`, `petals`, `foundry`, `thorn`, `mast`, `lattice`. No glass.
- Places: `core` (14, 2), `hive` (8, 6), `foundry` (18, 2), `army` (14, 12), `mast5` (8, 18), `mast6` (20, 18), `ridge` (1, 28), `shaft` (24, 20).
- Win: `time 1200`: Core A stands when the count closes.
- Lose: `gone 1 core`: Core A is destroyed.

What happens (the timetable above):
- 0 s: the army stands at `army`; masts 5 and 6 stand in the south of the field.
- 120 s: two bulwarks and four troopers come up the ridge at `ridge` and march for the core.
- 240 s: a hopper and two troopers come from the ridge and march for the core.
- 248 s: the words say the shadow lies over Core A.
- 360 s: four riders come up out of the shaft at `shaft` and march for the core.
- 500 s: a bulwark and a trooper come from the ridge and march for the core.
- 520 s: the shadow is back from the south.
- 968 s: the words say Core A is in the shadow again.
- 1000 s: two bulwarks and two troopers come from the ridge and march for the core.
- After the count the end screen asks the player for the last vote (`scenes/end-quorum.scene`).

### Words

- Task. EN: "Hold Core A and its signal.|Until the count closes at 16:00." DA: "Hold Kerne A og signalet.|Til tællingen lukkes kl. 16:00."
- Briefing 1 (scenes/quorum-6.scene). EN: "We count 450 for, 450 against.|The count closes at 16:00.|You are the vote not yet counted." DA: "Vi tæller 450 for, 450 imod.|Tællingen lukkes kl. 16:00.|Du er stemmen, der endnu mangler."
- Briefing 2 (scenes/quorum-6.scene). EN: "The Mandate comes up the ridge.|The Remnant come up from the rim.|Both want the count to stop." DA: "Mandatet kommer op ad ryggen.|De Efterladte kommer op fra randen.|Begge vil standse tællingen."
- Briefing 3 (scenes/quorum-6.scene). EN: "Masts 5 and 6 stand in the south.|Their signal is ours to keep.|Motes stay near the core." DA: "Master 5 og 6 står i syd.|Deres signal er vores at holde.|Fnuggene holder sig ved kernen."
- At 0 s, say `start`. EN: "We count 450 for, 450 against.|Core A holds the signal. Keep it.|The army stands in the middle." DA: "Vi tæller 450 for, 450 imod.|Kerne A holder signalet. Hold det.|Hæren står midt på marken."
- At 120 s, say `ridge`. EN: "The Mandate comes up the ridge.|Two bulwarks and four troopers.|They count the core." DA: "Mandatet kommer op ad ryggen.|To bolværker og fire soldater.|De tæller kernen."
- At 240 s, say `hop`. EN: "A hopper flies in from the ridge.|Two troopers come with it.|Stand the army between." DA: "En hopper flyver ind fra ryggen.|To soldater kommer med den.|Stil hæren imellem."
- At 248 s, say `shadow`. EN: "The shadow lies over Core A now.|Quorum shoots faster in it.|Hold the army by the core." DA: "Skyggen ligger nu over Kerne A.|Kvorum skyder hurtigere i den.|Hold hæren ved kernen."
- At 360 s, say `shaft`. EN: "Four riders come up at the shaft.|They come out of the ground there.|Hold the army by the core." DA: "Fire ryttere kommer op ved skakten.|De kommer op af jorden der.|Hold hæren ved kernen."
- At 520 s, say `south`. EN: "The shadow is back from the south.|The count is nearly closed.|Core A must stand." DA: "Skyggen kommer op fra syd igen.|Tællingen er næsten lukket.|Kerne A må stå."
- At 968 s, say `back`. EN: "Core A is in the band again.|The count closes at the end.|Tally waits for the last vote." DA: "Kerne A er i skyggen igen.|Tællingen lukkes til sidst.|Optælleren venter på stemmen."
- Won. EN: "Core A stands at the close." DA: "Kerne A står, da tællingen lukkes."
- Lost. EN: "Core A is down.|The count closes without us.|Tally has no more to say." DA: "Kerne A er nede.|Tællingen lukkes uden os.|Optælleren har intet mere at sige."

- Later: a radio found in the Core A gallery (no place in the file yet). EN: "Vale: whichever way, we bill." DA: "Vale: Uanset udfald, faktureres."

---

## Open points

- The found texts need a rule that places them; no file has one yet.
