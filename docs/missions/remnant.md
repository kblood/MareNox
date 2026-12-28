# Mare Nox: the campaign of the Remnant (De Efterladte)

Six missions, R1 to R6, of 10 to 25 minutes each. Speakers: **Old Bo** ("this one") and **Signe Marr**. Every text is Danish and English. A text screen is at most 3 lines of 36 signs, and `|` ends a line. Times are sea time (`docs/WORLD.md`, section 1) or the mission's seconds from its start (s).

## Conventions
- **Map**: 32 x 32 letters, each letter 2 x 2 tiles (64 x 64 tiles), north at the top. `.` dust, `s` sand, `d` dark sand, `r` rock, `o` boulder, `#` crater rim, `1` to `9` places (each explained in its mission).
- **Band**: the front enters the south edge (tile row 63) at the second S that the mission gives. Tile row r is reached at S + (63 - r) x 8 s; a tile is dark for 208 s from then, and the pattern repeats every 720 s (`docs/WORLD.md`, sections 1 and 4). Letter line i covers tile rows 2i (north) and 2i+1 (south). Each mission lists the dark seconds of its places; `test-results/remnant_band.py` computes them.
- **Clock**: R1 counts mission seconds with the band from 0 s; the last tile row leaves the north edge at 712 s, and the loop closes at 720 s. R4 runs one mission second as 10.83 sea seconds (0 s = 22:40). R5 runs 5 sea seconds per sea minute, so one mission second is 12 sea seconds (14:00 to 18:00 is 1 200 s). A tile is dark for 208 mission seconds in every mission.
- **Shafts** are one network (GAME): a unit that enters one comes out of another after 2 seconds plus 2 ticks a tile (0.2 s a tile) of the distance between them. Wheels may use it to cross the rim.
- **Props**: things the roster and `docs/UNITS.md` do not yet say are marked (prop.) and listed at the end.

## The six missions

| No. | Name (da / en) | Kind | Way to win | Day and hour | New thing |
|---|---|---|---|---|---|
| R1 | Porten / The gate | defence | the shade crosses the sea once while the minehead stands | D1 12:00 | the borer dig-in |
| R2 | Mørksandet / The dark sand | attack | every Mandate building is destroyed | D2 12:00 | the yard and the ox |
| R3 | Sidste Plads / The last pad | getting somebody out, no base | Signe reaches place 5 alive in the mole | D3 18:00 | the mole and its passengers |
| R4 | Mastefeltet / The masts field | hold | two of the field shafts stand at 03:00 | D5 22:40 | the whisper |
| R5 | Fakturaen / The invoice | getting something out | the ledger crate goes into a shaft before 18:00 | D7 14:00 | the hammer |
| R6 | Ringen / The ring | hold | the three ring places are free of Mandate units after 15 min | D9 16:00 | nothing: all is known |

No two missions are won in the same way. R4 and R6 both hold ground, but R4 counts shafts at a deadline and R6 counts free places on a ring.

---

## R1. Porten / The gate (defence)
- **Day and hour**: D1 12:00, Minehome gate on the Rim. Length about 12 minutes (720 s).
- **Task**
  - da: `Hold porten, til skyggen | er gået én gang over havet. | Minen må ikke falde.`
  - en: `Hold the gate until the shade | has crossed the sea once. | The minehead must not fall.`
- **Briefing (Old Bo)**
  - screen 1, da: `Denne her står ved porten. | Mandatets folk kommer op ad randen. | De vil til skakterne.`
  - screen 1, en: `This one stands at the gate. | Mandate troopers climb the rim. | They want the shafts.`
  - screen 2, da: `Porten er den eneste vej op. | Skakterne mod vest og øst | er også veje. Hold dem åbne.`
  - screen 2, en: `The gate is the only way up. | The shafts west and east | are roads too. Keep them open.`
  - screen 3, da: `Grav borerne ned. Sand kommer | hjem under jorden. | Det er ikke meget. Det er nok.`
  - screen 3, en: `Dig the borers in. Sand comes | home under the ground. | It is not much. It is enough.`
  - screen 4, da: `Rytterne er hurtige og dør let. | Brug dem mod de første, | og hold borerne i jorden.`
  - screen 4, en: `Riders are fast and die easily. | Use them on the first ones, | and keep the borers under.`
