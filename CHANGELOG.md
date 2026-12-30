# Changelog

The changelog is for players. Each release has its own section, named by its version (the release workflow takes the
section as the notes of the GitHub release). See [docs/RELEASE.md](docs/RELEASE.md).

## 0.3.0

Two people can play one war in the browser, and the free war's corners are fairer.

### Two in the browser (not yet on the web server)
- **Together, in the title menu.** Make a room and send its link or its six-letter code to the other player, or join
  with a code, or open a link. Nobody gives a name; the room only says "you" and "the other player".
- **The room's page.** Both press I am ready, and the host starts the war. The host chooses the kind of war (against
  each other, or side by side against the computer), the map and the sides; the relay draws the corners and the night.
- **The war for two.** The orders of both players go to the same war at the same step, so both see the same war.
  The top bar has the war menu, the speed (x1 and x2, set by the one who made the room), and Look here (a mark on
  the other's map).
- **Lines and waiting.** The game says when the other player is waiting, when the line is lost and comes back, and
  when the other has paused, given up or offered a draw. If the other player is away for ten seconds, you may let the
  computer take their side; the war goes on.
- **Pause, draw, give up.** Pause stops the war for both. A draw needs both players. Give up ends the war at once
  and the other side wins.
- **The report.** When the two wars stop being the same, the page offers to save the war so far as a report
  (NOXREP01.REP), to be played again.
- **The relay** is to run on the web server beside the game. Until it is up, the page says that playing together is
  not possible just now, and the rest of the game works as before.

### Together on Windows and Linux (not yet on the web server)
- **The same rooms.** The Windows and Linux program has the Together row in its title menu: make a room and send the code,
  or join with a code. A room can be joined from the browser page and from the program, and the other way round.
- **Windows** uses the system's own secure line (Windows 8 and later). Nothing to install.
- **Linux** needs OpenSSL 3 or 1.1 on the system for playing together. Without it the game plays alone and says why.
- **Ctrl+V** puts a copied code, or the code of a copied link, on the join page.
- The same wars, the same steps and the same sums on both systems; a war that stops being the same says so.

### The free war's corners
- **The north-west corner has a smaller edge in a free war.** Units from the north-west corner won more than half of
  the computer wars between equal sides (about 56 in 100). In a free war the way the units find their path now turns its
  order over in each side's own field: over all maps the north-west side wins about 50 in 100. On open ground it still
  leans to one corner (about 58 in 100), and on the boulders to the other (about 40 in 100). The campaign missions keep
  the old order, so their places are as they were.
- **A war saved before this version** goes on with the old order, so it plays as it did.

### Web
- **The title menu fits a short phone** (360 by 640) without scrolling.
- **A try to open the line gives up after eight seconds** and says so, instead of waiting for ever.
- **A room link pasted into the open title page** joins its room, as a link that opens the page does.
- **A draw offered while the war menu is open** shows at once, with Accept.
- **The room page on a phone** fits its frame: the link box and its button stay inside it.
- **The enemy click fix is 0.2.1's** (listed there); this version keeps it.

## 0.2.1

One fault mended. The rules, the missions and the saves are those of 0.2.0.

- **Web, Windows, Linux, DOS and Amiga: an enemy in sight can always be clicked.** With units chosen, a click on an
  enemy was taken as an order to walk to its place in more than half of the game's ticks, so the units did not attack it.
  0.1.0 and 0.2.0 have the fault. The C64 does not.
- **Amiga: the small map shows every enemy in sight.** The same fault left some of them out from tick to tick.
- **C64:** nothing is changed; the cartridge plays as 0.2.0.

## 0.2.0

The changes from the state that the 0.1.0 section below describes.

### Saves
- **Amiga war saves.** In a free war or a campaign mission, Esc and then Save writes the war to one of two places on
  the game disk, which must not be write-protected. Continue on the title lists the saved places. After a restart a
  resumed war has its camera, speed, pause state and calm or battle music; the tune starts again from its beginning.
  Selection and control groups are not saved.
- **Amiga: a save the disk refuses** says so, and offers Try again or Go on without saving. A place whose old copy
  cannot be read is not written over until you choose Try again.
- **Amiga: "Could not save your progress" with nothing wrong** is mended. The game's clock was now and then read wrong,
  and the save gave up before the disk had answered. 0.1.0 has the fault: there, choose Try again.
- **Windows, Linux and DOS: the game time in a save** no longer wraps after about 109 minutes; a two-hour war showed
  the wrong time. Saves in the old format are refused.
- **Windows, Linux and DOS: a war that ends while its words are up** is kept when the window is closed. A won campaign
  mission counts as won.
- **Windows, Linux and DOS: a cut or damaged data file** (MARENOX.DAT) is refused with a message, not started with
  parts of it missing.
- **DOS: the message for a missing or damaged data file** is shown in text mode and waits for a key. It was wiped from
  the screen at once.
- **Web: Continue** lists every save the browser holds, the newest first. Save and File are off once a war is over, and
  a save the browser refuses is said in the bar. The language is kept between visits, and a war between one side and
  itself is refused.
- **Web: the autosave is kept per tab.** Two open tabs no longer write over each other's war, a duplicated tab gets its
  own id, and the bar says when another tab keeps its war. A war that has ended is dropped from the autosave.

### Keys and screens
- **The speed keys work on Windows, Linux and DOS.** + and - change the speed of the war, as do = and the keypad's +
  and -. On Windows and Linux the keypad's digits are the digit keys.
- **DOS: `-dk` gives the speed keys of a Danish keyboard.** Without it the keys are those of a US keyboard: on a Danish
  one the + key slowed the war and the - key did nothing.
- **Amiga: Ctrl with 1 to 9 makes a control group** from the chosen units; 1 to 9 calls it back.
- **Amiga: the arrow keys move the war's map**, a tile a press, and on while a key is held. Up and Down scroll the
  panel's list when the pointer is not on the map.
- **Amiga: speed 2 and speed 4 run at two and four times the normal pace.** They ran at 2.5 and 5 times before.
- **Amiga: the title's Continue is grey** only when no mission is open to continue and no saved war can be opened.
- **Amiga: the save places are numbered 1 and 2** in the save box, and a choice of four or more kinds shows at most
  three rows in the panel, with "+N" for the rest.
- **Amiga: a machine with 1 MB of memory and no slow RAM** gets the message that it has no slow RAM. The old message
  said the machine had 512 KB only, which was false for it.
- **Web: while the How to play pages cover the war, its keys wait**, and Esc does not clear a choice or a placement
  before the pages close. The minimap centres on the right place on small screens, and the pictures stay sharp at
  zoom 2 and 3.
- **PC: a press in the black border or on the full-screen bars is ignored**, and the placement frame is drawn once.
- **PC: a burning glass or a driver that will not fire** says why: the glass is in the night band, or the driver has
  sand under it. It used to say "Still charging" every time.
- **PC: the Made and Lost counts are right** when a new unit takes the number of one that died in the same tick. The
  new unit no longer takes over the old unit's selection or control groups.
- **DOS: the mouse pointer and its range are given back** when the program ends.

### Refusals and endings
- **A war that ends with both sides' last buildings lost in the same tick is a draw.** Each version words it on its
  end page: "Draw" on Windows, Linux, Amiga and web, "DRAW: nobody holds it." on the C64.
- **C64: a refusal says why.** Too little He3 says so; a full unit queue says "Queue busy"; a shortage of sand is named
  only when sand is the cause.
- **C64: the He3 figure has four digits**, so 1250 is no longer shown as 125.
- **C64: a free war has no clock words**, and its missions' briefings are not restored from a save.
- **C64: the panel stays readable while a war is saved.** Its letters broke up for some seconds before. A save is also
  a little quicker.
- **A free war after a mission with a clock has no clock.** The mission's clock ran on beside the map on the Amiga and
  the C64, and a base lost after it had run out was told as "Time is up". The war itself was not cut short.
- **Amiga: a side can no longer be set against itself** in the free-war menu. That choice opened the war before it
  again. Left on a row of that menu now goes back; it went forward, as Right does.

### The computer players
- **The computer levels pay and wait differently.** Easy pays 2 eighths of the sand a load brings home (was 3), its
  Remnant diggers dig slower (26 ticks a grain, was 21), and its first wave waits 6.8 minutes (was 6). Normal's Mandate
  sand pays 6 eighths (was 8), its Remnant diggers dig faster (8 ticks a grain, was 11), and its first wave waits 3.2
  minutes (was 4). Hard's Quorum sand pays 8 eighths (was 7), and its Remnant diggers dig at normal's pace (was slower).
- **The computer's shaft and mast aims** go to your main building only after it has been seen. Before that they aim at
  the middle of the map; they used to aim at a place that mirrored its own base.
- **The computer's riders** lay their mine only when a mine is really laid.
- **The computer's tactics** follow its side. Quorum keeps its waves together and sends relays behind them. Mandate uses
  rested hoppers to carry nearby troopers, and its troopers clear boulders on the march. Remnant uses forward shafts,
  moles, mines and whispers. Normal and Hard send reserves to help collectors under fire. Hard attacks sooner and
  favours visible, damaged buildings. At every level a big weapon waits for an enemy building to come into sight.
- **The computer's home** is its first building that stands, not the first place of its list, which may be empty.

### Rules
- **A mine laid on sand or dark ground** no longer makes that ground buildable again.
- **A landed hopper's rest counts down while it fights**, as well as while it stands or walks.
- **Riders die with the mole or hopper they ride** when it leaves the map.
- **A whisper that finds its side full** takes no machine and pays nothing; before, the load was paid and the machine
  lost.
- **Power short: the pads, the sand scraping and the big weapons keep working** at half pace. Before, they stopped while
  a side used more power than it made.
- **A spark pack that does not fit** comes out as the room allows; the rest waits in the queue, its price already paid. Before, the units that did not fit were dropped and their sand lost.
- **A side with every unit number in use** is refused an order for a unit before anything is paid. Before, the sand was taken and the unit never came.
- **A mole or hopper under the ground with no room near its goal** waits there. Before, it walked to the corner of the map.
- **Motes whose hive is gone** deliver to the nearest hive of their side, else to their core. Before, they went to the first hive in the list. Haulers now also take the nearest refinery.
- **A power use above 255** still counts as a shortage. Before, the count wrapped around, so a side with many big users could look as if it had power to spare.
- **The Deep Hammer's west and north lines** stop at the shaft when a shaft stands within 8 tiles of the map edge. Before, the strike also reached the houses on the far side of the shaft.

### Missions
- **Mandate 1**: the win also needs 100 helium banked. The task names the refinery field and all three targets.
- **Mandate 2**: the troopers no longer walk to the motes at the start.
- **Mandate 6**: one mender, not two, and the units gather at a rally place.
- **Quorum 1**: the clock is 448 seconds (was 800). The hauler stops where the motes can see it, and the shadow words
  come at 390 seconds.
- **Quorum 2**: after the barracks falls, three more troopers come at 840 seconds and two at 900 seconds.
- **Quorum 5**: the glass charges only with power and sun, and no line says it is charged at 180 seconds.
- **Quorum 6**: the start words say where the army stands (ten tiles south of Core A) and where power comes from
  (petals, by day).
- **Remnant 1**: half of each south wave comes by the behind road, and the task names the yard and the ox the bank can
  buy. **Remnant 5**: two troopers come to the ramp at 180 seconds. **Remnant 6**: the warning about the bulwarks comes
  at 240 seconds, not 280.
- **The task and the words of the missions** name the places, units and goals that the game checks, and promise no
  guns that a mission does not have. Quorum 3's exit is named, and Remnant 4 needs two of its three field shafts.

### Words and the Danish text
- **One name per thing** on Windows, Linux, the web and the C64: "Free war" (Danish: Fri krig) on the title menu, "Time
  left" on the goal line, "Middel" for the middle level, "Begynd" to start, and "Group n stored" when a group is kept.
- **The Danish text has had a second reading** on the game's texts and the main pages: Kvorum, Mandatet and De
  Efterladte as the names of the sides, opgave for a mission, tik for a tick, and plainer sentences.
- **Descriptions of the pad and the hopper** say what the core does.

### Sound
- **The web: a tune of the same family after a fade to silence is heard.** The end music after a win or a loss plays.
- **The web: a key that moves a story scene on plays the sounds it passes.**
- **The web: the story's radio, door, hum, rumble, beep and blip sounds play.** They were silent.
- **PC: the story's tunes and sounds are set without a race** with the sound thread.

### Documents
- **The public site** has the play page, the story and the docs for each version, in English and Danish, with the
  pictures of the game.

## 0.1.0

Mare Nox is a small real-time strategy game about a war for the Moon. You look down on the Moon's ground, build a base
on sand and helium, and fight with one of three sides that each live in their own way. One rules core runs on all of
them: the same numbers, the same missions and the same war, for the Commodore 64, the Amiga, DOS, Windows, Linux and the
web. This is the first release. Not every version has everything; the table at the end says what each one has.

### The three sides
- **The Quorum** (Danish: Kvorum) - many and near each other. Its motes fly to a field you give the hive; a signal from
  its cores (10 tiles), masts (8) and relays (6) keeps the army at full pace, and its units hit harder when they stand
  together. Its weak spot is the masts.
- **The Mandate** (Danish: Mandatet) - few, and worth keeping. Its haulers carry more sand and are slow and strong; a crew
  gets out of a lost vehicle and can be brought home. Every loss hurts.
- **The Remnant** (Danish: De Efterladte) - from below. Its borers dig in and bring sand home under the ground; its shafts
  link up across the map; its units hide, lay mines and take over damaged machines. In the open it is the weakest.

Each side has its own big weapon, dear and seen by the enemy when it is ready. It wounds a base but does not end a war.

### Missions and war
- **The campaign: 18 missions.** Six for each side, in order. A mission stays locked until the one before it is won.
  Every mission says in one sentence what it wants. Its win is a list of conditions that must all hold, for example:
  things destroyed, a unit brought to a place, an area cleared of enemy units, houses built, helium banked, the enemy
  without houses or fighters, or a time that must pass. A mission is lost on a time limit or when a thing it needs is gone.
- **The free war.** Choose your side, the side against you, one of eight maps, and the computer's level (easy, normal
  or hard). On Windows, Linux, DOS and the web you can also watch two computers play each other.
