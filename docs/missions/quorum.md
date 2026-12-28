# The Quorum campaign (Kvorum)

Speaker: **Tally (Optælleren)**. Six missions, 10 to 25 minutes each. They follow the nine days of `docs/WORLD.md` section 1 (rows Q1-Q6). The player is the vote that is missing: the last screen of Q6 asks.

Conventions used below:
- Map: 32 x 32 letters, each letter 2 x 2 tiles (64 x 64 tiles). Letters: `.` dust, `s` sand, `d` dark sand, `r` rock, `o` boulder, `#` crater rim. Digits 1-9 are places, explained under each map. North is the top row. Letter row i covers tile rows 2i and 2i+1.
- Ids are roster ids (`rules/roster.toml`). "Start" lists the Quorum's units and buildings at 0 s. "Enemy" lists what comes and when.
- Mission clock: seconds of play. The band (the shadow) moves one tile row north every 8 s (roster `[sun]`, tile_ticks 80). Each mission gives S, the second at which the band's front enters the south edge (tile row 63), from `docs/WORLD.md` section 1. Tile row r is dark from S + (63 - r) x 8 s for 208 s, sunny for 512 s, and the loop is 720 s. Every dark window below is computed from S with `test-results/quorum_band.py`.
- "Dark from X" for a place means its south tile row; its north tile row is dark 8 s later.
- Each text screen has at most 3 lines of 36 signs; a line break is written as `|` in the source.

| No. | Name (da / en) | Day, hour | Place | Ends by | Kind | Base at start | New thing |
|---|---|---|---|---|---|---|---|
| Q1 | Kernen lander / The core lands | D1 05:00 | Dark Sand, south edge | collect 200 helium | collect | core | the field, the hive, the mote |
| Q2 | Mørksandet / The dark sand | D2 06:00 | Dark Sand, west edge | Mandate buildings gone | destroy-all | core and hive | the fight: spark, stilt, foundry, thorn |
| Q3 | Skakten under randen / The shaft under the rim | D3 12:00 | Rim, Boulder Field | Øje and two out | get-out | none | the watcher, a way shot through boulders |
| Q4 | Mastenes nat / The night of the masts | D5 22:40 | Masts Field | masts 1 and 2 at dawn, 1500 s | defend | masts only | the signal: mast, relay |
| Q5 | Regningen / The invoice | D7 14:00 | Dark Sand edge, Glass Terrace | freight Lagune burnt | destroy-one | core and hive, glass ready | the Burning Glass |
| Q6 | Afstemningen / The vote | D9 16:00 | Core A, Dark Sand | Core A holds when the count closes | hold | core, hive, foundry, masts | none: all is known by Q5 |

---

## Q1. Kernen lander / The core lands

- Day and hour: D1 05:00 (WORLD section 1).
- Place: Dark Sand, south edge (Mørksandet, sydkanten).
- Length: 12 min (720 s).
- Kind: collect
- Base: core
- New: the field and the hive: motes carry dark sand, the hive keeps them working.
- Band: S = 420. The field's south edge (tile rows 52-53) is dark from 500 s; its north edge (tile rows 38-39) from 612 s.

- Task EN: "Raise a hive on the dark sand.|Bank 200 helium in 12 minutes."
- Task DA: "Rejs en bistade på mørk sand.|Få 200 helium i banken på 12 min."

- Brief EN 1: "Core B is down on the south edge.|We count it, and it counts us.|All of it starts from one core."
- Brief DA 1: "Kerne B står på sydkanten.|Vi tæller den, og den tæller os.|Alt begynder med én kerne."
- Brief EN 2: "Dark sand: 1 helium per 4 sand.|Helium thinks. Sand only pays.|The hive keeps the motes at work."
- Brief DA 2: "Mørk sand: 1 helium pr. 4 sand.|Helium tænker. Sand betaler kun.|Bistaden holder fnuggene i gang."
- Brief EN 3: "Put the hive on dust by the field.|The motes work the field.|A mote outside signal stops."
- Brief DA 3: "Sæt bistaden på støv ved marken.|Fnuggene arbejder på marken.|Et fnug uden signal står stille."
- Brief EN 4: "A Mandate ship counts us from orbit.|A hauler comes up the south edge.|Let it. We have the field first."
- Brief DA 4: "Mandatskibet tæller os oppefra.|En høster kommer op ad sydkanten.|Lad den. Vi har marken først."

Map (Q1):
```
................................
................................
##############....##############
................................
................................
................................
..ssss..........................
..ssss..........................
..ssss..........................
..ssss..........................
................................
................................
...........................oo...
................................
....oo..........................
.....o..........................
............2...................
................................
................................
.........dddddddddd.............
.........dddddddddd.............
.........dddddddddd.............
.........dddddddddd...sssss.....
.........dddddddddd...sssss.....
...3.....dddddddddd...sssss.....
.........dddddddddd...sssss.....
.........dddddddddd...sssss.rrrr
............................rrrr
.............1..............rrrr
............................rrrr
............................rrrr
.........................4......
```

- `1` core landing, on dust (Core B lands here).
- `2` hive site, dust north of the field.
- `3` Corvane office, Dark Sand (the found radio line is here).
- `4` south edge: where the Mandate hauler comes up.

