# Mandatet: kampagnen i seks missioner / The Mandate: campaign of six missions (M1-M6)

This page is the campaign of the Mandate, as `docs/STORY.md` and `docs/WORLD.md` set it. Speaker: Commander Ines Okafor-Lund. Each mission follows its row of the table in WORLD section 1 (day, hour, place). Texts are in Danish and English; each line of a text screen has at most 36 signs, and `|` ends a line.

## Ground, digits and the band

Maps: 32 x 32 letters; each letter is 2 x 2 tiles, so a map is 64 x 64 tiles (GAME). North is the top row. The shadow band comes from the south.

Tile rows in this page: a letter in map row i is tile rows 2i and 2i+1; a row number here is the top one, 2i.

The band (WORLD section 4): the front reaches the south edge (row 63) at second S of the mission. S may be negative: S = -200 means the front came in 200 s before the mission started. Row r is reached at S + (63 - r) x 8 s; the tile is dark for 208 s from then; the pattern repeats every 720 s. Each mission below gives its S. The arithmetic was checked by `test-results/mandate_band_check.py`.

| Letter | Ground |
|---|---|
| `.` | dust |
| `s` | sand |
| `d` | dark sand (1 helium for every 4 sand) |
| `r` | rock |
| `o` | boulder (80 hp; a trooper breaks it, a hauler or bulwark cannot pass it) |
| `#` | crater rim (stops wheels and legs; hover and hoppers pass) |
| `1`-`9` | a named place; the legend under each map gives the ground under it |

Starting buildings and units stand on the places of the map, named by digit. Every building keeps to its roster rules: the landing rule (a Mandate building stands within 6 tiles, that is 3 letters, of an own building), and no building on boulder or rim.

## Ways to win

GAME lists four ways: destroy all buildings, hold a place, get somebody or something out, last through the shadow. Each Mandate mission is won in its own way; the letter names the way.

| Mission | Way | Win in one sentence |
|---|---|---|
| M1 | K: destroy all enemy buildings | Core B, its hive and its foundry are destroyed. |
| M2 | H: hold a place for a time | Refinery and landing still stand at 11:00. |
| M3 | T: destroy one named unit | The watcher Øje is destroyed before 15:00. |
| M4 | S: last through the shadow | The landing stands when the night ends, at 25:00. |
| M5 | G: get somebody out | Ortiz stands within 2 tiles of the exit before 15:00. |
| M6 | P: take the one thing that ends the count | A trooper stands 10 seconds on the switch before 15:00. |

Missions with no base: M5 (no building, no sand). Defence: M2 (and M4 holds its landing). Getting somebody out: M5.

## Teaching, one thing a mission

| Mission | New thing | Allowed buildings (new in bold) | Allowed units (new in bold) |
|---|---|---|---|
| M1 | sand becomes helium: the refinery and haulers | **refinery** | none beyond the start |
| M2 | troopers come from barracks | **barracks**, **gatekeeper**; refinery, panels | **trooper** |
| M3 | vehicles come from a bay; wheels stop at rim and boulders | **bay**; barracks, gatekeeper, refinery, panels | **bulwark**, **mender**, hauler, trooper |
| M4 | the service pad and the hopper | **pad**; bay, barracks, gatekeeper, panels, refinery | **hopper**; bulwark, mender, hauler, trooper |
| M5 | no base: what you bring is all you have | none (no sand, no landing) | none beyond the start |
| M6 | the switch: stand ten seconds on it, under fire | every Mandate building, `driver` included | every Mandate unit |

By M5 the player has met every Mandate unit and building except `driver`, which stands ready in M4 and is buildable in M6.

## Clocks

The mission clock is shown as m:ss and counts mission seconds. In the night of the masts (M4) one mission second is about 10.83 sea seconds, so the clock and the sea time differ there (see M4). In the other missions the clock counts sea seconds.

## M1 Første lod / The First Lot

- Day and hour: D1 06:30. Place: Landing Ridge and the south edge of the dark sand.
- Length: about 12 minutes.
- Task en: `Build the refinery by the dark sand.|Haulers bring helium home.|Destroy Core B and what it builds.`
- Task da: `Byg raffinaderi ved mørkt sand.|Høstere henter helium hjem.|Ødelæg Kerne B og det, den bygger.`
- Briefing, Commander Ines Okafor-Lund:
  - Screen 1 en: `Haab is down on rock. Good.|We have 400 sand and no helium.|Helium lies in the dark sand.`
  - Screen 1 da: `Haab står på sten. Godt.|Vi har 400 sand og ingen helium.|Helium ligger i det mørke sand.`
  - Screen 2 en: `A freight landed south of the sand.|Its core is lit. It counts us.|Turn it off.`
  - Screen 2 da: `Et fragtskib landede syd for sandet.|Dens kerne lyser. Den tæller os.|Sluk den.`
  - Screen 3 en: `The refinery stands within six tiles|of the landing. Haulers bring 56.|A load of dark sand gives 14 helium.`
  - Screen 3 da: `Raffinaderiet står højst seks felter|fra landingen. Høstere bærer 56.|Et læs mørkt sand giver 14 helium.`
  - Screen 4 en: `Three troopers and two haulers.|Keep them together. No barracks.|Nobody else will come for us.`
  - Screen 4 da: `Tre astronauter og to høstere.|Hold dem samlet. Ingen kaserne.|Ingen andre kommer for os.`