- **The shadow.** A band of night moves over the map from south to north. Solar power stops in it, everybody sees less,
  and the Quorum's units reload faster. Plan for it.
- **Saves.** On Windows, Linux and DOS: three save places by hand, and one that the game writes itself every 2 minutes
  in a war and when the window closes. Each save records the side, the mission or free war, and the time. A damaged save
  is refused with a message. The web version saves in the browser's own storage for its page. The Commodore 64 keeps
  saved wars on its cartridge; the Amiga saves won missions, the
  language and the sound level on its disk, but not a war in the middle.

### Story, films, music and language
- **The story** comes between the missions: an intro, a briefing before each war, a film after a win or a loss, and the
  ends of the campaign. It is written in Danish and in English; the menus are too, and you can switch in the title menu.
- **The films** on the Commodore 64 are the same story scenes, played on the cartridge.
- **The music** on Windows, Linux and the web is a set of recorded tunes that cross-fade between the menu, the calm and
  the battle; without those files the game plays its own notes. DOS, the Commodore 64 and the Amiga play the
  tunes as notes. The tunes are composed by us for these games, from our own written descriptions; the recorded files
  were made with OpenAI's sound generation. The large story pictures were made with an image generator, then cut to
  size and checked by us.

### What each version has, and what it lacks
| Version | Package | What it has | What it lacks |
|---|---|---|---|
| Windows | `mare-nox-0.1.0-windows.zip` | The whole game: campaign, free war, watch, saves, recorded tunes, both languages, full screen | Real sound devices not tried. The checks in CI ran on virtual screens without sound |
| Linux | `mare-nox-0.1.0-linux.tar.gz` | As Windows | Needs SDL2; the package holds the library. Real sound devices not tried; the checks in CI ran on virtual screens without sound |
| DOS | `mare-nox-0.1.0-dos.zip` | The same rules and pictures as Windows (checked in DOSBox-X); tunes as notes on a Sound Blaster 8 bit; the mouse; saves | Run on the 486 core of a MiSTer (12 ms a picture) without mouse and sound, not on a real 486. The keys and the mouse on real hardware are untried. Its memory use is planned, not measured. No recorded tunes |
| Commodore 64 | `mare-nox-0.1.0-c64.zip` (the cartridge `mare-nox.crt`) | The intro film, the campaign, a free war without a task, joystick, 1351 mouse and keyboard, saved wars on the cartridge, tunes as notes | Run on the C64 core of a MiSTer with joystick, mouse and keys (the intro, the menus, the start of a mission, Save and Continue without a power-off between), not on a real cartridge. The save path on a C64 Ultimate is untried |
| Amiga | `mare-nox-0.1.0-amiga.zip` (the disk `mare-nox-amiga.adf`, when present in the release) | The campaign and the free war, the title, How to play, both languages, the war with units, orders, groups, building and making units from the BUILD and MAKE tabs, the story with its pictures, words, faces and parts, tunes and effects through the sound chip | Saving in the middle of a war (won missions, the language and the sound level are saved on the disk). Not run on a real A500 or A1200 |
| Web | `mare-nox-0.1.0-web.zip`, and https://www.dionysus.dk/bevy/marenox/ | The whole game in one page, both languages, mouse, touch and keys, the watch of two computers, saves in the browser's storage | Tried in headless Chromium only; the recorded tunes need the page served over http |