- Start: `core` x1 at 1; 400 sand, 0 helium.
- Allowed units: `mote`
- Allowed buildings: `hive`, `petals`
- Enemy Mandate: `hauler` x1 from 4 at 240 s.
- Enemy Remnant: none.

- 0 s: the Mandate ship is in orbit and counts. Nothing is on the ground.
- 240 s: the hauler drives up from 4 to the field's edge on wheels.
- 300 s: the hauler has taken the two south rows of the field (surprise).
- 420 s: the band's front enters from the south edge (S).
- 500 s: the band reaches the field's south edge.
- 612 s: the band reaches the field's north edge.
- 720 s: the twelve minutes end.

- Event 240 s EN: "A Mandate hauler comes up south.|It takes sand at the field's edge.|Nothing here can stop it yet."
- Event 240 s DA: "En høster fra Mandatet kommer op.|Den tager sand ved marken.|Intet her kan stoppe den endnu."
- Event 300 s EN: "The south rows are dust now.|The hauler has taken them.|Work the north half."
- Event 300 s DA: "De sydligste rækker er støv nu.|Høsteren har taget dem.|Arbejd på den nordlige halvdel."
- Event 510 s EN: "The shadow is on the field's south.|Petals give nothing in it.|Motes see one tile less."
- Event 510 s DA: "Skyggen er nu på markens syd.|Solblade giver intet der.|Fnuggene ser et felt mindre."

- Win: 200 helium in the bank before the twelve minutes end.
- Win EN: "Two hundred helium in the bank.|We count it."
- Win DA: "200 helium i banken.|Vi tæller det."
- Lose: the clock ends with less than 200 helium in the bank.
- Lose EN: "The count is short.|We count again."
- Lose DA: "Tællingen er for lav.|Vi tæller igen."

- Surprise: at 300 s the hauler strips the south two rows of the field; the motes must move north.
- Shadow: the band enters at 420 s. The field's south edge is dark from 500 s and its north edge from 612 s; the mission ends at 720 s. Petals give 0 power in the dark; the motes see one tile less (UNITS.md: every unit sees one tile less in the band).
- Found at `3` (Corvane office): Radio EN: "Shadow hire per pass: the Quorum."
- Radio DA: "Skygge-leje pr. passage, til Kvorum."

---

## Q2. Mørksandet / The dark sand

- Day and hour: D2 06:00 (WORLD section 1).
- Place: Dark Sand, west edge, with the Mandate landing on the rock (Mørksandet, vestkanten).
- Length: 15 min (900 s).
- Kind: destroy-all
- Base: core and hive
- New: the fight: spark, stilt, foundry, thorn. Fast beats long, long beats heavy, heavy beats fast.
- Band: S = 600. Before S the band's last pass is over the north: the core's rows are dark 344-560 s, the hive site's 280-496 s, the landing and refinery site's 152-368 s, the barracks site's 120-328 s. The field's north rows are dark 272-480 s and its south edge from 712 s.

- Task EN: "Destroy every Mandate building.|Hold the core for 15 minutes."
- Task DA: "Ødelæg alle Mandatets bygninger.|Hold kernen i 15 minutter."

- Brief EN 1: "The Mandate is down on the rock.|They want the dark sand's helium.|We count them, then we stop them."
- Brief DA 1: "Mandatet er landet på klippen.|De vil have helium fra mørksandet.|Vi tæller dem, så stopper vi dem."
- Brief EN 2: "Sparks swarm. Keep three together.|Fast beats long, long beats heavy,|heavy beats fast. Learn that first."
- Brief DA 2: "Gnister i flok. Hold tre sammen.|Hurtig slår lang, lang slår tung,|tung slår hurtig. Lær det først."
- Brief EN 3: "Stilts in front, sparks beside.|Put the foundry on dust by the hive.|Thorns guard what you have."
- Brief DA 3: "Stylter forrest, gnister ved siden.|Sæt støberiet på støv ved bistaden.|Torne vogter det, du har."

Map (Q2):
```
................................
................................
............oo............1.....
................................
....ssssssssssssssssssssssss....
....ssssssssssssssssssssssss....
....ssssssssssssssssss2sssss....
....sddddddddddddddddddddsss....
....sddddddddddddddddddddsss....
....sddddddddddddddddddddsss....
....sddddddddddddddddddddsss....
....sddddddddddddddddddddsss....
rrrrrddddddddddddddddddddsss....
rrrr4ddddddddddddddddddddsss....
rr3rr5dddddddddddddddddddsss....
rrrrrddddddddddddddddddddsss....
rrr6rddddddddddddddddddddsso....
rrrrrddddddddddddddddddddsso....
....sddddddddddddddddddddsss....
....sddddddddddddddddddddsss....
....sddddddddddddddddddddsss....
....sddddddddddddddddddddsss....
....sddddddddddddddddddddsss....
....sddddddddddddddddddddsss....
....sddddddddddddddddddddsss....
....ssssssssssssssssssssssss....
....ssssssssssssssssssssssss....
....ssssssssssssssssssssssss....
......................#########.
......................#########.
................................
................................
```

- `1` core, north-east on the sand.
- `2` hive site, on the sand north of the field.
- `3` Mandate landing, on rock (main building, 250 hp).
- `4` Mandate haulers and troopers beside the landing.
- `5` refinery site, on the dark sand's west edge (placed at 180 s).
- `6` barracks site, on rock by the landing (placed at 420 s).