- Map (letters as in the ground table):

```text
................................
................................
................................
................................
........................rrrrrrrr
........................rrrrrrrr
........................rrrrrrrr
....ssssssssssssssssssssrrrrrrrr
....ssdddddddddddddddddsrrrrrrrr
....ssdddddddddddddddddsrrrrrrrr
....ssdddddddddddddddddss.......
....ssdddddddddddddddddss.......
....ssdddddddddddddddddss.......
....ssdddddddddddddddddss.......
....ssdddddddddddddddddss.......
....ssdddddddddddddddddss.......
....ssdddddddddddddddddss.......
....ssdddddddddd2ddddddss.......
....sssssssssssssssssssss.......
......3.........................
.rrrrrrrrrr..........#..........
.rrrrrrrrrroo........#..........
.rrr1rrrrrroo........#..........
.rrrrrrrrrroo........#..........
.rrrrrrrrrr..........#..........
.rrrrrrrrrr..........#..........
.rrrrrrrrrro.........#..........
.rrrrrrrrrro..o......#..........
.rrrrrrrrrr..........#..........
.rrrrrrrrrr..........#..........
.....................#..........
.....................#..........
```

  - 1 Landing Ridge, rock: the landing site, where the Haab lands.
  - 2 Core B, dust south of the dark sand: the freight core. It is the enemy's only base.
  - 3 Refinery site, dust, 3 letters from the landing.
- Start buildings: `landing` at 1, `panels` beside it (both standing).
- Start units: `trooper` 3 and `hauler` 2 at 1.
- Start bank: 400 sand, 0 helium.
- Enemy (Quorum), start: `core` at 2 (standing, 400 sand).
- Enemy timetable (seconds):
  - 0: the core stands; nothing else yet.
  - 90: `hive` placed beside the core, done at 108, with 2 `mote`.
  - 150: `foundry` placed inside the core's signal, done at 174.
  - 210: 2 `spark` out of the foundry, to the north-east.
  - 330: 2 `mote` take the dark sand west of your refinery's field.
  - 420: 2 more `spark`.
  - 600: 1 `stilt` by the foundry door.
- Events:
  - 200 en: `Motes on the sand. They take helium.` da: `Støvfnug tager helium på mørkt sand.`
  - 420 en: `Core B counts our haulers: two.` da: `Kerne B tæller to af vore høstere.`
  - 600 en: `A stilt by the foundry door. Heavy.|Keep the troopers out of its reach.` da: `En stylte ved støberiets dør. Tung.|Hold astronauterne væk fra den.`
- Win (K): the core, the hive and the foundry are destroyed. Lost: the landing is destroyed.
- Surprise, halfway (330 s): the motes take the field west of your refinery. The haulers' field is theirs. The troopers must clear it, or the haulers go to the far field, under the core's sparks.
  - en: `The west field is theirs now.|Clear it, or send the haulers far.|Choose quickly.`
  - da: `Det vestlige felt er deres nu.|Ryd det, eller send høstere langt.|Vælg hurtigt.`
- Shadow: the band's front is on the south edge at S = -200 s, so at the start it already covers rows 38 to 63. The Landing Ridge (tile row 44) is dark from the start to 160 s, and again from 672 to 880 s. The dark sand (tile row 26) is dark from 96 to 304 s, and again from 816 to 1024 s. There the Mandate sees 2 tiles less, the panels give nothing, and Quorum units shoot 25 % faster.
- Found by a player who looks around: a freight cargo list on Plume's ramp, at Core B.
  - en: `Plume cargo: 40 t. Corvane, paid.`
  - da: `Plume: 40 t. Corvane, betalt.`
- Units: 5 Mandate at the start; the Quorum starts with its core alone; at most 40 a side.

## M2 Raffinaderiet holder / The Refinery Holds

- Day and hour: D2 12:00. Place: the south-west edge of the dark sand, with the refinery on it.
- Length: about 11 minutes.
- Task en: `Keep the refinery and landing up.|Hold until the clock says 11:00.|The Quorum comes from the north.`
- Task da: `Hold raffinaderi og landing oppe.|Hold ud, til uret viser 11:00.|Kvorum kommer fra nord.`
- Briefing, Commander Ines Okafor-Lund:
  - Screen 1 en: `The refinery stands on dark sand.|Ours until the clock says eleven.|Nobody has told us who is coming.`
  - Screen 1 da: `Raffinaderiet står på mørkt sand.|Det er vores, til uret viser elleve.|Ingen har sagt, hvem der kommer.`
  - Screen 2 en: `There is a mast in the north.|Its reach is eight tiles, we think.|Watch the boulders for them.`
  - Screen 2 da: `Der står en mast i nord.|Den rækker otte felter, tror vi.|Hold øje med stenene.`
  - Screen 3 en: `Gatekeepers stop sparks. Barracks|make troopers. Both need power.|Panels give it by day only.`
  - Screen 3 da: `Portvagter standser gnister.|Kaserne laver astronauter.|Solpaneler giver strøm om dagen.`
  - Screen 4 en: `One hauler is here. Send it only|when the field is quiet. Losing it|costs helium.`
  - Screen 4 da: `Der er én høster. Send den kun,|når marken er stille. Mister vi den,|mister vi helium.`
