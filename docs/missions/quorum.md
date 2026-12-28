# The Quorum campaign (Kvorum)

Speaker: **Tally (Optælleren)**. Six missions, 10 to 25 minutes each. They follow the nine days of `docs/WORLD.md` section 1 (rows Q1-Q6). The player is the vote that is missing: the last screen of Q6 asks.

Conventions used below:
- Map: 32 x 32 letters, each letter 2 x 2 tiles (64 x 64 tiles). Letters: `.` dust, `s` sand, `d` dark sand, `r` rock, `o` boulder, `#` crater rim. Digits 1-9 are places, explained under each map. North is the top row.
- Ids are roster ids (`rules/roster.toml`). "Start" lists the Quorum's units and buildings at 0 s. "Enemy" lists what comes and when.
- Mission clock: seconds of play. The shadow moves one tile every 8 s (GAME, `tile_ticks` 80), so a full pass over the 64-tile map takes 12 minutes; the mission timings below already use that.
- Each text screen has at most 3 lines of 36 signs; a line break is written as `|` in the source.

| No. | Name (da / en) | Day, hour | Place | Ends by | Kind | Base at start | New thing |
|---|---|---|---|---|---|---|---|
| Q1 | Kernen lander / The core lands | D1 05:00 | Dark Sand, south edge | collect 200 helium | collect | core | the field, the hive, the mote |
| Q2 | Mørksandet / The dark sand | D2 06:00 | Dark Sand, west edge | Mandate buildings gone | destroy-all | core and hive | the fight: spark, stilt, foundry, thorn |
| Q3 | Skakten under randen / The shaft under the rim | D3 12:00 | Rim, Boulder Field | Øje and two out | get-out | none | the watcher, shooting boulders |
| Q4 | Mastenes nat / The night of the masts | D5 22:40 | Masts Field | masts 1 and 2 through two passes | defend | masts only | the signal: mast, relay |
| Q5 | Regningen / The invoice | D7 06:00 | Dark Sand edge, Glass Terrace | freight Lagune burnt | destroy-one | core and hive, glass ready | the Burning Glass |
| Q6 | Afstemningen / The vote | D9 16:00 | Core A, Dark Sand | Core A holds to the close | hold | core, hive, foundry, masts | none: all is known by Q5 |

---

## Q1. Kernen lander / The core lands