- Start: `core` x1 at 1; `hive` x1 at 2; `mote` x4 in the hive; 400 sand, 0 helium.
- Allowed units: `mote`, `spark`, `stilt`
- Allowed buildings: `hive`, `petals`, `foundry`, `thorn`
- Enemy Mandate: `landing` x1 at 3; `hauler` x2 and `trooper` x2 at 4; `refinery` x1 at 5 from 180 s; `barracks` x1 at 6 from 420 s; `trooper` x4 more from the barracks at 600 s.
- Enemy Remnant: `borer` x1, dug in under the field from 300 s, unseen.

- 0 s: the landing stands with two haulers and two troopers beside it.
- 60 s: the haulers drive out to the field's edge.
- 180 s: the refinery is placed at 5 (26 s to build).
- 300 s: the borer digs in under the field and takes sand from the tiles within 2 (surprise).
- 420 s: the barracks is placed at 6 (14 s to build).
- 600 s: the band's front enters from the south edge. The barracks has made four troopers; they march for the hive.
- 712 s: the band reaches the field's south edge.
- 900 s: the fifteen minutes end.

- Event 180 s EN: "The Mandate's refinery goes up.|It unloads 8 sand a second.|Count the haulers beside it."
- Event 180 s DA: "Mandatets raffinaderi bygges nu.|Det tager 8 sand i sekundet.|Tæl høsterne ved den."
- Event 300 s EN: "Sand goes missing under the field.|Nothing is seen. No cause counted.|The motes come back light."
- Event 300 s DA: "Sand forsvinder under marken.|Intet ses. Ingen årsag tælles.|Fnuggene kommer halvtomme tilbage."
- Event 420 s EN: "A barracks goes up by the landing.|Troopers come out every 7 seconds.|Stilts first, sparks behind them."
- Event 420 s DA: "En kaserne bygges ved landingen.|Astronauter kommer hvert 7. sekund.|Stylter først, gnister bagved."
- Event 600 s EN: "Four troopers march for the hive.|They count the hive as a target.|Keep the sparks together."
- Event 600 s DA: "Fire astronauter går mod bistaden.|De tæller bistaden som mål.|Hold gnisterne samlet."

- Win: the landing, the refinery and the barracks are all destroyed.
- Win EN: "Their three buildings are gone.|We count zero Mandate buildings."
- Win DA: "Deres tre bygninger er væk.|Vi tæller nul Mandat-bygninger."
- Lose: the core falls, or the fifteen minutes end with a Mandate building standing.
- Lose EN: "The core falls.|Or time runs out with one standing."
- Lose DA: "Kernen falder.|Eller tiden er ude, mens en står."

- Surprise: at 300 s a borer digs in under the field and takes the sand the motes expected. No unit is seen; the Quorum has no watcher here.
- Shadow: the band's front enters at 600 s. In the field the shadow is over the north rows from 272 to 480 s and over the south edge from 712 s. Inside it the Quorum's units reload in three quarters of the time (UNITS.md); the Mandate sees two tiles less; solar gives nothing.
- Found at `3` (the landing): Radio EN: "Corvane owns the sand. Clause 4."
- Radio DA: "Corvane ejer sanden. Punkt 4."

---

## Q3. Skakten under randen / The shaft under the rim

- Day and hour: D3 12:00 (WORLD section 1).
- Place: The Rim, Boulder Field (Randen, Stenmarken).
- Length: 10 min (600 s).
- Kind: get-out
- Base: none. Nothing can be built here.
- New: the watcher (Øje) shows what hides; the sparks and the stilt shoot a way through the boulders.
- Band: S = -200. The band is already on the map at 0 s. The rim's north end is dark from 232 s, the rim's south end is dark until 168 s; shaft 3 is dark from 168 s, shaft 4 until 128 s; the way out is dark from 40 to 256 s; the troopers' place from 56 to 272 s.

- Task EN: "Get Øje and two more out, east.|Øje must live. You have 10 minutes."
- Task DA: "Før Øje og to andre ud mod øst.|Øje må ikke dø. Du har 10 minutter."

- Brief EN 1: "Øje has seen a shaft in the rim.|A trooper stood still. Others came.|No base here. Nothing can be built."
- Brief DA 1: "Øje har set en skakt i randen.|En astronaut stod stille. Flere kom.|Her er ingen base. Intet kan bygges."
- Brief EN 2: "The Remnant hear every move here.|Shafts join: in one, out another.|Walk slowly. Mines lie on the road."
- Brief DA 2: "De Efterladte hører hver bevægelse.|Skakterne hænger sammen.|Gå langsomt. Miner ligger på vejen."
- Brief EN 3: "Øje shows what hides within 5 tiles.|Hover crosses the rim; legs cannot.|Shoot the wall boulder open first."
- Brief DA 3: "Øjet viser det skjulte inden for 5.|Svæv over randen. Ben kan ikke.|Skyd først stenen i muren."

Map (Q3):
```
................................
................................
................................
................................
....................#...........
....................#...........
....................#...........
....................#...........
....................3...........
....................#...........
....................#.oo........
....................#...........
......ooooooooo.....#...........
......o.......o.....#...........
......o.......o..........oo.....
......o.......o.............5...
......o...2...o................1
......o.......o.................
......o.......o.................
......o.......o.....#...........
......ooooooooo.....#...........
....................#...........
....................#....o.o....
....................#...........
....................4...........
....................#...........
....................#...o.......
....................#...........
....................#...........
................................
................................
................................
```