- Map:

```text
......ooooooooooooooooooooo.....
..ooo.ooooooooooooooooooooo.....
..ooo.oooooooo3oooooooooooo.....
..ooo.ooooooooooooooooooooo.....
......ooooooooooooooooooooo.....
................................
..sssssssssssssssssssss.##......
..sssssssss2sssssssssss.##......
..ssdddddddddddddddddss.##......
..ssdddddddddddddddddss.##......
..ssdddddddddddddddddss.##......
..ssdddddddddddddddddss.##......
..ssdddddddddddddddddss.##......
..ssdddddddddddddddddss.##......
..ssdddddddddddddddddss.........
..ssdddddddddddddddddss.........
..ssdddddddddddddddddss.##......
..ssdddddddddddddddddss.##......
..ssdddddddddddddddddss.##......
..ssdddddddddddddddddss.##......
..ssdddddddddddddddddss.##......
..ssdddddddddddddddddss.##......
..sssss1sssssssssssssss.##......
........................##......
.rrrrrrrrrrr............##......
.rrrr4rrrrrr............##......
.rrrrrrrrrrr............##......
.rrrrrrrrrrr............##......
.rrrrrrrrrrr............##......
.rrrrrrrrrrr............##......
.rrrrrrrrrrr............##......
.rrrrrrrrrrr............##......
```

  - 1 Refinery site, dust at the dark sand's south edge: the refinery stands here at the start.
  - 2 Quorum hive site, sand on the north edge of the dark sand: the hive stands here at the start (it was set up at D2 06:00, WORLD).
  - 3 Quorum mast, dust among boulders on the Masts edge: standing at the start.
  - 4 Landing site, rock on the south-west shelf: the landing stands here.
- Start buildings: `landing` at 4, `refinery` at 1 (standing; it comes with its hauler), `panels` beside the landing.
- Start units: `trooper` 2 and `hauler` 1, all at 1.
- Start bank: 400 sand, 0 helium.
- Enemy (Quorum), start: `mast` at 3 and `hive` at 2 (standing), 400 sand, 2 `mote` at the north edge.
- Enemy timetable (seconds):
  - 0: the mast and the hive stand (signal 8 from the mast); 2 motes on the dark sand.
  - 60: 2 more `mote` from the hive.
  - 150: `foundry` placed inside the mast's signal, done at 174.
  - 220: 2 `spark` from the north-east, at the refinery.
  - 380: 1 `stilt` and 2 `spark`.
  - 540: 3 `spark` and 1 `stilt`. After this a wave of 4 every 120 s.
- Events:
  - 150 en: `A foundry goes up in their reach.` da: `Et støberi rejses i deres række.`
  - 220 en: `Sparks from north-east. Gatekeepers!` da: `Gnister fra nordøst. Portvagter, nu.`
  - 380 en: `Wave two: a stilt and two sparks.` da: `Bølge to: en stylte og to gnister.`
- Win (H): the refinery and the landing both stand at 660 s (11:00). Lost: the refinery or the landing is destroyed.
- Surprise, halfway (300 s): a Remnant borer digs in under the refinery. The tiles under it run empty and the haulers find no sand. The next field is the dark sand's west edge.
  - en: `Tiles under the refinery run empty.|Something digs under us.|Find the next field: the west edge.`
  - da: `Felterne under raffinaderiet tømmes.|Noget graver under os.|Find næste felt: den vestlige kant.`
- Shadow: the band's front is on the south edge at S = -200 s. The refinery (tile row 44) is dark from the start to 160 s, and again from 672 to 880 s. The south of the dark sand (tile row 30) is dark from 64 to 272 s; the north edge (tile row 18) from 160 to 368 s. Quorum shoots 25 % faster in it; the Mandate sees 2 tiles less.
- Found by a player who looks around: a bill under the crate at the refinery.
  - en: `Bill: paid in advance. Corvane.`
  - da: `Regning: betalt. Corvane.`
- Units: 3 Mandate and 2 Quorum at the start; at most 40 a side.

## M3 Øjet i randen / The Eye on the Rim

