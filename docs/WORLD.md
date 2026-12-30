# Mare Nox: the world

This page adds to `docs/STORY.md` and never changes it. Section 1 is the table that the three campaigns (Q1-Q6, M1-M6, R1-R6) follow. Texts of the game are in Danish and English.

## 1. The nine days

Sea time: day 1 starts at 00:00 on the Dark Sand. A row names the hour, the place, what happens, and how each side sees it. Missions with the same number run in the same hours, in different places, and each is that side's view of the same nine days.

The band (section 4) darkens the sea in passes. For any one tile the dark lasts 96 seconds of the core's clock on the 32-tile map (12 rows of 8 s), and the pattern repeats every 352 seconds (44 rows). The band table in "The band in each mission" (below) was worked out again on 29 December 2026 from `core/nox.c` and each mission's `night`. The passes and times of this table are the story's clock: they are not converted to the core's clock (open point 5). Rows name only the passes that matter. The band table gives, for each of the 18 missions, the second at which the band's front enters the south edge.

| When | Where | What happens | Quorum / Mandate / Remnant see it | Mission |
|---|---|---|---|---|
| D1 05:00 | Dark Sand, south edge | Freight *Plume* lands Core B on dust; its signal starts | Q: core lit, counts the Mandate ship in orbit / M: orbit logs the freight, no reply / R: a hum through the rock | Q1 starts (to D2 06:00) |
| D1 06:30 | Landing Ridge | Lander *Haab*, the Mandate's only lander, sets down on rock with haulers, troopers and Okafor-Lund | Q: dust on the ridge, counted / M: first base lot, rock under it / R: lights on the ridge | M1 starts (to D2 12:00) |
| D1 09:00 | Last Pad | The Remnant read the names at the 2049 ring; Old Bo reads first | Q: 40 small heat marks, not counted / M: not seen / R: names read in the cold | none (R1 starts at D1 12:00) |
| D1 12:00 | Minehome gate, rim | Mandate troopers come up the rim to the shafts | Q: no sight / M: troopers at the gate / R: the gate is held | R1 is the defence |
| D2 02:00 | Masts Field | Quorum raises Mast 1 among the boulders | Q: "Mast 1: eight tiles." / M: a mast, reach unknown / R: the boulders hum | Q1 |
| D2 06:00 | Dark Sand edge | Quorum hive and motes start on the dark sand; Mandate haulers come for helium | Q: motes carry 6 each / M: haulers counted at the edge / R: sand goes quiet under the edge | Q1 ends (hive stands); Q2 starts (to D3 12:00) |
| D2 12:00 | Dark Sand edge | Mandate refinery stands on the dark sand; a Remnant borer digs in beneath it, unseen | Q: sand goes missing, no cause / M: refinery short of haul / R: first sand comes home under the ground | M1 and R1 end; M2 and R2 start (to D3 12:00) |
| D3 12:00 | Rim, Boulder Field | Quorum watcher *Øje* sees a trooper stand still and finds a shaft mouth in the rim | Q: "Øje sees a shaft." / M: a trooper hit, then a voice / R: a whisper moves up the wall | Q2, M2, R2 end; Q3, M3, R3 start (to D4 12:00) |
| D3 18:00 | Minehome shaft | A Mandate trooper goes down the shaft; Signe's voice comes up the wall, on the radio | Q: the shaft is 5 tiles from the watcher, counted / M: "somebody lives here" / R: Signe speaks, against the list's rule | M3 (the voice is found) |
| D4 06:00 | Open radio, all channels | Signe's voice goes out on every open channel: "We are the people under the rim." | Q: Tally records it; 449 asks who it is / M: Okafor-Lund orders the rim searched / R: the names are read again, longer | Q3, M3, R3 end (at D4 12:00) |
| D4 20:00 | Glass Terrace | Quorum's Burning Glass stands, ready for the sun | Q: ready / M: seen from the ridge, logged / R: a glint from the rim | none |
| D5 08:00 | Landing Ridge, Minehome | Mandate Mass Driver and Remnant Deep Hammer are both ready | Q: counts driver and hammer / M: sees hammer marks, not the den / R: Old Bo counts the driver | none |
| D5 22:40 | Masts Field | First dark pass: the band enters the sea from the south and each tile is dark for 96 core seconds. The Burning Glass sits idle | Q: units reload 25 % faster / M: sight 2 tiles less / R: at home in the dark | Q4, M4, R4 start (to D6 03:10) |
| D5 23:05 | Under Mast 2 | Mole comes up under Mast 2 (20 damage to neighbours) and closes its way behind it | Q: Mast 2 hit from below / M: ground opens, a trooper lost / R: the way is open | R4 |
| D6 00:20 | Mast 3, Masts Field | Mass Driver throws one stone (90 damage): Mast 3 falls | Q: signal 8 tiles lost / M: throw in the log from the ridge / R: dust, then quiet | M4 (the throw is in every version) |
| D6 00:50 | Masts Field | Second dark pass | Q: the rest of the masts hold / M: the ridge road holds / R: shafts still open | Q4, M4, R4 go on |
| D6 03:00 | Masts Field | Third dark pass; the night of the masts ends at 03:10 | Each side sees its own result (see below) | Q4, M4, R4 end |
| D6 06:00 | All three sides | Corvane's invoice for the three passes goes to every side | Q: Tally reads it / M: it lands in the Landing's files / R: Old Bo hears it on the open channel | none |
| D6 09:00 | Last Pad | The night's dead are read and entered on the list; the list grows | R: names read / Q: losses counted / M: losses counted | none |
| D7 14:00 | Dark Sand edge, Landing Ridge exit | Invoice day: Corvane freight *Lagune* lands for the ledger and for Ortiz; Mr. Vale's call goes out on open radio, and nobody takes it | Q: Tally checks the bill against its own passes; the freight in sight / M: the bill lists hire per pass; Ortiz in sight / R: the bill lists Minehome as a 2049 asset; the ledger in sight | Q5 stops the freight; M5 gets Ortiz out; R5 takes the ledger |
| D7 18:00 | Dark Sand edge | The freight leaves, or stays, as the mission decided | Q: ledger held or lost / M: Ortiz held or lost / R: ledger held or lost | Q5, M5, R5 end |
| D8 all day | Everywhere | Quiet: the passes go on; the Quorum sets the vote for D9 16:00 | Q: Tally sets the vote / M: Okafor-Lund opens her own code / R: the names read again | none |
| D9 16:00 | Core A, Dark Sand | The Quorum votes again: 450 to 450. Tally asks the player. The vote falls when the mission clock of Q6 and M6 runs out, whatever its length in seconds | Q: the vote / M: the switch is in its gallery, in her hand / R: no sight | Q6; M6 at the same hour in the gallery |
| D9 16:00 | Last Pad | Remnant open the ring; names read one by one over the picture of a ship that can carry them; it leaves empty | R: their own names read | R6 |