- `1` the way out, east edge: Øje and the two must reach it.
- `2` start: inside the boulder ring. The east wall boulder (14,16) must be shot away first.
- `3` shaft mouth in the rim, north (Remnant shaft).
- `4` shaft mouth in the rim, south (Remnant shaft).
- `5` two Mandate troopers standing still by the exit.

- Start: `watcher` x1 at 2 (Øje); `spark` x2 at 2; `stilt` x1 at 2.
- Allowed units: none more than the start units.
- Allowed buildings: none.
- Enemy Mandate: `trooper` x2 at 5 from 0 s, standing still.
- Enemy Remnant: `shaft` x2 at 3 and 4; `rider` x2 out of 3 at 120 s; `whisper` x1 out of 4 at 300 s.

- 0 s: the troopers stand still at 5. Øje sees them.
- 120 s: two riders come up out of shaft 3.
- 180 s: the riders lay two mines in the rim gap (surprise).
- 240 s: the band lies over the north end of the rim.
- 300 s: a whisper comes up out of shaft 4 and goes for a machine below half health.
- 600 s: the ten minutes end.

- Event 120 s EN: "Two riders come up out of shaft 3.|They are fast, and they lay mines.|Øje shows a mine within 5 tiles."
- Event 120 s DA: "To ryttere kommer op af skakt 3.|De er hurtige og lægger miner.|Øjet viser miner inden for 5."
- Event 180 s EN: "Mines are laid in the rim gap.|A mine does 30 to a unit on legs.|Hover units pass over them."
- Event 180 s DA: "Miner lægges i randens åbning.|En mine giver 30 til en gående.|Svævende enheder går over dem."
- Event 300 s EN: "A whisper comes up out of shaft 4.|It takes machines below half health.|Keep the sparks above half."
- Event 300 s DA: "En hvisker kommer op af skakt 4.|Den tager maskiner, der er svækket.|Hold gnisterne over halvdelen."
- Event 240 s EN: "The shadow is over the rim's north.|The troopers see two tiles less.|Øje sees one tile less too."
- Event 240 s DA: "Skyggen er over randens nordende.|Astronauterne ser to felter mindre.|Øjet ser et felt mindre."

- Win: Øje and two more are out at the east edge.
- Win EN: "Øje and two more are out.|East, past the rim."
- Win DA: "Øje og to andre er ude.|Mod øst, forbi randen."
- Lose: Øje dies, or the ten minutes end.
- Lose EN: "Øje is lost.|Or the ten minutes run out."
- Lose DA: "Øje er tabt.|Eller de ti minutter løber ud."

- Surprise: at 180 s the riders mine the rim gap. The stilt cannot cross it; only the hovering units go out, so the plan changes to leaving the stilt behind.
- Shadow: the rim's north end is dark from 232 s; the troopers at 5 are in the band from 56 s and see two tiles less; Øje sees one tile less in the band. The Remnant are not changed.
- Found at `4` (the south shaft wall): Radio EN: "Shaft 9 is not on the invoice."
- Radio DA: "Skakt 9 står ikke på fakturaen."

---

## Q4. Mastenes nat / The night of the masts

- Day and hour: D5 22:40 (WORLD section 1, the night of the masts).
- Place: Masts Field, north side (Mastefeltet).
- Length: 25 min (1500 s). Dawn comes at 1500 s, about 03:10 on the sea.
- Kind: defend
- Base: masts only. There is no core in this mission.
- New: the signal. Masts and relays carry it; outside it the Quorum slows to two thirds.
- Band: S = 0 (the passes enter at 0, 720 and 1440 s). One mission second is about 10.83 sea seconds in this night, so 0 s is 22:40, 720 s is 00:50, 1440 s is 03:00.

- Task EN: "Keep masts 1 and 2 standing.|Until dawn, about 25 minutes."
- Task DA: "Hold mast 1 og 2 stående.|Til daggry, om ca. 25 minutter."

- Brief EN 1: "The sea goes dark for two passes.|In the dark the Quorum thinks best.|Our units shoot faster then."
- Brief DA 1: "Havet bliver mørkt to gange.|I mørket tænker Kvorum bedst.|Vores enheder skyder hurtigere."
- Brief EN 2: "The masts are our one army.|Break one, and a piece of it breaks.|Keep masts 1 and 2: the signal."
- Brief DA 2: "Masterne er hele vores hær.|Brækker man én, går en del af den.|Hold mast 1 og 2: signalet."
- Brief EN 3: "Bulwarks come down the ridge soon.|A driver throws from off the map.|We do not know when. Stand firm."
- Brief DA 3: "Bolværkene kommer ned ad ryggen.|Stenkasteren kaster udefra.|Vi ved ikke hvornår. Stå fast."

Map (Q4):
```
................................
................................
...............................7
...oo....oo....oo....oo....oo...
................................
................................
................................
...oo....oo....oo....oo....oo...
................................
.......rrr1......2.....3........
.......rrrr.....................
.....oorr...oo.....oo....oo.....
.......rr.......................
.......rr.......................
.......rr.......................
.......rr.....4.................
.......rr.......................
.......rr.......................
.......rr.......................
.......rr.......................
.......rr.......................
.......rr.......................
6rrrrrrrr.......................
rrrrrrrrr.......................
................................
................................
................................
................................
................................
................................
................................
................................
```