- Day and hour: D3 12:00. Place: the Boulder Field and the Rim (Stenmarken and Randen).
- Length: about 12 minutes (limit 15).
- Task en: `Destroy the watcher Øje.|It must not see the shaft.|Wheels cannot pass the rim gap.`
- Task da: `Ødelæg vagten Øje.|Den må ikke se skakten.|Hjul kommer ikke gennem åbningen.`
- Briefing, Commander Ines Okafor-Lund:
  - Screen 1 en: `We are at the rim. It stops wheels|and legs. The gap is blocked by|boulders. Troopers can break them.`
  - Screen 1 da: `Randen stopper hjul og ben.|Åbningen er spærret af sten.|Astronauter kan bryde dem.`
  - Screen 2 en: `Øje is a watcher on a hover frame.|It sees 9 tiles, and it sees|what hides. Find it, kill it.`
  - Screen 2 da: `Øje er en vagt på et svævende stel.|Den ser 9 felter og ser det skjulte.|Find den og ødelæg den.`
  - Screen 3 en: `There is a mast by it, a stilt and|two sparks. Keep the bulwark|between us and them.`
  - Screen 3 da: `Der er en mast ved den, en stylte og|to gnister. Hold bolværket|mellem os og dem.`
  - Screen 4 en: `A vehicle bay can be built now.|Bulwarks, menders and haulers|come from it.`
  - Screen 4 da: `Nu kan vi bygge et værksted.|Bolværk, lappere og høstere|kommer derfra.`
- Map:

```text
..............##................
..............##................
..............##................
..............##.....2..........
..............##................
ssssssssssss..##......1.........
ssssssssssss..##ooooooooooo.....
ssssssssssss..##................
ssssssssssss..##................
ssssssssssss..##................
ssssssssssss..##ooooooooooo.....
ssssssssssss..##ooooooooooo.....
ssssssssssss..5oooooooooooo.....
ssssssssssss..ooooooooooooo.....
ssssssssssss..##ooooooooooo.....
ssssssssssss..##ooooooooooo.....
ssssssssssss..##ooooooooooo.....
ssssssssssss..##ooooooooooo.....
ssssssssssss..##ooooooooooo.....
ssssssssssss..##ooooooooooo.....
ssssssssssss..##ooooooooooo.....
..............##ooooooooooo.....
.rrrrrrrrrrr..##................
.rrrrrrrrrrr..##................
.rrrrrrrrrrr..##................
.rrrr4rrrrrr..##................
.rrrrrrrrrrr..##................
.rrrrrrrrrrr..##................
.rr3rrrrrrrr..##................
.rrrrrrrrrrr..##................
.rrrrrrrrrrr..##................
.rrrrrrrrrrr..##................
```

  - 1 Øje, the watcher, on dust in the north of the Boulder Field.
  - 2 Quorum mast, dust, standing; the enemy's group waits by it.
  - 3 Landing site, rock on the west shelf: the landing stands here.
  - 4 Refinery site, rock by the shelf, 3 letters from the landing; the sand field lies north of it.
  - 5 Shaft mouth in the rim gap (Remnant). It is a place, not a building: the Mandate's map shows it, the Quorum's watcher sees it.
- Start buildings: `landing` at 3, `refinery` at 4, `barracks` and `panels` beside the landing (all standing).
- Start units: `trooper` 3, `hauler` 2, `bulwark` 1, all on the sand field west of the rim.
- Start bank: 400 sand, 0 helium.
- Enemy (Quorum), start: `watcher` at 1, `mast` at 2 (standing), `spark` 2 and `stilt` 1 beside the mast.
- Enemy timetable (seconds):
  - 0: the watcher, the mast, 2 sparks and 1 stilt stand where they are.
  - 180: the watcher moves south along the inner side of the rim, to see the gap.
  - 420: a Remnant `whisper` comes to the gap and walks to the bulwark (the surprise).
  - 600: the stilt and 2 sparks leave the mast by the north path, toward the troopers.
  - 900: if the watcher still stands, the Quorum has the shaft: the mission is lost.
- Events:
  - 180 en: `Øje sees us standing still. Move.` da: `Øje ser os stå stille. Bevæg dig.`
  - 420 en: `Something talks to the bulwark.` da: `Noget taler til bolværket.`
  - 600 en: `A stilt and two sparks, north path.` da: `En stylte og to gnister, nordstien.`
- Win (T): the watcher Øje is destroyed before 900 s. Lost: Øje still stands at 900 s; the landing is destroyed; or all troopers are dead.
- Surprise, halfway (420 s): a whisper comes up the wall. A machine below half health turns to the Remnant in 4 seconds; troopers cannot be taken. The bulwark must stay above half health.
  - en: `A whisper comes up the wall.|Machines below half health turn.|Keep the bulwark whole.`
  - da: `En hvisker kommer op ad muren.|Maskiner under halvt liv vender.|Hold bolværket helt.`
- Shadow: the watcher's row (tile row 10) is dark from 224 to 432 s, and again from 944 to 1152 s. The shaft mouth in the rim gap (tile row 24, the letter 12 of the map) is dark from 112 to 320 s, and again from 832 to 1040 s. The watcher sees 1 tile less there, the Mandate 2 less, and the Quorum shoots 25 % faster.
- Found by a player who looks around: a log at the mast.
  - en: `Øje log: shade times, by Corvane.`
  - da: `Øje-logbog: Corvanes tider.`
- Units: 6 Mandate and 4 Quorum at the start, plus a Remnant `whisper` at 420 s; at most 40 a side.

## M4 Mastenes nat / The Night of the Masts