- **Places**
  - 1 = the gate: a gap in the rim, rock. Mandate troopers come up here.
  - 2 = east shaft mouth on the rim.
  - 3 = west shaft mouth on the rim.
- **Map**

```
................................
..sss...........................
..sss....................ddd....
..sss..........o.........ddd....
......................dd.ddd....
............oo........dd........
............o.........dd....o...
.........ossss..................
..........ssss..................
...rrr....................rrr...
...rrr..............o.....rrr...
....................o...........
#####3########1r########2#######
................................
....sss.........................
....sss.........................
....sss.........................
................................
..............rr................
..............rr................
..............rr................
................................
....................dddddd......
....................dddddd......
....................dddddd......
................................
......o.........................
......o.........................
..................sss...........
..................sss...........
..................sss...........
................................
```

- **Start units**: `borer` 2, `rider` 2.
- **Start buildings**: `minehead` 1 (north of the rim, 400 sand in its store), `burrow` 1.
- **Allowed units**: `borer`, `rider`. **Allowed buildings**: `minehead`, `shaft`, `burrow`, `kettle`.
- **Enemy (Mandate), seconds from start**
  - 0: `trooper` 4 come north from the south edge to the gate.
  - 120: `bulwark` 2 take position on the rim road below the gate.
  - 300: `hopper` 1 flies over the rim and lands behind it with `trooper` 2 (the surprise).
  - 480: `trooper` 4 more at the gate.
  - 600: `petrel` 1 on the south road, 8 tiles from the gate.
- **Events**
  - 60 s, da: `Astronauter ved porten. | Tæl dem.`
  - 60 s, en: `Troopers at the gate. | Count them.`
  - 300 s, da: `En hopper lander bag randen. | Porten er ikke den eneste vej.`
  - 300 s, en: `A hopper lands behind the rim. | The gate is not the only way.`
  - 720 s, da: `Skyggen er gået over havet. | Minen står.`
  - 720 s, en: `The shade has crossed the sea. | The minehead stands.`
- **Win**: at 720 s the minehead stands. **Lose**: the minehead falls.
- **Surprise (300 s)**: the hopper lands north of the rim. Hoppers fly over rims, so the gate is no longer the only way up.
- **Shadow**: the gate (tile rows 24 and 25) is dark from 304 s to 520 s: row 25 from 304 s to 512 s, row 24 from 312 s to 520 s. The rim shafts (places 2 and 3) are dark at the same seconds. Mandate units see 2 tiles less there and cannot see the dug-in borers. The kettle works in the dark; the Remnant are not changed.
- **Found on the wall (Corvane)**
  - da: `Portafgift: 1 astronaut, 40 sand. | Faktureret til begge sider.`
  - en: `Gate toll: 1 trooper, 40 sand. | Billed to both sides.`

---

## R2. Mørksandet / The dark sand (attack)
- **Day and hour**: D2 12:00, Dark Sand, the Mandate refinery on the field. Length up to 25 minutes (1 500 s).
- **Task**
  - da: `Ødelæg alle Mandatets bygninger | på Mørksandet.`
  - en: `Destroy every Mandate building | on the Dark Sand.`
- **Briefing (Signe Marr)**
  - screen 1, da: `Mørksandet er deres nu. | Vi har gravet under dem. | Helium kommer hjem.`
  - screen 1, en: `The dark sand is theirs now. | We dug under them. | The helium comes home.`
  - screen 2, da: `Deres raffinaderi står oven på os. | Høsterne kommer for at hente. | Lad dem komme.`
  - screen 2, en: `Their refinery stands on top of us. | The haulers come to fetch. | Let them come.`
  - screen 3, da: `Skrotpladsen laver okser. | En okse bryder sten med ét slag. | Byg den nu.`
  - screen 3, en: `The scrapyard makes oxen. | An ox breaks stone in one blow. | Build it now.`
  - screen 4, da: `Kvorums støvfnug er ved nordkanten. | De bærer sand og rører ikke ved os. | Lad dem være.`
  - screen 4, en: `Quorum motes are at the north edge. | They carry sand and leave us alone. | Leave them be.`
- **Places**
  - 1 = north edge of the field: 2 Quorum `mote` on the sand. They do not fight; killing them is allowed.
  - 2 = the Mandate refinery, on the dark sand.
  - 3 = Landing Ridge, rock: the Mandate barracks.
  - 4 = west shaft mouth on the rim, where your side comes out.