- Day and hour: D1 05:00 (world; the mission ends at D2 06:00 in the world's own count).
- Place: Dark Sand, south edge (Mørksandet, sydkanten).
- Length: 12 min.
- Kind: collect
- Base: core
- New: the field and the hive: motes carry dark sand, the hive keeps them working.

- Task EN: "Raise a hive on the dark sand.|Bank 200 helium in 12 minutes."
- Task DA: "Rejs en bistade på mørk sand.|Hav 200 helium i banken om 12 min."

- Brief EN 1: "Core B is down on the south edge.|We count it, and it counts us.|All of it starts from one core."
- Brief DA 1: "Kerne B står på sydkanten.|Vi tæller den, og den tæller os.|Alt her starter fra én kerne."
- Brief EN 2: "Dark sand: 1 helium per 4 sand.|Helium thinks. Sand only pays.|The hive keeps the motes at work."
- Brief DA 2: "Mørk sand: 1 helium pr. 4 sand.|Helium tænker. Sand betaler kun.|Bistaden holder fnuggene i arbejde."
- Brief EN 3: "Put the hive on dust by the field.|Give the hive a field, not motes.|A mote outside signal stops."
- Brief DA 3: "Sæt bistaden på støv ved marken.|Giv bistaden en mark, ikke fnuggene.|Et fnug uden signal står stille."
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
- `3` Perihelion office, Dark Sand (the found radio line is here).
- `4` south edge: where the Mandate hauler comes up.

- Start: `core` x1 at 1; 400 sand, 0 helium.
- Allowed units: `mote`
- Allowed buildings: `hive`, `petals`
- Enemy Mandate: `hauler` x1 from 4 at 240 s.
- Enemy Remnant: none.

- 0 s: the Mandate ship is in orbit and counts. Nothing is on the ground.
- 240 s: the hauler drives up from 4 to the field's edge on wheels.
- 300 s: the hauler has taken the two south rows of the field (surprise).
- 420 s: the shadow band enters from the south edge.
- 510 s: the band lies over the field.
- 720 s: the twelve minutes end.

- Event 240 s EN: "A Mandate hauler comes up south.|It takes sand at the field's edge.|Nothing here can stop it yet."
- Event 240 s DA: "En høster fra Mandatet kommer op.|Den tager sand ved marken.|Intet her kan stoppe den endnu."
- Event 300 s EN: "The south rows are dust now.|The hauler has taken them.|Work the north half."
- Event 300 s DA: "De sydligste rækker er støv nu.|Høsteren har taget dem.|Arbejd på den nordlige halvdel."
- Event 510 s EN: "The shadow lies over the field now.|Petals give nothing in it.|Motes see one tile less."
- Event 510 s DA: "Skyggen ligger nu over marken.|Solblade giver intet i den.|Fnuggene ser et felt mindre."

- Win: 200 helium in the bank before the twelve minutes end.
- Win EN: "Two hundred helium in the bank.|We count it."
- Win DA: "200 helium i banken.|Vi tæller det."
- Lose: the clock ends with less than 200 helium in the bank.
- Lose EN: "The count is short.|We count again."
- Lose DA: "Tællingen er for lav.|Vi tæller igen."

- Surprise: at 300 s the hauler strips the south two rows of the field; the motes must move north.
- Shadow: from about 510 s the band lies over the dark field. Petals give 0 power; the motes see 2 tiles.
- Found at `3` (Perihelion office): Radio EN: "Shadow hire per pass: the Quorum."
- Radio DA: "Skygge-leje pr. passage, til Kvorum."

---

## Q2. Mørksandet / The dark sand

- Day and hour: D2 06:00.
- Place: Dark Sand, west edge, with the Mandate landing on the rock (Mørksandet, vestkanten).
- Length: 15 min.
- Kind: destroy-all
- Base: core and hive
- New: the fight: spark, stilt, foundry, thorn. Fast beats long, long beats heavy, heavy beats fast.

- Task EN: "Destroy every Mandate building.|Hold the core. Done in 15 minutes."
- Task DA: "Ødelæg alle Mandatets bygninger.|Hold kernen. Færdig på 15 minutter."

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
- 600 s: the barracks has made four troopers; they march for the hive. The band enters from the south.
- 790 s: the band has reached the field.
- 900 s: the fifteen minutes end.

- Event 180 s EN: "The Mandate's refinery goes up.|It unloads 8 sand a second.|Count the haulers beside it."
- Event 180 s DA: "Mandatets raffinaderi rejses nu.|Det tager 8 sand i sekundet.|Tæl høsterne ved det."
- Event 300 s EN: "Sand goes missing under the field.|Nothing is seen. No cause counted.|The motes come back light."
- Event 300 s DA: "Sand forsvinder under marken.|Intet ses. Ingen årsag tælles.|Fnuggene kommer halvtomme tilbage."
- Event 420 s EN: "A barracks goes up by the landing.|Troopers come out every 7 seconds.|Stilts first, sparks behind them."
- Event 420 s DA: "En kaserne rejses ved landingen.|Astronauter kommer hvert 7. sekund.|Stylter først, gnister bagved."
- Event 600 s EN: "Four troopers march for the hive.|They count the hive as a target.|Keep the sparks together."
- Event 600 s DA: "Fire astronauter går mod bistaden.|De tæller bistaden som mål.|Hold gnisterne samlet."

- Win: the landing, the refinery and the barracks are all destroyed.
- Win EN: "Their three buildings are gone.|We count zero Mandate buildings."
- Win DA: "Deres tre bygninger er væk.|Vi tæller nul Mandat-bygninger."
- Lose: the core falls, or the fifteen minutes end with a Mandate building standing.
- Lose EN: "The core falls.|Or time runs out with one standing."
- Lose DA: "Kernen falder.|Eller tiden løber ud med en stående."

- Surprise: at 300 s a borer digs in under the field and takes the sand the motes expected. No unit is seen; the Quorum has no watcher here.
- Shadow: the band enters at 600 s and reaches the field by about 790 s. The Quorum shoots 25 % faster in it; the Mandate sees 2 tiles less; solar gives nothing.
- Found at `3` (the landing): Radio EN: "Perihelion owns the sand. Clause 4."
- Radio DA: "Perihelion ejer sanden. Punkt 4."

---

## Q3. Skakten under randen / The shaft under the rim

- Day and hour: D3 12:00.
- Place: The Rim, Boulder Field (Randen, Stenmarken).
- Length: 10 min.
- Kind: get-out
- Base: none. There is no building in this mission and none can be placed.
- New: the watcher (Øje) shows what hides; a way is shot through boulders.

- Task EN: "Get Øje and two more out, east.|Øje must live. You have 10 minutes."
- Task DA: "Før Øje og to til ud mod øst.|Øje må ikke dø. Du har 10 minutter."

- Brief EN 1: "Øje has seen a shaft in the rim.|A trooper stood still. Others came.|No base here. No building either."
- Brief DA 1: "Øje har set en skakt i randen.|En astronaut stod stille. Flere kom.|Her er ingen base og ingen bygning."
- Brief EN 2: "The Remnant hear every move here.|Shafts join: in one, out another.|Walk slowly. Mines lie on the road."
- Brief DA 2: "De Efterladte hører hver bevægelse.|Skakterne hænger sammen.|Gå langsomt. Miner ligger på vejen."
- Brief EN 3: "Øje shows what hides within 5 tiles.|Hover crosses the rim; legs cannot.|Shoot the wall boulder open first."
- Brief DA 3: "Øjet viser skjulte inden for 5.|Svæv over randen. Ben kan ikke.|Skyd først stenen i muren."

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
- 300 s: a whisper comes up out of shaft 4 and goes for a machine below half health.
- 490 s: the band reaches the rim.
- 600 s: the ten minutes end.

- Event 120 s EN: "Two riders come up out of shaft 3.|They are fast, and they lay mines.|Øje shows a mine within 5 tiles."
- Event 120 s DA: "To ryttere kommer op af skakt 3.|De er hurtige og lægger miner.|Øjet viser miner inden for 5."
- Event 180 s EN: "Mines are laid in the rim gap.|A mine does 30 to a unit on legs.|Hover units pass over them."
- Event 180 s DA: "Miner lægges i revens åbning.|Mine: 30 mod en gående enhed.|Svævende enheder går over."
- Event 300 s EN: "A whisper comes up out of shaft 4.|It takes machines below half health.|Keep the sparks above half."
- Event 300 s DA: "En hvisker kommer op af skakt 4.|Den tager maskiner under halvt liv.|Hold gnisterne over halvdelen."
- Event 490 s EN: "The shadow reaches the rim.|The troopers see two tiles less.|Øje sees one tile less too."
- Event 490 s DA: "Skyggen når randen.|Astronauterne ser to felter mindre.|Øjet ser et felt mindre."

- Win: Øje and two more are out at the east edge.
- Win EN: "Øje and two more are out.|East, past the rim."
- Win DA: "Øje og to andre er ude.|Mod øst, forbi randen."
- Lose: Øje dies, or the ten minutes end.
- Lose EN: "Øje is lost.|Or the ten minutes run out."
- Lose DA: "Øje er tabt.|Eller de ti minutter løber ud."

- Surprise: at 180 s the riders mine the rim gap. The stilt cannot cross it; only the hovering units go out, so the plan changes to leaving the stilt behind.
- Shadow: from about 490 s the band lies over the rim. The troopers see 2 tiles less, Øje sees 1 tile less. The Remnant are not changed.
- Found at `4` (the south shaft wall): Radio EN: "Shaft 9 is not on the invoice."
- Radio DA: "Skakt 9 står ikke på fakturaen."

---

## Q4. Mastenes nat / The night of the masts

- Day and hour: D5 22:40.
- Place: Masts Field, north side (Mastefeltet).
- Length: 19 min (the mission ends when the second pass is over, at about 18 min).
- Kind: defend
- Base: masts only. There is no core in this mission.
- New: the signal. Masts and relays carry it; outside it the Quorum slows to two thirds.

- Task EN: "Keep masts 1 and 2 standing.|Until the shadow has passed twice."
- Task DA: "Hold mast 1 og 2 stående.|Til skyggen er passeret to gange."

- Brief EN 1: "The sea goes dark for two passes.|In the dark the Quorum thinks best.|Lances shoot a quarter faster then."
- Brief DA 1: "Havet bliver mørkt to gange.|I mørket tænker Kvorum bedst.|Lanserne skyder hurtigere i mørket."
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
- `2` mast 2. A mole comes up under it at 150 s.
- `3` mast 3. It falls to the Mandate's stone at 330 s.
- `4` the Quorum army's start, north of the masts.
- `6` the Mandate's ridge road: bulwarks and troopers come up from here.
- `7` north-east edge: the hoppers fly in from here.

- Start: `mast` x3 at 1, 2 and 3; `stilt` x3, `lance` x2, `spark` x2, `watcher` x1, `relay` x1, all at 4.
- Allowed units: none more than the start units.
- Allowed buildings: `mast` (only inside the signal).
- Enemy Mandate: `bulwark` x3 (two at 90 s, one at 600 s); `trooper` x8 (four on foot at 90 s, four in the hoppers); `hopper` x2 from 7 at 240 s; `driver` x1, off the map to the north-west, throws at 330 s.
- Enemy Remnant: `mole` x2 (one under 2 at 150 s, one under 1 at 900 s); `rider` x4 (two with each mole).

- 0 s: the band's north edge is at letter row 10, so the masts go dark at about 8 s.
- 90 s: two bulwarks and four troopers come up the ridge road from 6.
- 150 s: the first mole comes up under mast 2 with two riders. It does 20 to the mast and to all beside it.
- 240 s: two hoppers fly in from 7, each with two troopers.
- 330 s: the driver throws 90 at mast 3 (surprise). Mast 3 falls at 331 s.
- 368 s: the first pass is over; the band comes back from the south at once.
- 600 s: a third bulwark comes up the ridge road.
- 900 s: the second mole comes up under mast 1 with two riders; 20 to mast 1.
- 1088 s: the second pass is over. Win if masts 1 and 2 stand.

- Event 150 s EN: "A mole comes up under mast 2.|It does 20 to all beside it.|The way it dug closes behind it."
- Event 150 s DA: "En muldvarp kommer op under mast 2.|Den giver 20 til alle ved siden af.|Gangen den gravede lukker sig."
- Event 330 s EN: "A stone falls on mast 3.|Mast 3 is down a second later.|Signal gone; units slow."
- Event 330 s DA: "En sten falder på mast 3.|Mast 3 er nede et sekund efter.|Signalet er væk. Enhederne sløves."
- Event 368 s EN: "The first pass is over.|The second comes up from the south.|It takes 12 minutes to pass."
- Event 368 s DA: "Første passage er forbi.|Den anden kommer op fra syd.|Den varer 12 minutter."
- Event 900 s EN: "A second mole comes up under mast 1.|It does 20 to mast 1 and neighbours.|Watch the army round it."
- Event 900 s DA: "Ny muldvarp kommer op under mast 1.|Den giver 20 til mast 1 og naboerne.|Hold øje med hæren rundt om den."

- Win: masts 1 and 2 still stand when the second pass is over.
- Win EN: "Mast 1 and 2 stand at dawn.|The signal holds. We count it."
- Win DA: "Mast 1 og 2 står ved daggry.|Signalet holder. Vi tæller det."
- Lose: masts 1 and 2 are both destroyed before the second pass ends.
- Lose EN: "Mast 1 and 2 are lost.|The signal is lost with them."
- Lose DA: "Mast 1 og 2 er tabt.|Signalet er tabt med dem."

- Surprise: at 330 s the Mandate's driver throws its stone and mast 3 falls. The plan to keep all three masts is gone; the army must hold the other two.
- Shadow: the band leaves the north edge at 368 s and comes back from the south; it leaves at 1088 s. In the band the Quorum shoots 25 % faster and the Mandate sees 2 tiles less. The Remnant are not changed. No solar.
- Found at `1` (mast 1): Radio EN: "On lease from Perihelion. Billed."
- Radio DA: "Lejet af Perihelion. Faktureres."

---

## Q5. Regningen / The invoice

- Day and hour: D7 06:00.
- Place: Dark Sand edge, with the Glass Terrace in the east (Mørksandets kant, Glasterrassen).
- Length: 12 min.
- Kind: destroy-one
- Base: core and hive, with the Burning Glass already standing and charged.
- New: the Burning Glass. Glass and target must both lie in the sun; it fires 160 damage over 4 s on 3 x 3 tiles.

- Task EN: "Burn the freight Lagune in the sun.|Stop it before the south edge."
- Task DA: "Brænd fragten Lagune i solen.|Stop den før sydkanten."

- Brief EN 1: "Lagune lands on our edge.|A freight, with a ledger on board.|Our glass is charged. Use it."
- Brief DA 1: "Fragten Lagune lander på vores kant.|Fra Perihelion, med en hovedbog.|Vores glas er ladet op. Brug det."
- Brief EN 2: "Glass and target both in sun.|Four seconds, on a square of 3 by 3.|Shoot the freight while it loads."
- Brief DA 2: "Glas og mål skal ligge i solen.|Fire sekunder, på 3 x 3 felter.|Skyd fragten, mens den laster."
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
- Enemy Mandate: `hauler` x1 (the freight Lagune) from 4 at 240 s; `bulwark` x2 and `petrel` x1 from 6 at 270 s.
- Enemy Remnant: none.

- 0 s: the glass is charged; the sun is on the whole sea.
- 240 s: Lagune lands on 4 and loads the ledger for 90 s.
- 270 s: the escort comes out of 6 (surprise).
- 290 s: the escort is round the freight at 4.
- 330 s: Lagune leaves for 5.
- 350 s: if Lagune still lives, it is out of reach; it reaches 5 soon after.
- 720 s: the twelve minutes end.

- Event 240 s EN: "Lagune is down on the sand edge.|It loads 90 s, then goes south.|The ledger box is in it."
- Event 240 s DA: "Lagune er landet ved kanten.|Den laster 90 sekunder, så syd.|Hovedbogen er i kassen."
- Event 270 s EN: "Two bulwarks and a petrel come in.|From the west. Reach it in 20 s.|The glass does not wait for them."
- Event 270 s DA: "Eskorten kommer fra vest nu.|De når fragten om ca. 20 sekunder.|Glasset venter ikke på dem."
- Event 330 s EN: "Lagune moves south with the ledger.|A moving freight is hard to burn.|Stop it now if you can."
- Event 330 s DA: "Lagune kører syd med hovedbogen.|Et bevægeligt mål er svært.|Stop den, mens du kan."

- Win: Lagune is destroyed before it reaches the south edge.
- Win EN: "Lagune is burnt. The ledger is lost.|We count one freight less."
- Win DA: "Lagune er brændt. Hovedbogen tabt.|Vi tæller én fragt mindre."
- Lose: Lagune reaches the south edge with the ledger.
- Lose EN: "Lagune is gone with the ledger.|We will be billed for it, again."
- Lose DA: "Lagune er væk med hovedbogen.|Vi bliver faktureret for det igen."

- Surprise: at 270 s the escort of two bulwarks and a petrel comes from the west. The glass must fire at the stopped freight before 330 s; a moving freight is out of its reach.
- Shadow: none. The band stays off the sea this day, the sun is on the whole map, and the glass works all mission.
- Found at `3` (Glass Terrace hut): Radio EN: "Manifest: one ledger. Do not open."
- Radio DA: "Manifest: én hovedbog. Åbnes ikke."

---

## Q6. Afstemningen / The vote

- Day and hour: D9 16:00.
- Place: Core A, Dark Sand, north edge (Kerne A, Mørksandets nordkant).
- Length: 20 min.
- Kind: hold
- Base: core, hive, foundry, two masts.
- New: none. Everything in it was taught by Q5.

- Task EN: "Hold Core A and its signal.|Until the count closes, 20 minutes."
- Task DA: "Hold Kerne A og signalet.|Til tællingen lukkes, 20 minutter."

- Brief EN 1: "We count 450 for, 450 against.|The count closes at 16:00.|You are the vote not yet counted."
- Brief DA 1: "Vi tæller 450 for, 450 imod.|Tællingen lukkes kl. 16:00.|Du er stemmen, der endnu mangler."
- Brief EN 2: "The Mandate comes up the ridge.|The Remnant come up from the rim.|Both want the count to stop."
- Brief DA 2: "Mandatet kommer op ad ryggen.|De Efterladte kommer op fra randen.|Begge vil standse tællingen."
- Brief EN 3: "Masts 5 and 6 stand in the south.|Their signal is ours to keep.|Motes stay inside the core's reach."
- Brief DA 3: "Master 5 og 6 står i syd.|Deres signal er vores at holde.|Fnuggene bliver inden for kernen."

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

- 0 s: the Quorum army stands at 4. The sea is lit.
- 120 s: four bulwarks and six troopers come up the ridge from 7.
- 240 s: two hoppers fly in from 7 with four troopers.
- 300 s: masts 5 and 6 lose their signal (surprise).
- 360 s: two moles come up at shaft 8, each with two riders.
- 480 s: three whispers come up out of shaft 8.
- 540 s: the band enters from the south; it reaches the field by about 660 s and stays to the end.
- 600 s: two petrels come out of 7.
- 720 s: two oxen come out of shaft 8.
- 1200 s: the count closes. Win if Core A stands.

- Event 120 s EN: "The Mandate comes up the ridge at 7.|Four bulwarks and six troopers.|They count the core."
- Event 120 s DA: "Mandatet kommer op ad ryggen ved 7.|Fire bolværker og seks astronauter.|De tæller kernen."
- Event 300 s EN: "Masts 5 and 6 lost their signal.|We did not order it. One of us did.|Units outside the core's reach slow."
- Event 300 s DA: "Masterne 5 og 6 har mistet signalet.|Ikke bestilt. En af os gjorde det.|Enheder uden for kernen sløves."
- Event 360 s EN: "Two moles come up at shaft 8.|Each brings two riders with it.|Watch the 20 damage of the mole."
- Event 360 s DA: "To muldvarpe kommer op ved skakt 8.|Hver har to rytter med sig.|Pas på muldvarpenes 20 skade."
- Event 540 s EN: "The shadow comes up from the south.|Quorum shoots a quarter faster.|The Mandate sees two tiles less."
- Event 540 s DA: "Skyggen kommer op fra syd.|Kvorum skyder hurtigere nu.|Mandatet ser to felter mindre."

- Win: Core A stands at the close of the count.
- Win EN: "Core A stands at the close."
- Win DA: "Kerne A står ved lukningen."
- Ask EN: "We count 450 for, 450 against.|You are the one vote not counted.|Which way do we count? Yes or no."
- Ask DA: "Vi tæller 450 for, 450 imod.|Du er den ene stemme, der mangler.|Hvordan tæller vi? Ja eller nej?"
- Lose: Core A is destroyed before the count closes.
- Lose EN: "Core A is down.|The count closes without us.|Tally has no more to say."
- Lose DA: "Kerne A er nede.|Tællingen lukkes uden os.|Optælleren har intet mere at sige."

- Surprise: at 300 s masts 5 and 6 lose their signal (a Quorum order that nobody gave). Units outside the core's reach slow to two thirds and motes outside stop; the plan moves the army inside the core's reach.
- Shadow: from 540 s the band lies over the field to the end. The Quorum shoots 25 % faster; the Mandate sees 2 tiles less; no solar. The Remnant are not changed.
- Found at `1` (Core A gallery): Radio EN: "Vale: whichever way, we bill."
- Radio DA: "Vale: Uanset udfald, faktureres."

---

## Notes for the coordinator (not for the player)

- Perihelion has no side in the roster. The freight Lagune in Q5 is written as a `hauler` of the Mandate, carrying the ledger; the found lines carry Perihelion's voice.
- Q4's driver is the Mandate's Mass Driver (building `driver`), placed off the map; only its throw is on the map.
- The mission clocks are compressed against the world table: the band crosses the map in 12 minutes of game time, so Q4's two passes take about 18 minutes.
- Q3 has no building at all; Q4 has masts only; Q5 starts with the glass ready, because the world table has it standing from D4.
- Each mission teaches one thing; by Q5 every Quorum unit and building in the roster has been shown (mote Q1, spark and stilt Q2, watcher Q3, mast and relay Q4, lance and lattice Q5, glass Q5, core, hive and petals Q1, foundry and thorn Q2).