- Day and hour: D5 22:40. Place: the Masts Field, with the ridge road and the landing on the Landing Ridge.
- Length: about 25 minutes (win at 1500 s, when the night ends at 03:10 sea time).
- Clock: the mission clock is not sea time in this night. One mission second is about 10.83 sea seconds, so mission second 0 is 22:40, 139 s is 23:05, 554 s is 00:20, 720 s is 00:50, 1440 s is 03:00 and 1500 s is about 03:10. Times in the text are mission clock.
- Task en: `Hold the landing and the ridge road.|Survive three passes of the shadow.|The driver fires at Mast 3 at 9:14.`
- Task da: `Hold landingen og landingsvejen.|Overlev skyggen tre gange.|Stenkasteren rammer Mast 3 kl. 9:14.`
- Briefing, Commander Ines Okafor-Lund:
  - Screen 1 en: `Four masts stand in the field.|A lattice goes up beside one mast.|A lance comes from the foundry.`
  - Screen 1 da: `Fire master står i feltet.|Ved en af dem rejses et gitter.|En lanse kommer fra støberiet.`
  - Screen 2 en: `The driver is ours: 90 damage|for 100 sand, once a minute.|It is ready now.`
  - Screen 2 da: `Stenkasteren er vores: 90 skade|for 100 sand, et skud i minuttet.|Den er klar nu.`
  - Screen 3 en: `In the shadow the Quorum shoots|faster, and we see two tiles less.|Solar panels give nothing in it.`
  - Screen 3 da: `I skyggen skyder Kvorum hurtigere,|og vi ser to felter mindre.|Solpanelerne giver intet i den.`
  - Screen 4 en: `Pads can be built now. With a pad,|the bay makes hoppers. They fly|over the rim for twelve seconds.`
  - Screen 4 da: `Servicedæk kan nu bygges. Med det|laver værkstedet hoppere. De flyver|over randen i tolv sekunder.`
- Map:

```text
..........................##....
..........................##....
...ooooooooo2ooooooooo....##....
...o1ooooooooooooooo3o....##....
...ooooooooooooooooooo....##....
..........................##....
................oo........##....
........oo......oo........##....
........oo.........7......##....
..........................##....
....ssssssssss5ssssssssss.##....
....ssdddddddddddddddddss.##....
....ssdddddddddddddddddss.##....
....ssddd6dddddddddddddss.##....
....ssdddddddddddddddddss.##....
....ssdddddddddddddddddss.##....
....ssdddddddddddddddddss.##....
....sssssssssssssssssssss.##....
..............rr..........##....
..............rr..........##....
..............rr................
..............rr................
..............rr..........##....
..............rr..........##....
..............rr..........##....
..............rr..........##....
........rrrrrrrrrrrrrrr...##....
........rr8rrrrrrrrrrrr...##....
........rrrrr4rrrrrrrrr...##....
........rrrrrrrrrrrrrrr...##....
........rrrrrrrrrrrrrrr...##....
........rrrrrrrrrrrrrrr...##....
```

  - 1 Mast 1, Quorum, standing among boulders.
  - 2 Mast 2, Quorum, standing.
  - 3 Mast 3, Quorum, standing; the driver's first throw falls on it at 554 s.
  - 4 Landing site, rock shelf: the landing stands here.
  - 5 Quorum mast, north edge of the dark sand, standing, with a lattice beside it from 150 s. (It was a core in an earlier draft; no Quorum core stands in this night.)
  - 6 Quorum hive, on the dark sand: standing.
  - 7 Quorum foundry, dust: standing.
  - 8 Refinery site, rock, 3 letters from the landing: the refinery stands here.
- Start buildings: `landing` at 4, `refinery` at 8, `bay` and `panels` beside the landing, `driver` on the ridge (all standing; the driver is built, so it fires without a pad).
- Start units: `bulwark` 2, `trooper` 4, `hauler` 2, all on the ridge.
- Start bank: 400 sand, 0 helium.
- Enemy (Quorum), start: `mast` at 1, 2, 3 and 5, `hive` at 6, `foundry` at 7 (all standing), 400 sand; `mote` 4, `spark` 2, `stilt` 2.
- Enemy timetable (mission seconds):
  - 0: as above; the motes work the dark sand.
  - 150: `lattice` placed beside the mast at 5, inside its signal, done at 176 (20 helium from the motes).
  - 240: `lance` 1, out of the foundry (the lattice is standing).
  - 360: wave one: 2 `stilt` and 2 `spark` south along the ridge road.
  - 560: the surprise, see below.
  - 600: wave two: 2 `lance`, 1 `watcher`, 2 `spark`.
  - 840: wave three at the landing: 2 `stilt`, 3 `spark`.
- Events:
  - 139 en: `Ground opens under Mast 2. Gone.` da: `Jorden åbner sig under Mast 2.`
  - 554 en: `Driver fired at Mast 3. It is down.` da: `Mast 3 er nede. Stenkasteren ramte.` (Mast 3 is down by 560 s, 00:21 sea time.)
  - 560 en: `Ground opens on the road. Riders.` da: `Jorden åbner sig. Ryttere kommer op.`
  - 720 en: `The second dark pass. Hold the road.` da: `Skyggen kommer igen. Hold vejen.`
  - 1440 en: `Third dark pass. Morning is near.` da: `Skyggen kommer igen. Snart morgen.`
