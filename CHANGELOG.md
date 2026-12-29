# Changelog

The changelog is for players. Each release has its own section, named by its version (the release workflow takes the
section as the notes of the GitHub release). See [docs/RELEASE.md](docs/RELEASE.md).

## 0.2.0

- **Amiga war saves.** Save a free war or campaign mission in either of two slots on a writable game disk.
  Continue from the title after a restart with the same camera, speed, pause and war music.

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