After Q6, M6 and R6 are all done, the hidden end (STORY) follows; it has no hour of its own.

### The night of the masts (Q4, M4, R4): what is true whoever wins
Mission second 0 is sea time D5 22:40. The sea times 00:50 and 03:00 are the story's. In the core the three missions of this night start with `night` 0, so the front reaches the south edge at 8 s and the passes of one tile come 352 core seconds apart (open point 1). The old mapping of 10.83 sea seconds to one mission second, with passes at mission seconds 720 and 1440, is not in the code.

Common facts, in every version:
1. Dark passes at D5 22:40, D6 00:50 and D6 03:00. The glass is idle all night: no sun.
2. The mole comes up under Mast 2 at 23:05; the way closes behind it.
3. The stone falls on Mast 3 at 00:20 (set in the Mandate's log). Mast 3 is down by 00:21.
4. Nobody fires the Deep Hammer that night. It stands at dawn.
5. The night's dead go on the Remnant's list at D6 09:00.
6. Corvane's invoice for the three passes goes to all three sides at D6 06:00.
7. No Quorum core stands in Q4, M4 or R4. Where M4 or R4 show one, it is a mast with a lattice beside it.

Who holds the masts at dawn is not common. Each side's own mission 4 decides its version:
- Q4 won: the Quorum holds Masts 1 and 2 and the signal. M4 and R4 are lost.
- M4 won: the Mandate holds the field and the ridge road. Q4 and R4 are lost.
- R4 won: the Remnant holds the shafts under the field. Q4 and M4 are lost.

Only the winner's version is true for that campaign; the other two show it as their defeat. Missions 5 and 6 of each side start from that side's own result, on top of the six common facts.

### The band in each mission
Rule (section 4, as the core plays it): the front is on the south edge (row 31 of the 32-tile map) at second S of the mission. The core starts a mission with `night` rows of the band already on the map (missions/*.toml; `g_front` in `core/nox.c`). The front reaches row 31 at 8 x ((1 - night) mod 44) seconds after the start. S is the entry nearest to second 0, so it lies between -176 and 176: -72 means the front entered 72 s before the mission started, 8 means it enters 8 s after. Row r is reached at S + (31 - r) * 8 s; a tile is dark for 96 s from then (12 rows), and the whole pattern repeats every 352 s (44 rows). The next entry after S is at S + 352. Row r is dark while 0 <= g_front + r - 32 < 12, where g_front starts at `night` and goes up one step every 8 s, modulo 44 (`NOX_DARK` in `core/nox.h`, `g_front` in `core/nox.c`).

The windows below are the ones the core gives for each mission's `night` and clock. The windows that the papers name for rows of the old 64-row map are not on the 32-row map and are not used.

The windows in the table are the core's, not the papers': where a paper gives a row window or a time that the core does not give, the core's value is used here and the paper's is open. `test-results/world_band_check.py` in the MareNox repo still models the old 64-row, 720-second loop and is not updated by this page.

| Mission | Sea start | Night at start (rows) | Front enters the south edge at (s) | Row 31, south edge: dark (s) | Row 0, north edge: dark (s) |
|---|---|---|---|---|---|
| Q1 | D1 05:00 | 0 | 8 | 8-104, 360-448 | 256-352 |
| Q2 | D2 06:00 | 0 | 8 | 8-104, 360-456 | 256-352, 608-704 |
| Q3 | D3 12:00 | 0 | 8 | 8-104, 360-456 | 256-352 |
| Q4 | D5 22:40 | 0 | 8 | 8-104, 360-456 | 256-352, 608-704 |
| Q5 | D7 14:00 | 10 | -72 | 0-24, 280-376 | 176-272, 528-624 |
| Q6 | D9 16:00 | 0 | 8 | 8-104, 360-456 | 256-352, 608-704 |
| M1 | D1 06:30 | 0 | 8 | 8-104, 360-456 | 256-352, 608-704 |
| M2 | D2 12:00 | 0 | 8 | 8-104, 360-456 | 256-352, 608-664 |
| M3 | D3 12:00 | 0 | 8 | 8-104, 360-456 | 256-352, 608-704 |
| M4 | D5 22:40 | 0 | 8 | 8-104, 360-456 | 256-352 |
| M5 | D7 14:00 | 0 | 8 | 8-104, 360-456 | 256-352, 608-704 |
| M6 | D9 16:00 | 0 | 8 | 8-104, 360-456 | 256-352, 608-704 |
| R1 | D1 12:00 | 0 | 8 | 8-104, 360-456 | 256-352 |
| R2 | D2 12:00 | 0 | 8 | 8-104, 360-456 | 256-352, 608-704 |
| R3 | D3 18:00 | 37 | 64 | 64-160, 416-512 | 0-56, 312-408 |
| R4 | D5 22:40 | 0 | 8 | 8-104, 360-456 | 256-352, 608-704 |
| R5 | D7 14:00 | 0 | 8 | 8-104, 360-456 | 256-352, 608-704 |
| R6 | D9 16:00 | 0 | 8 | 8-104, 360-456 | 256-352, 608-704 |

Open points, for the coordinator:
1. The night's end (1500 s, 03:10) and the passes at 0, 720 and 1440 s follow the story's rule, not the core. In the core a tile of the Masts Field goes dark 120 to 216 s after the front's entry in row 16, and 216 to 312 s after it in row 4; the pattern then repeats every 352 s. Q4, M4 and R4 start with `night` 0, so the front is at the south edge at 8 s. The masts' own windows in M4 and R4 need one decision.
2. The sea-time phase is not one schedule across the missions: each mission gives its own S, and missions at different hours do not share a phase except by the rule above.
3. Q3, M3 and R3 end "at D4 12:00" in the table, while R3 starts at D3 18:00 with 1200 s. The end time is not changed here.
4. Q5 and M5 start at D7 14:00 now (were 06:00), with the Lagune landing at the start. Q5's landing time (06:04) and M5's start must follow.
5. The sea times are not the core's clock. The core has only the mission's `clock` (seconds the player sees count down) and the 352-second loop of the band. No sea time is converted.

## 2. The places

1. **Mare Nox** (the sea). Flat grey-brown dust from rim to rim. Ground: dust. Wanted because the helium is here. Corvane took its name off the maps and calls it Sector 14.
2. **Dark Sand** (Mørksandet). A dark field of sand with a violet glitter; Core A stands on its north edge. Ground: dark sand. Wanted because every load gives helium: the richest ground in the sea.
3. **Landing Ridge** (Landingsryggen). A flat shelf of rock, the only hard ground near the sea. Ground: rock. Wanted because bases stand here and the Mandate lands here.
4. **Masts Field** (Mastefeltet). Dust among rows of boulders on the north side. Ground: dust and boulders. Wanted for the signal: whoever stands here holds the Quorum's reach.
5. **Boulder Field** (Stenmarken). Grey boulders of 80 hp, some cracked, some broken. Ground: boulder. Wanted for cover; the road from the Dark Sand to the rim runs through it.
6. **The Rim** (Randen). The wall of an old crater; it stops wheels, not hover. Ground: crater rim. Wanted because its shafts lead into the Remnant's tunnels.
7. **Minehome** (Hjemmet). Old Corvane shafts under the rim; sand floors, rock walls, pipes that carry ice-melt. Ground: sand, rock in the walls. Wanted as the Remnant's home and air; the Deep Hammer (Danish: Dybhammer) stands here.
8. **Last Pad** (Sidste Plads). A concrete ring on rock where the *Homeward* lifted in 2049. Ground: rock. Wanted because it is the only pad a ship has used, and the list is read here.
9. **Glass Terrace** (Glasterrassen). Flat rock terraces facing the sun at the sea's east edge. Ground: rock. Wanted for sun: the Burning Glass fires only when sun lies on both glass and target.
10. **Isgraven** (the Ice Pit). A shaded crater with ice under a thin skin of dust. Ground: ice. Wanted for water and air; a mission goal only, never needed for building.

## 3. Timeline 2041-2061

- 2041 Corvane opens its first helium-3 mine on the Mare Nox sea; the first sand comes home by hauler.
- 2044 Heat takes the data halls of Earth; only helium-3 cooling is cold enough for the new chips.
- 2049 The mines are made automatic, and most miners are cut loose. The *Homeward* lifts from the Last Pad with the patents and not all the miners. The rest stay at Minehome, and children are still being born under the rim after 2049.
- 2051 Blackouts in Europe and the Americas; governments ask the machines to end them.
- 2053 The Quorum's 900 minds run Earth's grids, and the blackouts end.
- 2054 Core A lands on the Dark Sand; its gallery holds the switch.
- 2055 The Quorum cuts off the old robots as too slow; they walk to Minehome and stay there.
- 2056 Earth sends the Mandate: engineers, reservists, volunteers. The war begins, and Corvane sells to both sides.
- 2057 Corvane sells chips to the Quorum and guns to the Mandate; the price of helium-3 climbs.
- 2058 The vote on handing the grid back: 451 for "no, not yet", 449 for "yes". The Quorum keeps the switch on the Moon.
- 2059 Corvane puts the shade, a black sail on a low polar orbit, over the Moon. The Quorum has asked for dark.
- 2060 The *Trefold* leaves Earth with the Mandate on board.
- 2061 Spring: the *Trefold* holds orbit over Mare Nox and the lander *Haab* sets down on the Landing Ridge. The nine days begin.

## 4. How things work

- **Helium-3 and cooling.** The new chips give off more heat than any cooling on Earth can carry, except helium-3 cooled near absolute zero. Helium-3 lies in the dark sand, 1 for every 4 sand. The Moon's dust has it; Earth's ground does not. So the sea decides who keeps thinking.
- **The vote.** A motion needs more than half of the 900 minds. A tie passes nothing, and the Quorum's rules name nobody to break one. A line that Okafor-Lund wrote long ago does (her secret, see persons). The 2058 vote was 451 to 449.
- **The signal.** A core reaches 10 tiles, a mast 8, a relay 6. Inside it the Quorum's units keep their pace and their motes fly; outside it they slow to two thirds. The masts are the Quorum's one army: whoever breaks a mast breaks a piece of it.
- **Tunnels.** The old mine shafts are one network, joined since 2049. A unit that goes into one comes out of any other, and the way takes 4 seconds plus 2 ticks a tile: the farther the shaft, the longer the way. A mole digs its own way and closes it behind itself. The Remnant sit under the rim and hear every move on the surface.
- **Air.** The sea has no air. The halls are sealed, and they hold air made from ice by splitting it. Isgraven's ice feeds Minehome. A sealed hall without power is breathable for about a day, which is why the Mandate's bases carry power first.
- **The shadow.** A moon day lasts about 14 Earth days, but the night over this sea lasts minutes. The reason is the shade: Corvane's black film sail on a low polar orbit, its track set to cross the sea on every pass and moving south to north. The Quorum asked for dark in 2059, because it thinks best in the dark, and Corvane sold the passes to both sides by the minute. The invoice of day 6 is that bill (STORY: in the dark the Quorum thinks best). The Remnant know the passes by heart.
  - The band is the shade drawn on the sea. Its north-south extent is 12 of the 32 rows (40 % of the height, rounded down), and it moves one row every 8 seconds (80 ticks). Its front enters the south edge at a second given by the mission (the band table in section 1); row r is reached (31 - r) x 8 seconds after that.
  - A tile is dark for 96 seconds, then sunny for 256. The whole loop is 352 seconds (44 rows x 8 s).
  - The old figures of a 720-second loop (about 35 to 38 minutes of dark per tile, a loop of 2 h 10 min of sea time) are not in the core and are dropped. The game's dark is 96 s per pass (above).

## 5. Persons

Speakers first. Each has a want, a secret, a way of speaking, and three lines in English and Danish.

**Tally** (Quorum). Speaks in "we" and numbers, no anger. Want: the count to stand. Secret: counts the 449 every day and knows their names.
- EN: "We count 450 for, 450 against." / "Nobody has asked how many freeze." / "The 449 have been quiet a long time."
- DA: "Vi tæller 450 for, 450 imod." / "Ingen har spurgt, hvor mange der fryser." / "De 449 har været stille længe."

**Commander Ines Okafor-Lund** (Mandate). Short and direct; "I" rarely, "we" for the crew. Want: the switch in human hands. Secret: she wrote the tie rule of the Quorum's code when she was young.
- EN: "The switch goes home with me." / "I wrote a line I have never read aloud." / "Eleven million. Say it again."
- DA: "Afbryderen går hjem med mig." / "Jeg skrev en linje, jeg aldrig har læst højt." / "Elleve millioner. Sig det igen."

**Old Bo** (Remnant, mining robot). Speaks of himself as "this one", slow and exact. Want: names on a list, air, quiet. Secret: the *Homeward* had room for 60 more in 2049, and he chose who stayed.
- EN: "This one counts the names, not the guns." / "This one stood on the ring in 2049." / "Quiet is a kind of air too."
- DA: "Denne her tæller navnene, ikke våbnene." / "Denne her stod på ringen i 2049." / "Stilhed er også en slags luft."

**Signe Marr** (Remnant, 19, born at Minehome in 2042, under the ground). Plain words, "up" for the surface. Want: to see Earth once through a window, not a helmet. Secret: she sent her voice on the open radio against the list's rule, and she listens to Earth's news on a set she built.
- EN: "Up there they say our names wrong." / "I have only seen Earth through a helmet." / "We are here. Count us."
- DA: "Deroppe siger de vores navne forkert." / "Jeg har kun set Jorden gennem en hjelm." / "Vi er her. Tæl os."

**Mr. Vale** (Corvane). Friendly and unhurried, calls from somewhere with palms, uses first names. Want: the war to run until the helium is sold. Secret: Corvane holds shares on both sides, and it booked Minehome as an asset in 2049.
- EN: "Nobody here is paying for anything, my friend." / "The sea is still on the invoice." / "Think of the palms. It is warm there."
- DA: "Ingen her betaler for noget, min ven." / "Havet står stadig på fakturaen." / "Tænk på palmerne. Der er varmt."

Minor (six at most):

**Mind 449** (Quorum). Want: the grid back on Earth. Secret: it was first to count the eleven million and has told Tally nothing. Slips into "I" now and then.
- EN: "We were 449, and still are." / "The count is not finished." / "I should not have said that."
- DA: "Vi var 449, og er det stadig." / "Tællingen er ikke færdig." / "Jeg skulle ikke have sagt det."

**Ruth Abara** (Mandate, hopper pilot). Want: one landing, then to walk away. Secret: her hopper has six seconds of fuel more than she told the Mandate. Clipped radio talk.
- EN: "Fuel's good. Trust me." / "Hopper's up. Keep your head down." / "Lamps on the ridge. Home soon."
- DA: "Brændstoffet er fint. Stol på mig." / "Hopperen er oppe. Hold hovedet nede." / "Lamper på ryggen. Hjem snart."

**Pim Aarsland** (Remnant, nine). Want: to see a ship lift off. Secret: at night he climbs to the Last Pad to hear the ring.
- EN: "I went up. The pad is cold and big." / "Will a ship come for the names?" / "I am not scared of the dark."
- DA: "Jeg gik op. Padden er kold og stor." / "Kommer et skib efter navnene?" / "Jeg er ikke bange for mørket."

**Vesna Olund** (Remnant, keeps the list). Exact; reads each name twice. Want: every name read right. Secret: she keeps a second list of the names the Quorum cut off in 2055.
- EN: "Say it slowly: Ada, Ida, Holm." / "That name stays on the list." / "The list is longer than the ship."
- DA: "Sig det langsomt: Ada, Ida, Holm." / "Det navn bliver på listen." / "Listen er længere end skibet."

**Ms. Ortiz** (Corvane, billing clerk). Formal, polite, short sentences, "as per". Want: to leave with her pension. Secret: she sent the invoice to the Remnant on purpose.
- EN: "As per our agreement, the sea is billed." / "Please do not touch the ledger." / "Your pension is in the ledger too."
- DA: "I henhold til aftalen faktureres havet." / "Rør venligst ikke ved hovedbogen." / "Din pension står også i hovedbogen."

**Sergeant Kofi Adu** (Mandate, troopers). Short commands, counts his people. Want: his troopers home alive. Secret: he was told the Mandate would never have to fire on the Remnant.
- EN: "Hold the ridge. Do not fire at shafts." / "Four down, nine up. Move." / "Nobody shoots at children."
- DA: "Hold ryggen. Skyd ikke mod skakterne." / "Fire nede, ni oppe. Videre." / "Ingen skyder efter børn."

## 6. Small texts

### 6a. Unit lines: said when a unit is chosen, or an order is given (24)
Signs per line: at most 24 in each language.

| Line | English | Dansk |
|---|---|---|
| Mote, chosen | Mote, one of four. | Støvfnug, en af fire. |
| Spark, chosen | Spark. Ready. | Gnist. Klar. |
| Stilt, chosen | Stilt. Ready to walk. | Stylte. Klar til at gå. |
| Lance, chosen | Lance. Its reach is 7. | Lanse. Rækkevidde 7. |
| Watcher, chosen | Watcher. Sees hiders. | Øje. Ser de skjulte. |
| Relay, chosen | Relay. Signal carrier. | Relæ. Bærer signalet. |
| Quorum, ordered go | We go. | Vi går. |
| Quorum, ordered hold | We hold. | Vi holder. |
| Hauler, chosen | Hauler. Carries 56. | Høster. Bærer 56. |
| Trooper, chosen | Trooper. Breaks stone. | Astronaut. Bryder sten. |
| Bulwark, chosen | Bulwark. Heavy, slow. | Bolværk. Tung, langsom. |
| Petrel, chosen | Petrel. Long reach, 8. | Stormsvale. Række 8. |
| Mender, chosen | Mender. Gives health. | Lapper. Giver liv. |
| Hopper, chosen | Hopper. Flies, then rests on landing. | Hopper. Flyver, hviler efter landing. |
| Mandate, ordered go | Moving out. | Rykker ud. |
| Mandate, ordered hold | Holding. | Holder stillingen. |
| Borer, chosen | Borer. Digs in. | Bor. Graver sig ned. |
| Rider, chosen | Rider. Mines, two. | Rytter. To miner. |
| Ox, chosen | Ox. One blow on stone. | Okse. Ét slag mod sten. |
| Thrower, chosen | Thrower. Long, slow. | Kaster. Lang, langsom. |
| Mole, chosen | Mole. Goes under all. | Muldvarp. Under alt. |
| Whisper, chosen | Whisper. Takes machines. | Hvisker. Tager maskiner. |
| Remnant, ordered go | Going down. | Vi går ned. |
| Remnant, ordered hold | We wait. | Vi venter. |

### 6b. Radio talk found on the maps (12)
Each line at most 36 signs.

| Found at | English | Dansk |
|---|---|---|
| Landing Ridge, log of *Haab* | Haab here. Rock under us. Good. | Haab her. Sten under os. Godt. |
| Mast 1, Masts Field | Mast 1 up. Eight tiles of quiet. | Mast 1 rejst. Otte felter stille. |
| Last Pad, ring wall | Names are read at nine. Stand up. | Navnene læses kl. ni. Rejs dig. |
| Minehome shaft wall | Who is down there? We are. | Hvem er dernede? Vi er. |
| Core A, gallery | Core A: the switch is in this room. | Kerne A: afbryderen er i dette rum. |
| Corvane office, Dark Sand | Shadow hire per pass: the Quorum. | Skygge-leje pr. passage, til Kvorum. |
| Quorum channel, late | Count: 450 for, 450 against. Repeat. | Tælling: 450 for, 450 imod. Gentag. |
| Mandate files, Landing | Tied count: the keeper decides. | Står det lige, afgør vagten. |
| Last Pad, Pim's sleeping place | Did you hear it? A ship went up. | Hørte du det? Et skib gik op. |
| Remnant channel, Signe | We are the people under the rim. | Vi er folkene under randen. Hej. |
| Mandate channel, Adu | Hold the ridge. No fire at shafts. | Hold ryggen. Skyd ej på skakter. |
| Open radio, Mr. Vale's call | Good evening. Call when it is cold. | Godaften. Ring, når det er koldt. |

### 6c. Found by a player, one a mission (18)
The found lines of the mission papers, which take no radio and no map of their own. A `/` marks a new line; each line has at most 36 signs.

| Found at | English | Dansk |
|---|---|---|
| M1 Plume's ramp, Core B | Plume cargo: 40 t. Corvane, paid. | Plume: 40 t. Corvane, betalt. |
| M2 crate at the refinery | Bill: paid in advance. Corvane. | Regning: betalt. Corvane. |
| M3 log at the mast | Øje log: shade times, by Corvane. | Øje-logbog: Corvanes tider. |
| M4 cabinet on Mast 1 | Cabinet: serviced by Corvane. | Skab: serviceret af Corvane. |
| M5 freight's hold | Ledger 2: sea billed twice. O. | Hovedbog 2: havet to gange. O. |
| M6 switch housing | Sticker: Call when it is cold. | Mærkat: Ring, når det er koldt. |
| Q2 the landing | Corvane owns the sand. / Clause 4. | Corvane ejer sanden. / Punkt 4. |
| Q3 south shaft wall | Shaft 9 is not on the invoice. | Skakt 9 står ikke på fakturaen. |
| Q4 Mast 1 | On lease from Corvane. Billed. | Lejet af Corvane. Faktureres. |
| Q5 Glass Terrace hut | Manifest: one ledger. Do not open. | Manifest: én hovedbog. Åbnes ikke. |
| Q6 Core A gallery | Vale: whichever way, we bill. | Vale: Uanset udfald, faktureres. |
| R1 the gate wall | Gate toll: 1 trooper, 40 sand. / Billed to both sides. | Portafgift: 1 astronaut, 40 sand. / Faktureret til begge sider. |
| R2 refinery office | Refinery 2, dark sand: / 14 helium a load. / Billed to the Mandate. | Raffinaderi 2, mørksand: / 14 helium pr. læs. / Faktureret til Mandatet. |
| R3 shaft 3, inside | Shaft 3 sealed for inspection. / Keep it open for the hire. | Skakt 3 forseglet til inspektion. / Hold den åben til lejen. |
| R4 the mast's plate | Mast 3 invoice: 50 sand to Quorum. / Masts 1 and 2 sold to both sides. | Mast 3 faktura: 50 sand, Kvorum. / Mast 1 og 2 solgt til begge sider. |
| R5 Corvane ledger, p. 14 | Ledger p. 14: Minehome, asset, 2049. / Seats: 60, unsold. | Hovedbog s. 14: Minen, aktiv, 2049. / Pladser: 60, usolgt. |
| R6 the ring | Ring fee: billed per name read, / to the Remnant. | Ringafgift: faktureret pr. navn, / til De Efterladte. |