- Win (S): the landing stands at 1500 s, when the night ends. Lost: the landing is destroyed.
- Surprise (560 s): a Remnant `mole` comes up on the refinery road and does 20 damage to units and buildings beside it. Two `rider` come up with it and lay mines on the road (30 each). The road is theirs until cleared.
  - en: `Ground opens on the refinery road.|Two riders are out. They lay mines.|The road is theirs till we clear it.`
  - da: `Jorden åbner sig ved raffinaderiet.|To ryttere er ude. De lægger miner.|Vejen er deres, til vi rydder den.`
- Shadow (mission seconds; the front enters the south edge at S = 0, 720 and 1440):
  - Pass 1: the south edge of the field (tile row 16) is dark from 376 to 584 s; mast 2 (row 4) from 472 to 680 s; masts 1 and 3 (row 6) from 456 to 664 s; the refinery (row 54) from 72 to 280 s; the landing (row 56) from 56 to 264 s.
  - Pass 2: the south edge from 1096 to 1304 s; mast 2 from 1192 to 1400 s; masts 1 and 3 from 1176 to 1384 s; the landing from 776 to 984 s.
  - Pass 3: the landing (row 56) is dark from 1496 s to the end of the night. The masts are not reached before 1500 s.
- Found by a player who looks around: a cabinet on Mast 1.
  - en: `Cabinet: serviced by Corvane.`
  - da: `Skab: serviceret af Corvane.`
- Units: 8 Mandate and 8 Quorum at the start, plus Remnant units from 560 s; at most 40 a side.

## M5 Ud med Ortiz / Ortiz Out