- `1` mast 1 (on rock; the found radio line is here).
- `2` mast 2. A mole comes up under it at 139 s (23:05).
- `3` mast 3. It falls to the Mandate's stone at 554 s (00:20).
- `4` the Quorum army's start, north of the masts.
- `6` the Mandate's ridge road: bulwarks and troopers come up from here.
- `7` north-east edge: the hoppers fly in from here.

- Start: `mast` x3 at 1, 2 and 3; `stilt` x3, `lance` x2, `spark` x2, `watcher` x1, `relay` x1, all at 4.
- Allowed units: none more than the start units.
- Allowed buildings: `mast` (only inside the signal).
- Enemy Mandate: `bulwark` x3 (two at 90 s, one at 600 s); `trooper` x8 (four on foot at 90 s, four in the hoppers); `hopper` x2 from 7 at 240 s; `driver` x1 on the Landing Ridge, off the map, throws one stone at 554 s (see notes).
- Enemy Remnant: `mole` x2 (one under 2 at 139 s, one under 1 at 900 s); `rider` x4 (two with each mole).

- 0 s: the first pass enters from the south edge. The masts are in sun until 352 s.
- 90 s: two bulwarks and four troopers come up the ridge road from 6.
- 139 s: the first mole comes up under mast 2 with two riders (23:05).
- 240 s: two hoppers fly in from 7, each with two troopers.
- 352 s: the first pass reaches the masts; the masts are dark to 568 s.
- 554 s: the stone falls on mast 3 (00:20); mast 3 is down six seconds later (00:21).
- 600 s: a third bulwark comes up the ridge road.
- 720 s: the second pass enters from the south edge (00:50).
- 900 s: the second mole comes up under mast 1 with two riders; 20 to mast 1.
- 1072 s: the second pass reaches the masts; they are dark to 1288 s.
- 1440 s: the third pass enters from the south edge (03:00). It reaches the masts only at 1792 s, after the night.
- 1500 s: dawn. Win if masts 1 and 2 stand.

- Event 139 s EN: "A mole comes up under mast 2.|It does 20 to the things beside it.|The way it dug closes behind it."
- Event 139 s DA: "En muldvarp kommer op under mast 2.|Den gør 20 skade ved siden af.|Gangen den gravede lukker sig."
- Event 352 s EN: "The first pass is over the masts.|Quorum guns reload faster now.|The Mandate sees two tiles less."
- Event 352 s DA: "Første passage er over masterne.|Kvorums våben skyder hurtigere.|Mandatet ser to felter mindre."
- Event 554 s EN: "A stone falls on mast 3.|Mast 3 is down six seconds later.|Its reach is lost with it."
- Event 554 s DA: "En sten falder på mast 3.|Mast 3 er nede seks sekunder efter.|Dens rækkevidde er væk med den."
- Event 720 s EN: "The second pass enters from south.|It reaches the masts in 352 seconds.|Watch the army round them."
- Event 720 s DA: "Anden passage kommer ind fra syd.|Den når masterne om 352 sekunder.|Hold øje med hæren ved dem."
- Event 900 s EN: "A second mole comes up under mast 1.|It does 20 to mast 1 and neighbours.|Watch the army round it."
- Event 900 s DA: "Ny muldvarp kommer op under mast 1.|Den giver 20 til mast 1 og naboerne.|Hold øje med hæren rundt om den."
- Event 1072 s EN: "The second pass is over the masts.|It leaves them at 1288 seconds.|Dawn comes at 1500 seconds."
- Event 1072 s DA: "Anden passage er over masterne.|Den går fra dem ved 1288 sekunder.|Daggry kommer ved 1500 sekunder."
- Event 1440 s EN: "The third pass enters from south.|It reaches the masts after dawn."
- Event 1440 s DA: "Tredje passage kommer ind fra syd.|Den når masterne først efter daggry."

- Win: masts 1 and 2 still stand at dawn (1500 s).
- Win EN: "Mast 1 and 2 stand at dawn.|The signal holds. We count it."
- Win DA: "Mast 1 og 2 står ved daggry.|Signalet holder. Vi tæller det."
- Lose: masts 1 and 2 are both destroyed before dawn.
- Lose EN: "Mast 1 and 2 are lost.|The signal is lost with them."
- Lose DA: "Mast 1 og 2 er tabt.|Signalet går tabt med dem."

- Surprise: at 554 s the Mandate's driver throws its stone and mast 3 falls. The plan to keep all three masts is gone; the army must hold the other two.
- Shadow: each tile is dark for 208 s. The masts' tile rows are dark 352-568 s and 1072-1288 s. The army's start (tile rows 30-31) is dark 256-472 s and 976-1192 s. The ridge road's south end (tile rows 44-45) is dark 144-360 s and 864-1080 s. The hoppers' entry 7 (tile rows 4-5) is dark 464-680 s. In the band the Quorum's units reload in three quarters of the time; the Mandate sees two tiles less; no solar. The Remnant are not changed.
- Found at `1` (mast 1): Radio EN: "On lease from Corvane. Billed."
- Radio DA: "Lejet af Corvane. Faktureres."