- **Map**

```
#...............................
#...............................
#..............1................
#.ssssssssssssssssssssssssssss..
#.ssssssssssssssssssssssssosss..
#.ssssssssssssssssssssssssssss..
#.ssssssssssssssssssssssssssss..
#.ssssssssssssssssssssssssssss..
#.ssssssdddddddddddddddsssssss..
#.ssssssddddddddddddoddsssssss..
#.ssssssddddoodddddddddsssssss..
#.ssssssdddddddddddddddsssssss..
#.ssssssdddddddddddddddsssssss..
#.ssssssdddddddddddddddsssssss..
#.ssssssddddddd2dddddddsssssss..
#.ssssssdddddddddddddddsssssss..
4.ssssssdddddddddddddddsssssss..
#.ssssssdddddddddddddddsssssss..
#.ssssssdddddddddddddddsssssss..
#.ssssssdddddddddddddddsssssss..
#.ssssssdddddddddddddddsssssss..
#.ssssssssssssssssssssssssssss..
#.ssssssssssssssssosssssssssss..
#.ssssssssssssssssosssssssssss..
#.ssssssssssssssssssssssssssss..
#.ssssosssssssssssssssssssssss..
#.ssssssssssssssssssssssssssss..
#.ssssssssssssssssssssssssssss..
#.ssssssrrrrrrrrrrrrrrrrrrrrrs..
#.......rrrrrrrr3rrrrrrrrrrrr...
#.......rrrrrrrrrrrrrrrrrrrrr...
#.......rrrrrrrrrrrrrrrrrrrrr...
```

- **Start units**: `borer` 3, `rider` 2.
- **Start buildings**: `minehead` 1 (inside the rim, behind place 4), `burrow` 1.
- **Enemy (Mandate) at start**: `refinery` 1 at place 2, `barracks` 1 at place 3, `hauler` 2 on the dark sand, `trooper` 4 at the refinery.
- **Allowed units**: `borer`, `rider`, `ox`. **Allowed buildings**: `minehead`, `shaft`, `burrow`, `kettle`, `yard`.
- **Enemy (Mandate), seconds from start**
  - 150: `barracks` makes `trooper` 2 more, at place 3.
  - 300: `bulwark` 1 leaves place 3 for the dark sand.
  - 600: `hopper` 1 flies `trooper` 2 onto the rim behind the minehead (the surprise).
  - 900: `trooper` 2 walk north from place 3 along the boulder road.
- **Events**
  - 60 s, da: `Høstere på Mørksandet. | Vores borere er under dem.`
  - 60 s, en: `Haulers on the dark sand. | Our borers are under them.`
  - 600 s, da: `En hopper lander to astronauter | bag minen. Vend dig om.`
  - 600 s, en: `A hopper lands two troopers | behind the minehead. Turn round.`
  - 900 s, da: `Raffinaderiet får kun lidt sand. | Hold øje med høsterne.`
  - 900 s, en: `The refinery gets little sand now. | Watch the haulers.`
- **Win**: every Mandate building is destroyed. **Lose**: the minehead falls, or 1 500 s pass with a Mandate building standing.
- **Surprise (600 s)**: the hopper lands two troopers behind your minehead, so the army must turn back before the refinery falls.
- **Shadow**: the refinery (place 2, tile rows 28 and 29) is dark from 72 s to 288 s and again from 792 s to 1 008 s. Place 1 (rows 4 and 5) is dark from 264 s to 480 s and from 984 s to 1 200 s. The barracks (place 3, rows 58 and 59) is dark from 0 s to 48 s and from 552 s to 768 s. Mandate units see 2 tiles less there. The Mandate's panels give no power in the shade; if its use is then above its power, its barracks makes troopers at half pace. Dug-in borers are not changed.
- **Found in the refinery office (Corvane)**
  - da: `Raffinaderi 2, mørksand: | 14 helium pr. læs. | Faktureret til Mandatet.`
  - en: `Refinery 2, dark sand: | 14 helium a load. | Billed to the Mandate.`