### Checked and not checked
- **Checked in CI:** the Windows and Linux programs run without a screen or sound card (dummy drivers) and draw the same
  pictures, checked with sha256; the game runs with AddressSanitizer and UBSan. The Commodore 64
  game is played by joystick, mouse and keys on our Python model of the C64 (c64/test/m64.py) and by joystick in the VICE emulator. The Amiga game runs in the vAmiga
  emulator on an A500 (with 1 MB, and with 512 KB for the message) and an A1200, with free AROS ROMs; its rules
  checksums equal the PC's. We also ran the disk on a MiSTer FPGA, as an A500 with Kickstart 1.3 and as an A1200 with
  Kickstart 3.1. The DOS program runs in DOSBox-X without keys and with the mouse off; its pictures equal the
  PC's. It also ran on the 486 core of a MiSTer: the story and mission 1, 12 ms a picture.
  The Commodore 64 cartridge ran on the C64 core of a MiSTer, with a joystick, a mouse and the keyboard: the intro,
  the menus, a briefing, the start of a mission, Save and Continue. The web page runs in headless Chromium at set screen sizes.
- **Not checked on real hardware:** the DOS, Commodore 64 and Amiga versions have not run on their real machines yet.
  The Windows and Linux programs ran in CI on virtual screens, without sound. The DOS program's keys, mouse and Sound
  Blaster interrupt are not tried on a 486; its memory use is planned, not measured. The Commodore 64 flash and
  save driver and the cartridge's reset stub are not checked on a real cartridge. The Amiga's second floppy drive (DF1)
  is not tested, and real sound devices are not tried on Windows or Linux.

### Licences
- Mare Nox is MIT or Apache-2.0, as you like. The texts are in the repository.
- The Windows and Linux packages hold their third-party licences in `licences/`: SDL2 (zlib licence) and dr_mp3, the
  MP3 decoder (public domain or MIT-0).
- The DOS package holds the licence texts of Open Watcom (Sybase Open Watcom Public Licence 1.0) and DOS/32 Advanced DOS
  Extender in `licences/`, and says that the product uses DOS/32 technology.
- Every package has the game's own two licences in `licences/` too.

### Packages
Each package has a README with the start, the keys and the saves, in English and then in Danish. The file names are
`mare-nox-0.1.0-PLATFORM`; see docs/RELEASE.md for what is inside each.