---

## Q5. Regningen / The invoice

- Day and hour: D7 14:00 (the Lagune lands; WORLD section 1).
- Place: Dark Sand edge, with the Glass Terrace in the east (Mørksandets kant, Glasterrassen).
- Length: 12 min (720 s).
- Kind: destroy-one
- Base: core and hive, with the Burning Glass already standing and charged.
- New: the Burning Glass. It fires 160 damage over 4 s on 3 x 3 tiles every 180 s, only while the glass and the target both lie in the sun.
- Band: S = -200. The glass is dark from 152 to 368 s; the freight's landing is dark until 144 s and again from 648 s; the south edge is dark from 520 s.

- Task EN: "Burn the freight Lagune in the sun.|Stop it before the south edge."
- Task DA: "Brænd fragten Lagune i solen.|Stop den før sydkanten."

- Brief EN 1: "Lagune lands on our edge.|A freight, with a ledger on board.|Our glass is charged. Use it."
- Brief DA 1: "Fragten Lagune lander ved kanten.|Fra Corvane, med en hovedbog.|Glasset er ladet. Brug det."
- Brief EN 2: "Glass and target both in sun.|Four seconds, on a square of 3 by 3.|Shoot the freight while it loads."
- Brief DA 2: "Glas og mål skal være i solen.|Fire sekunder, på 3 x 3 felter.|Skyd fragten, mens den laster."
- Brief EN 3: "Escort comes from the west soon.|Two bulwarks, a petrel. Do not wait.|The sun does not wait either."
- Brief DA 3: "Eskorten kommer fra vest snart.|To bolværker og en stormsvale.|Vent ikke. Solen venter heller ikke."

Map (Q5):
```
................................
................................
................................
............1...................
..sssssssssssssss2sssss.rrrrrrrr
..sssssssssssssssssssss.rrrrrrrr
..ssdddddddddddddddddss.rrrrrrrr
..ssdddddddddddddddddss.rrrrrrrr
..ssdddddddddddddddddss.rrrrrrrr
..ssdddddddddddddddddss.rrr3rrrr
..ssdddddddddddddddddss.rrrrrrrr
..ssdddddddddddddddddss.rrrrrrrr
..ssdddddddddddddddddss.rrrrrrrr
..ssdddddddddddddddddss.rrrrrrrr
6.ssdddddddddddddddddss.rrrrrrrr
..ssdddddddddddddddddss.........
..ssdddddddddddddddddss.........
..ssdddddddddddddddddss.........
..ssdddddddddddddddddss.........
..ssdddddddddddddddddss.........
..ssdddddddddddddddddss.........
..ssdddddddddddddddddss.........
..ssdddddddddddddddddss.........
..ssssssssss4ssssssssss.........
..sssssssssssssssssssss.........
................................
......oo........................
....................o...........
................................
................................
................................
............5...................
```

- `1` core, on the north edge of the field.
- `2` hive site, on the sand north of the field.
- `3` Glass Terrace: the Burning Glass, on rock, charged at 0 s.
- `4` Dark Sand edge, south: the freight Lagune lands here.
- `5` south edge: the freight leaves here.
- `6` west edge: the Mandate escort comes in here.

- Start: `core` x1 at 1; `hive` x1 at 2 with `mote` x4; `glass` x1 at 3, charged; `stilt` x2, `spark` x2, `watcher` x1, `lance` x1, all at 2.
- Allowed units: `mote`, `spark`, `stilt`, `watcher`, `relay`, `lance`
- Allowed buildings: `hive`, `petals`, `foundry`, `thorn`, `mast`, `lattice`
- Enemy Mandate: `hauler` x1 (the freight Lagune) from 4 at 380 s; `bulwark` x2 and `petrel` x1 from 6 at 400 s.
- Enemy Remnant: none.

- 0 s: the glass is charged; it is in sun until 152 s.
- 152 s: the shadow covers the Glass Terrace; the glass cannot fire until 368 s.
- 368 s: the Glass Terrace is in the sun again.
- 380 s: Lagune lands on 4 and loads the ledger for 90 s.
- 400 s: the escort comes out of 6 (surprise).
- 420 s: the escort is round the freight at 4.
- 470 s: Lagune leaves for 5.
- 520 s: the shadow reaches the south edge. A freight there cannot be burnt.
- 720 s: the twelve minutes end.

- Event 380 s EN: "Lagune is down on the sand edge.|It loads for 90 s, then goes south.|The ledger box is in it."
- Event 380 s DA: "Lagune er landet ved kanten.|Den laster i 90 sekunder, så sydpå.|Hovedbogen er i kassen."
- Event 400 s EN: "Two bulwarks and a petrel come in.|From the west. Reach it in 20 s.|The glass does not wait for them."
- Event 400 s DA: "Eskorten kommer fra vest nu.|De når fragten om ca. 20 sekunder.|Glasset venter ikke på dem."
- Event 470 s EN: "Lagune moves south with the ledger.|A moving freight is hard to burn.|Stop it now if you can."
- Event 470 s DA: "Lagune kører sydpå med hovedbogen.|Et bevægeligt mål er svært at ramme.|Stop den, mens du kan."
- Event 520 s EN: "The shadow is on the south edge now.|The glass cannot fire into shadow.|The freight must burn before."
- Event 520 s DA: "Skyggen er nu ved sydkanten.|Glasset skyder ikke ind i skyggen.|Fragten må brændes før."