## R3. Sidste Plads / The last pad (getting somebody out, no base)
- **Day and hour**: D3 18:00, Minehome shaft 3 and the Rim. Length about 20 minutes (1 200 s).
- **Task**
  - da: `Led Signe sikkert til Sidste Plads | i muldvarpen. Undgå skakt 3.`
  - en: `Get Signe alive to the Last Pad | in the mole. Avoid shaft 3.`
- **Briefing (Signe Marr)**
  - screen 1, da: `Jeg har set Jorden gennem en hjelm. | Nu vil jeg tale på en åben kanal. | Det er imod listen.`
  - screen 1, en: `I have seen Earth through a helmet. | I want to talk on an open channel. | That breaks the list.`
  - screen 2, da: `Muldvarpen tager Signe og en rytter. | Vi går under randen fra skakt 1 | til Sidste Plads.`
  - screen 2, en: `The mole takes Signe and a rider. | We go under the rim from shaft 1 | to the Last Pad.`
  - screen 3, da: `Skakt 3 er tæt på vejen. | Skakt 2 er stille. | Brug den, hvis du kan.`
  - screen 3, en: `Shaft 3 is close to the road. | Shaft 2 is quiet. | Use it if you can.`
  - screen 4, da: `Mandatets astronauter patruljerer. | I skyggen ser de to felter mindre. | Vent på skyggen.`
  - screen 4, en: `Mandate troopers patrol in pairs. | In shade they see 2 tiles less. | Wait for the shade.`
- **Places**
  - 1 = shaft mouth on the rim, west. Signe starts here, in the mole.
  - 2 = shaft mouth on the rim, centre. Quiet.
  - 3 = shaft mouth on the rim, east. Close to the Mandate road.
  - 4 = the Boulder Field, centre.
  - 5 = Sidste Plads (the Last Pad), a rock ring in the south-east. The goal.
  - 6 = the Mandate landing, south edge.
- **Map**

```
................................
..sssssss.......................
..sssssss...........ddddddddd...
..sssssss...........ddddddddd...
..sssssss...........ddddddddd...
..sssssss...........ddddddddd...
..sssssss...........ddddddddd...
..sssssss...........ddddddddd...
..sssssss...........ddddddddd...
................................
................................
................................
###1###########2###########3####
................................
...........o....................
.......o........................
.........o..o...................
.............o..................
........o.4.....................
...........o....................
......o.........................
..........o...........rrrrrrr...
......................rrrrrrr...
......................rrr5rrr...
......................rrrrrrr...
......................rrrrrrr...
..rrrrr...............rrrrrrr...
..rrrrr.........................
................................
................................
...............6................
................................
```