- Day and hour: D7 14:00. The freight Lagune lands at the start, on the dark sand's south edge. Place: the dark sand's south edge (the freight Lagune's ramp), the Landing Ridge exit, and the Mandate drop zone east of the rim.
- Length: about 12 minutes (limit 15).
- Task en: `Get Ortiz to the Landing Ridge exit.|She rides or walks, you choose.|No base here: what you have is all.`
- Task da: `Før Ortiz ud ad Landingsryggen.|Hun rider eller går, du vælger.|Ingen base her. Det, du har, er alt.`
- Briefing, Commander Ines Okafor-Lund:
  - Screen 1 en: `Ms. Ortiz is on the freight's ramp.|She says the ledger is in the hold.|We take her out. Nothing else.`
  - Screen 1 da: `Fru Ortiz står på fragtskibets ramp.|Hun siger, at den er i lasten.|Vi henter hende. Intet andet.`
  - Screen 2 en: `No base. No landing, no sand here.|Three troopers and two hoppers.|A hopper flies for twelve seconds.`
  - Screen 2 da: `Ingen base. Intet sand her.|Tre astronauter og to hoppere.|En hopper flyver i tolv sekunder.`
  - Screen 3 en: `The Quorum sent two sparks and a|watcher. Their stilts walk slowly.|Out here no signal reaches them.`
  - Screen 3 da: `Kvorum sendte to gnister og en vagt.|Stylterne går langsomt.|Her når signalet dem ikke.`
  - Screen 4 en: `The road runs past the boulders.|Riders lay mines. The rim is a wall|for troopers. A hopper goes over.`
  - Screen 4 da: `Vejen går forbi stenene.|Ryttere lægger miner.|Randen stopper ben. Hopper flyver.`
- Map:

```text
................................
.ssssssssssssssssssssss.........
.sssssssssssss4soooooooooooooooo
.sssssssssssssssoooooooooooooooo
.sssssssssssssssoooooooooooooooo
.sssssssssssssssoooooooooooooooo
.sssssssssssssssoooooooooooooooo
.sssssssssssssssoooooooooooooooo
.sssssssssssssssoooooooooooooooo
.sssssssssssssssoooooooooooooooo
.ssssssssssssssssssssss.........
.ssssssssssssssssssssss.........
.ssssssssssssssssssssss.........
.ssssssssssssssssssssss.........
.sssssssss1sss##sssssss.........
.sssssssssssss##sssssss.........
................................
................................
....oooooo....##................
....oooooo....##................
.......5......##................
..............##................
rrrrrrrrrrrrr.##................
rrrrrrrrrrrrr.##................
rrrrrrrrrrrrr.##........3.......
rrrrrrrrrrrrr.##................
rrrrrrrrrrrrr.##................
rrr2rrrrrrrrr.##................
rrrrrrrrrrrrr.##................
rrrrrrrrrrrrr.##................
rrrrrrrrrrrrr.##................
rrrrrrrrrrrrr.##................
```

  - 1 Freight Lagune and Ortiz, on the ramp, sand at the dark sand's south edge. Ortiz is here at the start.
  - 2 Exit, Landing Ridge, rock. A unit with Ortiz within 2 tiles of it wins.
  - 3 Mandate drop zone, dust east of the rim: the troopers and hoppers start here.
  - 4 Quorum sparks and watcher, north, dust.
  - 5 Road by the boulders, where the riders lay their mines.
- Start buildings: none. There is no base.
- Start units: `trooper` 3 and `hopper` 2 at 3. Ortiz is a `trooper` at 1 that is ours to bring out: 45 hp, no weapon; she walks only when one of ours is within 2 tiles.
- Start bank: 0 sand, 0 helium.
- Enemy (Quorum), start: `spark` 2 and `watcher` 1 at 4. No Quorum building stands here: no core, mast or relay, so every Quorum unit is outside signal and moves and shoots at two thirds of its pace.
- Enemy timetable (seconds):
  - 0: 2 sparks and the watcher at 4.
  - 180: 2 `stilt` leave 4 down the west side.
  - 300: 2 `rider` (Remnant) at 5 lay 2 mines each on the road.
  - 420: 3 `spark` from 4.
  - 600: 1 `stilt` more from 4.
- Events:
  - 60 en: `Ortiz is on the ramp. She is well.` da: `Ortiz er på rampen. Hun er i orden.`
  - 180 en: `Stilts north. Slow: no signal.` da: `Stylter mod nord. Intet signal.`
  - 330 en: `Mines on the road. Hopper, lift her.` da: `Miner på vejen. Hopper, løft hende.`
- Win (G): Ortiz, alive, stands within 2 tiles of the exit (2) before 900 s; she may come out in a hopper. Lost: Ortiz dies, or 900 s pass.
- Surprise, halfway (330 s): the road at 5 is mined and the watcher has seen it. The ground way is closed; only a hopper passes the rim. The plan changes to the air.
  - en: `The road is mined. Ground way shut.|Only a hopper passes the rim.|Take her with you now.`
  - da: `Vejen er minet. Landvejen er lukket.|Kun en hopper kommer over randen.|Tag hende med nu.`
- Shadow: the band's front is on the south edge at S = -200 s, at D7 14:00. The exit (tile row 54) is dark from the start to 80 s, and again from 592 to 800 s. The freight (tile row 28, letter row 14) is dark from 80 to 288 s, and again from 800 to 1008 s: the Mandate sees 2 tiles less there, and Quorum units shoot 25 % faster.
- Found by a player who looks around: in the freight's hold, Ortiz's page.
  - en: `Ledger 2: sea billed twice. O.`
  - da: `Hovedbog 2: havet to gange. O.`
- Units: 6 Mandate (Ortiz among them) and 3 Quorum at the start, plus Remnant riders at 300 s; at most 40 a side.

## M6 Afbryderen / The Switch

- Day and hour: D9 16:00. Place: Core A on the north edge of the dark sand, with its gallery. The vote falls at 16:00: the mission clock runs up to that moment, and the vote falls when the clock is out (900 s here).
- Length: about 15 minutes (limit 15).
- Task en: `Stand ten seconds on the switch.|Core A's gallery holds it.|The vote closes in 15 minutes.`
- Task da: `Stå ti sekunder på afbryderen.|Kerne A's galleri har den.|Afstemningen lukkes om 15 minutter.`
- Briefing, Commander Ines Okafor-Lund:
  - Screen 1 en: `I wrote part of the Quorum's code,|when I was young. Nobody here knows.|An old line I never read aloud.`
  - Screen 1 da: `Jeg skrev en del af Kvorums kode,|da jeg var ung. Ingen her ved det.|En linje, jeg aldrig har læst højt.`
  - Screen 2 en: `The switch is in Core A's gallery.|A trooper who stands ten seconds|on it takes it. The count stops.`
  - Screen 2 da: `Afbryderen står i Kerne A's galleri.|Står en astronaut ti sekunder der,|tager hun den. Tællingen stopper.`
  - Screen 3 en: `The glass fires only in sun.|The shadow comes over the gallery.|They shoot faster in it. Use it.`
  - Screen 3 da: `Glasset skyder kun i sol.|Skyggen kommer over galleriet.|De skyder hurtigere i den. Brug den.`
  - Screen 4 en: `Tally counts 450 for, 450 against.|We can stop the count. Ten seconds.|Do not stop for the dead.`
  - Screen 4 da: `Tally tæller 450 for, 450 imod.|Vi kan stoppe den. Ti sekunder.|Stands ikke for de faldne.`
- Map:

```text
.......................rrrrrrrrr
.......................rrrrrrrrr
....sssssssss2sssssssssrrrrrrrrr
....ssssssssss1ssssssssrrrrrrrrr
....ssdddddddddddddddddrrrr4rrrr
....ssdddddddddddddddddrrrrrrrrr
....ssddddddddddddd##ddrrrrrrrrr
....ssddddddddddddd##ddrrrrrrrrr
....ssddddddddddddd##ddrrrrrrrrr
....ssddd5ddddddddd##ddddddss...
....ssddddddddddddd6#ddddddss...
....ssddddddddddddd##ddddddss...
....ssddddddddddddd##ddddddss...
....ssddddddddddddd##ddddddss...
....ssddddd7ddddddd..ddddddss...
....ssddddddddddddd..ddddddss...
....ssdddddddddddddddddddddss...
....sssssssssssssssssssssssss...
....sssssssssssssssssssssssss...
................................
.........oooooooooooooo.........
.........oooooooooooooo.........
.........oooooooooooooo.........
................................
rrrrrr8rrrr.....................
rrrrrrrrrrr.....................
rrrrrrrrrrr.....................
rrr3rrrrrrr.....................
rrrrrrrrrrr.....................
rrrrrrrrrrr.....................
rrrrrrrrrrr.....................
rrrrrrrrrrr.....................
```

  - 1 Core A, Quorum, standing on the north edge of the dark sand.
  - 2 The switch, in the gallery inside Core A, on its north side. A trooper stands here ten seconds to win.
  - 3 Landing site, rock shelf: the landing stands here.
  - 4 Burning Glass site, Glass Terrace, rock: the Quorum glass stands here.
  - 5 Quorum hive, dark sand.
  - 6 Quorum foundry, dust by the rim.
  - 7 Quorum lattice, dark sand.
  - 8 Refinery site, rock, 3 letters from the landing: the refinery stands here.
- Start buildings (Mandate, standing): `landing` at 3, `refinery` at 8, `barracks`, `bay`, `pad` and `panels` on the rock beside the landing.
- Start units (Mandate): `trooper` 6 (one is the Commander, named Okafor-Lund), `bulwark` 3, `hauler` 2, `hopper` 2, `mender` 1.
- Start bank (Mandate): 400 sand, 120 helium.
- Enemy (Quorum), start: `core` at 1, `hive` at 5, `foundry` at 6, `lattice` at 7, `glass` at 4, `thorn` 2 by the core (all standing); 400 sand; `mote` 6, `spark` 4, `stilt` 2, `lance` 2, `watcher` 1.
- Enemy timetable (seconds):
  - 0: as above.
  - 120: on the open channel Tally counts the votes (see the event).
  - 272: the shadow comes over the gallery (to 480 s): Quorum shoots 25 % faster.
  - 480: `glass` fires on the bay: 160 damage over 4 seconds on 3 x 3 tiles, both in sun (the surprise).
  - 660: `glass` charges again, for its next shot (every 180 s).
  - 900: the vote closes (the clock is out, D9 16:00). If no trooper has stood on the switch for ten seconds, the count is 450 to 450 and the switch stays.
- Events:
  - 120 en: `Tally: 450 for, 450 against.` da: `Tally: 450 for, 450 imod.`
  - 272 en: `Shadow on it. They shoot faster.` da: `Skyggen. De skyder hurtigere nu.`
  - 480 en: `Glass fires on the bay. Move troops.` da: `Glasset skyder værkstedet. Flyt.`
  - Win, en: `Eleven million. Say it again.` da: `Elleve millioner. Sig det igen.`
- Win (P): a trooper stands ten seconds on the switch (2), alive, before 900 s. The win line is the last event. Lost: all troopers are dead, or 900 s pass without the switch.
- Surprise, halfway (480 s): the glass fires on the bay. The bay (200 hp) survives with 40 hp if nothing else hits it. The plan changes: the troops move into the gallery's shadow, out of the sun, and the glass is put out of reach.
  - en: `The glass has the bay in its sun.|Troops into the gallery shadow.|The bay will live. Do not waste it.`
  - da: `Glasset skyder værkstedet i solen.|Flyt troppen i galleriets skygge.|Værkstedet lever. Spild det ikke.`
- Shadow: the gallery (tile row 4) is dark from 272 to 480 s, and again from 992 to 1200 s. The glass (tile row 8) is dark from 240 to 448 s, so the glass is dark for its first shots; it fires only where both glass and target are in sun.
- Found by a player who looks around: a sticker on the switch's housing.
  - en: `Sticker: Call when it is cold.`
  - da: `Mærkat: Ring, når det er koldt.`
- Units: 14 Mandate and 15 Quorum at the start; at most 40 a side.

## Checks and open points

- Maps: each map is 32 x 32 letters; each digit has a legend line; the start places are reachable on wheels where wheels must go (M1: haulers from the landing to the refinery and the dark sand; M2: the refinery to the dark sand; M3: the refinery to the sand field, and the bulwark is stopped by the rim gap; M4: the landing to the refinery and the ridge road; M6: the landing to Core A by wheels; M5: troopers on legs from the drop zone through the rim gap to the freight and the exit).
- Text: every line of every text screen has at most 36 signs; each screen has at most 3 lines; each briefing has 3 to 5 screens.
- Ids: every id in the start, allowed and enemy lines is a roster id. Costs used: hauler carries 56; refinery 200 sand; driver 500 sand and 156 helium, fires for 100 sand every 60 s; hopper made at the bay, needs a pad; lattice 180 sand and 20 helium.
- Band: every window in this page follows the one model (S per mission, row r at S + (63 - r) x 8 s, dark 208 s, loop 720 s); `test-results/mandate_band_check.py` gives the numbers.
- Found messages (one per mission) are new lines in the style of WORLD 6b; WORLD should take them.
- M5's Ortiz is a `trooper` of the Mandate side with no weapon; the roster has no passenger unit.
- Win lines use the lines of the roster's Tally and Okafor-Lund (`We count 450 for, 450 against`; `Eleven million. Say it again.`).
- Night of the masts: no Quorum core stands in M4 (place 5 is a mast with a lattice beside it). The third dark pass is in the mission's log at 1440 s; the night ends at 1500 s, so the masts are not dark for the third pass.