- Win: Lagune is destroyed before it reaches the south edge.
- Win EN: "Lagune is burnt. The ledger is lost.|We count one freight less."
- Win DA: "Lagune er brændt. Hovedbogen tabt.|Vi tæller én fragt mindre."
- Lose: Lagune reaches the south edge with the ledger.
- Lose EN: "Lagune is gone with the ledger.|We will be billed for it, again."
- Lose DA: "Lagune er væk med hovedbogen.|Vi bliver faktureret for det igen."

- Surprise: at 400 s the escort of two bulwarks and a petrel comes from the west. The glass must fire at the stopped freight before 470 s; a moving freight is hard to hit.
- Shadow: the glass is dark 152-368 s and sun to sun with the freight only from 368 s. The freight's landing (tile rows 46-47) is sunny from 144 s to 648 s; the south edge (tile rows 62-63) is dark from 520 s. So the glass has its window from 368 s to 520 s, while the freight is still on sunny ground.
- Found at `3` (Glass Terrace hut): Radio EN: "Manifest: one ledger. Do not open."
- Radio DA: "Manifest: én hovedbog. Åbnes ikke."

---

## Q6. Afstemningen / The vote

- Day and hour: D9 16:00, the hour of the vote. The mission clock runs up to it: the count closes when the clock is out, whatever its length in seconds.
- Place: Core A, Dark Sand, north edge (Kerne A, Mørksandets nordkant).
- Length: 1200 s (20 min) on the clock; the vote falls at its end.
- Kind: hold
- Base: core, hive, foundry, two masts.
- New: none. Everything in it was taught by Q5.
- Band: S = -200, the same as M6 (WORLD section 1).

- Task EN: "Hold Core A and its signal.|Until the count closes at 16:00."
- Task DA: "Hold Kerne A og signalet.|Til tællingen lukkes kl. 16:00."

- Brief EN 1: "We count 450 for, 450 against.|The count closes at 16:00.|You are the vote not yet counted."
- Brief DA 1: "Vi tæller 450 for, 450 imod.|Tællingen lukkes kl. 16:00.|Du er stemmen, der endnu mangler."
- Brief EN 2: "The Mandate comes up the ridge.|The Remnant come up from the rim.|Both want the count to stop."
- Brief DA 2: "Mandatet kommer op ad ryggen.|De Efterladte kommer op fra randen.|Begge vil standse tællingen."
- Brief EN 3: "Masts 5 and 6 stand in the south.|Their signal is ours to keep.|Motes stay near the core."
- Brief DA 3: "Master 5 og 6 står i syd.|Deres signal er vores at holde.|Fnuggene holder sig ved kernen."

Map (Q6):
```
................................
................................
....................oo..........
..............1....3............
..sssssssssssssssssssssssssss...
..sssssssssssssssssssssssssss...
..sssssss2sssssssssssssssssss...
..sssssssssssssssssssssssssss...
..ssssdddddddddddddddddddssss...
..ssssdddddddddddddddddddssss...
..ssssdddddddddddddddddddssss...
..ssssdddddddddddddddddddssss...
..ssssdddddddd4ddddddddddssss...
..ssssdddddddddddddddddddssss...
..ssssdddddddddddddddddddssss...
..ssssdddddddddddddddddddssss...
..ssssdddddddddddddddddddssss...
..ssssdddddddddddddddddddssss...
..ssssdddddddddddddddddddssss...
..ssssddd5ddddddddddd6dddssss...
..ssssdddddddddddddddddddssss...
..ssssdddddddddddddddddddssss...
..ssssdddddddddddddddddddssss...
..ssssddddddddddddddddddds8ss...
..ssssdddddddddddddddddd########
rrrrrrrrrsssssssssssssss########
rrrrrrrrrsssssssssssssss########
rrrrrrrrrsssssssssssssss########
rrrrrrrrr...............########
r7rrrrrrr...............########
rrrrrrrrr...oo..........########
rrrrrrrrr...............########
```

- `1` Core A, north edge of the dark sand. The gallery holds the switch.
- `2` hive site, west of the core.
- `3` foundry, north-east of the core (standing at 0 s).
- `4` the Quorum army's start, in the middle of the field.
- `5` mast 5, in the south-west of the field. Its signal goes at 300 s.
- `6` mast 6, in the south-east of the field. Its signal goes at 300 s.
- `7` Mandate entry: the ridge road, south-west.
- `8` Remnant shaft mouth, rim, south-east.

- Start: `core` x1 at 1; `hive` x1 at 2 with `mote` x4; `foundry` x1 at 3; `mast` x2 at 5 and 6; `stilt` x4, `lance` x2, `spark` x2, `watcher` x1, `relay` x1, all at 4.
- Allowed units: `mote`, `spark`, `stilt`, `watcher`, `relay`, `lance`
- Allowed buildings: `hive`, `petals`, `foundry`, `thorn`, `mast`, `lattice` (no glass)
- Enemy Mandate: `bulwark` x4; `trooper` x10 (six on foot from 7 at 120 s, four in the hoppers); `hopper` x2 from 7 at 240 s; `petrel` x2 from 7 at 600 s.
- Enemy Remnant: `mole` x2 from 8 at 360 s with `rider` x4 (two each); `whisper` x3 out of 8 at 480 s; `ox` x2 out of 8 at 720 s.