- **Start units**: `mole` 1 (carries Signe and one rider), `rider` 2.
- **Start buildings**: none. No base: nothing may be built in this mission.
- **Allowed units**: `mole`, `rider`. **Allowed buildings**: none.
- **Enemy (Mandate and one Quorum watcher), seconds from start**
  - 0: `trooper` 3 patrol the Boulder Field, south of the rim.
  - 150: `hopper` 1 flies `trooper` 2 to place 6.
  - 300: `watcher` 1 (the Quorum's Øje) appears on the rim above shaft 3 (the surprise).
  - 420: `trooper` 3 walk to shaft 3 and go down it; they come up at shaft 2 about 7 s later (2 s plus 2 ticks a tile, 24 tiles).
  - 600: `trooper` 2 wait on the road to place 5.
  - 900: `hopper` 1 lands `trooper` 2 at place 5.
- **Events**
  - 60 s, da: `Signe er i muldvarpen. | To ryttere følger med.`
  - 60 s, en: `Signe is in the mole. | Two riders follow.`
  - 300 s, da: `Øje ser en skakt. | Skakt 3 er registreret.`
  - 300 s, en: `Øje sees a shaft. | Shaft 3 is counted.`
  - 616 s, da: `Skyggen er over randen. | Gå nu.`
  - 616 s, en: `The shade is over the rim. | Go now.`
- **Win**: Signe, in the mole, stands on place 5 alive before 1 200 s. **Lose**: the mole dies (Signe with it), or 1 200 s pass.
- **Surprise (300 s)**: the watcher sees shaft 3, so the road from shaft 3 is watched. Go by shaft 2 and under the rim, or dig the mole straight from shaft 2 to place 5.
- **Shadow**: the rim (shafts 1 to 3, tile rows 24 and 25) is dark from 616 s to 832 s; the Last Pad (place 5, rows 46 and 47) from 440 s to 656 s; the Mandate landing (place 6, rows 60 and 61) from 328 s to 544 s. In the dark the Mandate sees 2 tiles less, and the mole can pass the road unseen. The mole and the riders are not changed. A rider that stands still for 30 ticks is hard to see (ambush).
- **Found in shaft 3 (Corvane)**
  - da: `Skakt 3 forseglet til inspektion. | Hold den åben til lejen.`
  - en: `Shaft 3 sealed for inspection. | Keep it open for the hire.`

## R4. Mastefeltet / The masts field (hold)
- **Day and hour**: D5 22:40 to D6 03:00, the Masts Field on the north side. Night of the masts (common facts in `docs/WORLD.md`). Length up to 25 minutes (1 500 s; 0 s = 22:40). One mission second is 10.83 sea seconds: the second pass enters at 720 s (00:50), the third at 1 440 s (03:00), and the night ends at about 1 500 s (03:10).
- **Task**
  - da: `Hold mindst to skakter under feltet | til kl. 03:00.`
  - en: `Keep at least two field shafts | standing until 03:00.`
- **Briefing (Old Bo)**
  - screen 1, da: `Denne her tæller navnene. | I natten skyder Kvorum hurtigere. | Vi ser lige så godt.`
  - screen 1, en: `This one counts the names. | At night the Quorum shoots faster. | We see as well as ever.`
  - screen 2, da: `Masterne er Kvorums eneste hær. | Bryd signalet, så kravler de. | Mast 3 står for tæt på skakterne.`
  - screen 2, en: `The masts are the Quorum's army. | Break the signal, and they crawl. | Mast 3 stands too close to shafts.`
  - screen 3, da: `Kl. 00:20 kaster Mandatet en sten. | Vi kan ikke standse det. | Hold skakterne, mens mast 3 falder.`
  - screen 3, en: `At 00:20 the Mandate throws a stone. | We cannot stop it. | Hold the shafts while Mast 3 falls.`
  - screen 4, da: `Skakterne er ét net. | Man går ned i én og op i en anden. | Brug det.`
  - screen 4, en: `The shafts are one net. | Go down in one, up in another. | Use it.`
- **Places**
  - 1 = the Quorum's Mast 1 site, dust among boulders.
  - 2 = the Quorum's Mast 2 site, dust among boulders.
  - 3 = the Quorum's Mast 3 site, dust among boulders.
  - 4 = your field shaft, standing at the start.
  - 5 = your field shaft, standing at the start.
  - 6 = your field shaft, standing at the start.
  - 7 = the Quorum's road in the south: its mast with a lattice beside it, and its army, come from here.
  - 8 = the relay place, south of the rim.
  - 9 = the Mandate road to the west.
- **Map**

```
................................
................o.........o.....
....o.....o.........o...........
......1.........2.........3.....
........o.............o........o
............o...............o...
..............o.....o...........
..o...4.........5.....o...6.....
................................
................................
################r###############
................................
................................
................................
................8...............
................................
................................
................................
........rrrrr...................
........rrrrr...................
................................
................................
....................sssssssss...
....................sssssssss...
....9...............sssssssss...
....................sssssssss...
................................
................................
................7...............
................................
................................
................................
```

- **Start units**: `borer` 2 (idle at places 4 and 5), `ox` 2, `rider` 2.
- **Start buildings**: `shaft` 3 (places 4, 5, 6), `burrow` 1, `yard` 1, `den` 1. Start sand 400, a prop. store kept for the field (the roster gives a store only to the minehead, landing and core).
- **Allowed units**: `borer`, `rider`, `ox`, `whisper`. **Allowed buildings**: `shaft`, `kettle`, `burrow`, `yard`, `den`.
- **Enemy (Quorum), seconds from start**
  - 0: `mast` at places 1, 2, 3 and 7 stand; a `lattice` stands beside the mast at place 7. `spark` 4 and `stilt` 2 are at place 7.
  - 60: `stilt` 3 and `lance` 1 walk north from place 7 to the field.
  - 139: scripted, not yours: a Remnant `mole` comes up under Mast 2 (place 2) and does 20 to its neighbours (23:05).
  - 200: `watcher` 1 (Øje) at place 8 sees the field; it shows hidden units within 5 tiles.
  - 300: `relay` 2 at place 8 carries the signal over the rim.
  - 554: scripted: the Mandate stone falls on Mast 3 (place 3). Mast 3 is down at 555 s (00:20 to 00:21), and shaft 6 is cracked (its joins are lost).
  - 800: `spark` 4 and `lance` 2 come through the gap in the rim.
  - 1 000: `stilt` 2 more.
- **Events**
  - 139 s, da: `En muldvarp kommer op under Mast 2. | Vejen er åben.`
  - 139 s, en: `A mole comes up under Mast 2. | The way is open.`
  - 554 s, da: `Mast 3 falder for stenen. | Skakt 6 er revnet.`
  - 554 s, en: `Mast 3 falls to the stone. | Shaft 6 is cracked.`
  - 1 440 s, da: `Kl. 03:00. Natten går. | Tæl skakterne.`
  - 1 440 s, en: `03:00. The night is going. | Count the shafts.`
- **Win**: at 1 440 s (03:00) at least two of shafts 4, 5 and 6 stand (a cracked one counts). **Lose**: fewer than two stand at any time.
- **Surprise (554 s)**: the stone takes Mast 3 and cracks shaft 6 at once, so the field loses its east side. The Quorum's second wave comes through the rim gap at 800 s.
- **Shadow**: the band is over the field in two passes. The shafts (places 4 to 6, tile rows 14 and 15) are dark from 384 s to 600 s and from 1 104 s to 1 320 s. The Quorum's masts 1 to 3 (tile rows 6 and 7) are dark from 448 s to 664 s and from 1 168 s to 1 384 s. The third pass enters at 1 440 s and has not reached the field by 03:00. In the dark the Quorum shoots 25 % faster, sees 1 tile less and its petals give nothing. The Remnant are not changed; the kettle works in the dark.
- **Found on the mast (Corvane)**
  - da: `Mast 3 faktura: 50 sand, Kvorum. | Mast 1 og 2 solgt til begge sider.`
  - en: `Mast 3 invoice: 50 sand to Quorum. | Masts 1 and 2 sold to both sides.`

## R5. Fakturaen / The invoice (getting something out)
- **Day and hour**: D7 14:00, Dark Sand edge, the Corvane ramp. The Lagune leaves at 18:00 (1 200 s; 5 s per sea minute). Length 20 minutes.
- **Task**
  - da: `Få hovedbogen ned i en skakt | før Lagunen går kl. 18.`
  - en: `Get the ledger into a shaft | before the Lagune leaves at 18:00.`
- **Briefing (Signe Marr)**
  - screen 1, da: `Hovedbogen står på rampen. | Corvane skriver os ned også. | Vi tager den.`
  - screen 1, en: `The ledger sits on the ramp. | Corvane writes us down too. | We take it.`
  - screen 2, da: `Adu har fire mand ved rampen. | Han lovede: ingen skud mod skakter. | Vi regner med det.`
  - screen 2, en: `Adu has four men at the ramp. | He promised: no fire at shafts. | We count on that.`
  - screen 3, da: `En rytter kan løfte kassen. | Stå stille, mens den løftes. | Så ned i skakten.`
  - screen 3, en: `A rider can lift the crate. | Stand still while it is lifted. | Then down a shaft.`
  - screen 4, da: `Dybhammeren: 480 sand og 120 helium. | Den rammer 8 felter i en linje. | Lad borerne arbejde.`
  - screen 4, en: `The hammer: 480 sand, 120 helium. | It hits 8 tiles in a line. | Let the borers work.`
- **Places**
  - 1 = shaft mouth on the rim, west (start).
  - 2 = shaft mouth on the rim, east (start).
  - 3 = the Corvane ramp, rock. The ledger crate lies here.
  - 4 = the Lagune's landing pad, rock, south-east. The freight leaves from here.
  - 5 = the Mandate road, north-south.
- **Map**

```
................................
................................
................................
................................
................................
................................
................................
................................
................................
....................o...........
................................
................................
######1#############2###########
................................
...............ssssss.........o.
..dddddddddddddssssss...........
..dddddddddddddssssss.....5.....
..dddddddddddddssssss...........
..dddddddddddddssssso...........
..dddddddddddddssssss...........
..dddddddddddddsssoss...........
..dddddddddddddsssoss...........
..dddddddddddddssssss.rrrrrrr...
..dddddddddddddssssss.rrrrrrr...
..dddddddddddddssssss.rrr3rrr...
..dddddddddddddsossss.rrrrrrr...
..dddddddddddddssosss.rrrrrrrrrr
...............ssssss......rrrrr
...............ssssss......rr4rr
...........................rrrrr
........o.......................
................................
```

- **Start units**: `borer` 2, `rider` 2, `ox` 1, `mole` 1, `whisper` 1.
- **Start buildings**: `minehead` 1, `shaft` 2 (places 1 and 2), `burrow` 1, `yard` 1, `den` 1. Start sand 400 in the minehead, helium 0.
- **Allowed units**: all Remnant: `borer`, `rider`, `ox`, `thrower`, `mole`, `whisper`. **Allowed buildings**: all Remnant: `minehead`, `shaft`, `kettle`, `burrow`, `yard`, `den`, `nailer`, `hammer`.
- **Enemy (Mandate), seconds from start**
  - 0: `trooper` 4 hold the ramp at place 3. `hauler` 2 load sand on the dark field.
  - 400: `trooper` 2 walk from place 5 to shaft 2 to watch it.
  - 600: the surprise: the crate goes onto a `hauler` (prop.), which drives toward place 4 with `bulwark` 1 as escort.
  - 800: `hopper` 1 flies `trooper` 2 onto the ramp at place 3.
- **Events**
  - 60 s, da: `Ortiz: "I henhold til aftalen | faktureres havet."`
  - 60 s, en: `Ortiz: "As per our agreement, | the sea is billed."`
  - 600 s, da: `Hovedbogen er på en høster. | Den kører mod Lagunen.`
  - 600 s, en: `The ledger is on a hauler. | It drives to the Lagune.`
  - 1 000 s, da: `Lagunen begynder at laste. | Ca. 200 sekunder tilbage.`
  - 1 000 s, en: `The Lagune starts loading. | About 200 seconds left.`
- **Win**: the ledger crate is carried into shaft 1 or shaft 2 before 1 200 s. **Lose**: 1 200 s pass with the crate outside the Remnant's hands, or the minehead falls. A crate that is dropped outside stays where it lies until somebody lifts it (prop.).
- **Surprise (600 s)**: the crate goes onto a hauler and leaves for the Lagune. Stop the hauler; when it dies the crate drops on its tile (prop.). A whisper that takes the hauler (below half health) takes the crate with it.
- **Shadow**: the ramp (place 3, tile rows 48 and 49) is dark from 0 s to 128 s and from 632 s to 848 s; the Lagune pad (place 4, rows 56 and 57) from 568 s to 776 s. Mandate units see 2 tiles less at the ramp, and a rider that stands still for 30 ticks is hard to see.
- **Found in the Corvane ledger (page 14)**
  - da: `Hovedbog s. 14: Minen, aktiv, 2049. | Pladser: 60, usolgt.`
  - en: `Ledger p. 14: Minehome, asset, 2049. | Seats: 60, unsold.`

## R6. Ringen / The ring (hold)
- **Day and hour**: D9 16:00, the Last Pad. The names are read; the ship comes and leaves empty. Length 15 minutes (900 s).
- **Task**
  - da: `Hold de tre pladser på ringen fri | for Mandatet i femten minutter, | mens navnene læses.`
  - en: `Keep the three ring places clear | of Mandate units for 15 minutes, | while the names are read.`
- **Briefing (Old Bo)**
  - screen 1, da: `Skibet kommer, og det går tomt. | Navnene læses, ét efter ét. | Denne her står på ringen igen.`
  - screen 1, en: `The ship comes and leaves empty. | The names are read, one by one. | This one stands on the ring again.`
  - screen 2, da: `Mandatets hoppere lander på ringen. | Vi har tre pladser. Hold dem. | Ingen skyder efter børn.`
  - screen 2, en: `Mandate hoppers land on the ring. | We have three places. Hold them. | Nobody shoots at children.`
  - screen 3, da: `Vesna læser hvert navn to gange. | Det tager længere end skibet. | Det er meningen.`
  - screen 3, en: `Vesna reads each name twice. | It takes longer than the ship. | That is the point.`
  - screen 4, da: `Hver skakt åbner mod ringen. | Ingen ved, hvem der går op. | Gå stille.`
  - screen 4, en: `Every shaft opens to the ring. | Nobody knows who comes up. | Move quietly.`
- **Places**
  - 1 = ring place, inside the rock ring. It must stay free of Mandate units.
  - 2 = ring place, inside the rock ring. It must stay free of Mandate units.
  - 3 = ring place, inside the rock ring. It must stay free of Mandate units.
  - 4 = the minehead site, south of the ring.
  - 5 = the Mandate's landing south of the rim.
  - 6 = the Landing Ridge, rock, where the Mandate starts.
- **Map**

```
................................
................................
................................
................................
........rrrrrrrrrrrrrrrrr.......
........r...............r.......
........r...............r.......
........r..1............r.......
........r.......2.......r.......
........r............3..r.......
........r...............r.......
........r...............r.......
........rrrrrrrrrrrrrrrrr.......
................................
................................
................4...............
............................o...
................................
################.###############
................................
..........................rrrrr.
....o.....................rrrrr.
....o.....................rrrrr.
..........................rrrrr.
......................5.........
................................
..rrrrrrrrrrr.......o...........
..rrrrrrrrrrr.......o...........
..rrrr6rrrrrr...................
..rrrrrrrrrrr...................
..rrrrrrrrrrr...................
................................
```

- **Start units**: `borer` 2, `rider` 2, `ox` 2, `thrower` 1, `mole` 1, `whisper` 1.
- **Start buildings**: `minehead` 1 (place 4), `shaft` 3 (places 1, 2, 3), `burrow` 1, `yard` 1, `den` 1.
- **Allowed units**: all Remnant units. **Allowed buildings**: all Remnant buildings. Nothing is new in this mission.
- **Enemy (Mandate), seconds from start**
  - 0: `trooper` 4 at place 6.
  - 200: `hopper` 2 fly `trooper` 4 to place 5.
  - 300: `bulwark` 2 drive north from place 6 to the rim gap.
  - 450: the surprise: a Mandate Mass Driver (`driver`) throws 90 damage at place 2 (scripted, prop.). The shaft there is cut.
  - 500: `hopper` 2 land `trooper` 4 on place 1.
  - 650: `petrel` 1 at 8 tiles south of place 2.
- **Events**
  - 60 s, da: `Skibet er på radaren. | Det er tomt, og det kommer.`
  - 60 s, en: `The ship is on the radar. | It is empty, and it is coming.`
  - 450 s, da: `Stenkasteren rammer plads 2. | Skakten dér er knust.`
  - 450 s, en: `The Mass Driver throws on place 2. | The shaft there is cut.`
  - 900 s, da: `Femten minutter. Navnene er læst. | Skibet går, tomt.`
  - 900 s, en: `Fifteen minutes. The names are read. | The ship leaves, empty.`
- **Win**: at 900 s no Mandate unit stands on places 1, 2 or 3. **Lose**: a Mandate unit stands on one of them at 900 s, or the minehead falls.
- **Surprise (450 s)**: the Mass Driver cuts the shaft at place 2 and its joins are lost, so the Mandate can come up there.
- **Shadow**: the ring places are in the band: place 3 (tile rows 18 and 19) from 152 s to 368 s, place 2 (rows 16 and 17) from 168 s to 384 s, place 1 (rows 14 and 15) from 184 s to 400 s. Places 3 and 2 are dark again from 872 s and 888 s. Mandate units see 2 tiles less there; the Remnant are not changed.
- **Found at the ring (Corvane)**
  - da: `Ringafgift: faktureret pr. navn, | til De Efterladte.`
  - en: `Ring fee: billed per name read, | to the Remnant.`

## Props used (not yet in the roster or UNITS)
- The ledger crate (R5): a unit that stands on the crate for 30 ticks lifts it and carries it like a load; the crate drops on the tile of a carrier that dies.
- Mole passengers who are not units (R3: Signe): she counts as the mole's cargo; losing the mole loses her.
- Scripted events (R4 mole and stone, R6 Mass Driver): not a player's unit, no versus rule applies.
- The R4 field store of 400 sand (above): a prop. store, since the roster gives stores only to the minehead, landing and core.
- The Mandate's crate hauler (R5), the hopper landings (R1, R2, R3, R6) and the trooper's way down a shaft (R3) use UNITS rules as they stand.