- 0 s: the Quorum army stands at 4. The south of the map is already in the band: masts 5 and 6, the ridge road's south end and the rim shaft are dark.
- 120 s: four bulwarks and six troopers come up the ridge from 7.
- 240 s: two hoppers fly in from 7 with four troopers.
- 248 s: Core A is in the band (dark to 464 s).
- 300 s: masts 5 and 6 lose their signal (surprise).
- 360 s: two moles come up at shaft 8, each with two riders.
- 480 s: three whispers come up out of shaft 8.
- 520 s: the band's front enters from the south edge again.
- 600 s: two petrels come out of 7.
- 720 s: two oxen come out of shaft 8.
- 968 s: Core A is in the band again (dark to 1184 s).
- 1200 s: the clock is out; the count closes. Win if Core A stands.

- Event 120 s EN: "The Mandate comes up the ridge at 7.|Four bulwarks and six troopers.|They count the core."
- Event 120 s DA: "Mandatet kommer op ad ryggen ved 7.|Fire bolværker og seks astronauter.|De tæller kernen."
- Event 248 s EN: "The shadow lies over Core A now.|Quorum shoots faster in it.|The Mandate sees two tiles less."
- Event 248 s DA: "Skyggen ligger nu over Kerne A.|Kvorum skyder hurtigere i den.|Mandatet ser to felter mindre."
- Event 300 s EN: "Masts 5 and 6 lost their signal.|We did not order it. One of us did.|Units outside the core's reach slow."
- Event 300 s DA: "Masterne 5 og 6 har mistet signalet.|Ingen bad om det. En af os gjorde.|Enheder uden for kernen sløves."
- Event 360 s EN: "Two moles come up at shaft 8.|Each brings two riders with it.|Watch the 20 damage of the mole."
- Event 360 s DA: "To muldvarpe kommer op ved skakt 8.|Hver har to ryttere med sig.|Pas på muldvarpenes 20 skade."
- Event 520 s EN: "The shadow is back from the south.|Core A is in it from 968 seconds.|Quorum shoots faster in it."
- Event 520 s DA: "Skyggen kommer op fra syd igen.|Kerne A er i den fra 968 sekunder.|Kvorum skyder hurtigere i den."

- Win: Core A stands at the close of the count.
- Win EN: "Core A stands at the close."
- Win DA: "Kerne A står, da tællingen lukkes."
- Ask EN: "We count 450 for, 450 against.|You are the one vote not counted.|Which way do we count? Yes or no."
- Ask DA: "Vi tæller 450 for, 450 imod.|Du er den ene stemme, der mangler.|Hvordan tæller vi? Ja eller nej?"
- Lose: Core A is destroyed before the count closes.
- Lose EN: "Core A is down.|The count closes without us.|Tally has no more to say."
- Lose DA: "Kerne A er nede.|Tællingen lukkes uden os.|Optælleren har intet mere at sige."

- Surprise: at 300 s masts 5 and 6 lose their signal (a Quorum order that nobody gave). Units outside the core's reach slow to two thirds and motes outside stop; the plan moves the army inside the core's reach.
- Shadow: Core A is dark 248-464 s and 968-1184 s; the front enters from the south edge at 520 s. The Quorum's units reload in three quarters of the time in the band; the Mandate sees two tiles less; no solar. The Remnant are not changed.
- Found at `1` (Core A gallery): Radio EN: "Vale: whichever way, we bill."
- Radio DA: "Vale: Uanset udfald, faktureres."

---

## Notes for the coordinator (not for the player)

- Corvane has no side in the roster. The freight Lagune in Q5 is written as a `hauler` of the Mandate, carrying the ledger; the found lines carry Corvane's voice.
- Q4's driver is the Mandate's Mass Driver (building `driver`), on the Landing Ridge (WORLD D5 08:00), off the map. The roster gives it a throw every 60 s for 100 sand; Q4 scripts one throw (554 s) for this night. That is a mission rule, not the roster's rhythm: the coordinator must decide.
- The mission clocks: Q1 720 s, Q2 900 s, Q3 600 s, Q4 1500 s, Q5 720 s, Q6 1200 s. Only Q4 has a sea-time scale (10.83 sea seconds per mission second); the start hours of Q1-Q3 and Q5-Q6 are WORLD's, not mission-second scales.
- Q4: the first pass reaches the masts at 352 s and the second at 1072 s. The third pass enters at 1440 s but reaches the masts at 1792 s, after the night (WORLD open point 1).
- Q5: the glass recharges every 180 s (roster); it is charged at 0 s and is not fired before 368 s, because it is dark from 152 to 368 s.
- Q6 is at D9 16:00; M6 may keep its own length, since the vote falls when the clock is out.
- Shadow factor: UNITS.md gives Quorum reload x 3/4; GAME.md says Quorum shoots 25 % faster. This file now says "three quarters of the time" and follows UNITS.md. GAME.md must agree or the coordinator decides.
- Each mission teaches one thing; by Q5 every Quorum unit and building in the roster has been shown (mote Q1, spark and stilt Q2, watcher Q3, mast and relay Q4, lance and lattice Q5, glass Q5, core, hive and petals Q1, foundry and thorn Q2).
