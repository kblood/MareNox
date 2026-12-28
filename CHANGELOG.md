# Changelog

The changelog is for players. Each release has its own section, named by its version (the release workflow takes the
section as the notes of the GitHub release). See [docs/RELEASE.md](docs/RELEASE.md).

## 0.1.0

Mare Nox is a small real-time strategy game about a war for the Moon. You look down on the Moon's ground, build a base
on sand and helium, and fight with three sides that each live in their own way. One rules core runs on all of them: the
same numbers, the same missions and the same war, for the Commodore 64, the Amiga, DOS, Windows, Linux and the web.

### The three sides
- **The Quorum** - many and near each other. Its motes fly to a field you give the hive; a signal from its masts keeps
  the army at full pace, and its units hit harder when they stand together. Its weak spot is the masts.
- **The Mandate** - few, and worth keeping. Its haulers carry more sand and are slow and strong; a crew gets out of a
  lost vehicle and can be brought home. Every loss hurts.
- **The Remnant** - from below. Its borers dig in and bring sand home under the ground; its shafts link up across the
  map; its units hide, lay mines and take over damaged machines. In the open it is the weakest.

Each side has its own big weapon, dear and seen by the enemy when it is ready. It wounds a base but does not end a war.

### Missions and war
- **The campaign: 18 missions.** Six for each side, in order. A mission stays locked until the one before it is won.
  Every mission says in one sentence what it wants: destroy the buildings, hold a place, get somebody out, or last
  until the shadow has passed a number of times.
- **The free war.** Choose your side, the side against you, one of eight maps, and the computer's level (easy, normal
  or hard). Or watch two computers play each other.
- **The shadow.** A band of night moves over the map from south to north. Solar power stops in it, everybody sees less,
  and the Quorum fights harder. Plan for it.
- **Saves.** Four save places, with the side, the mission or the free war, the time and the date shown for each.
  In a war the game saves itself every 2 minutes and when the window closes. A damaged save is refused with a message.

### Films, story and music
- **The story** comes between the missions: an intro, a briefing before each war, a film after a win or a loss, and the
  ends of the campaign. The story is written in Danish and in English; the menus are too, and you can switch in the
  title menu.
- **The films** on the Commodore 64 are the same story scenes, played on the cartridge.
- **The music** on Windows, Linux and the web is a set of recorded tunes that cross-fade between the menu, the calm and
  the battle. DOS, the Commodore 64 and the Amiga play the tunes as notes. The tunes are our own, made from our own
  descriptions.

### What each platform needs
- **Windows** (`mare-nox-0.1.0-windows.zip`): Windows 10 version 1903 or later. Unzip the whole folder and start
  `marenox.exe`. The package holds SDL2 and the tunes; keep them beside the program.
- **Linux** (`mare-nox-0.1.0-linux.tar.gz`): unpack it and start `./marenox` from its folder. The package holds the SDL2
  library when the build system had it; if your system refuses it, install SDL2 from your distribution.
- **DOS** (`mare-nox-0.1.0-dos.zip`): a 486 with a mouse driver (int 33h) and VGA mode 13h. Keep `MARENOX.EXE`,
  `MARENOX.DAT` and `README.TXT` together and start `MARENOX`. `MARENOX -mute` runs without sound; a Sound Blaster 8 bit
  is used when the BLASTER variable is set. The program is planned for 8 MB of memory; see the notes below.
- **Commodore 64** (`mare-nox-0.1.0-c64.crt`): a PAL C64 with a joystick in port 2, and an EasyFlash cartridge image.
  Write it to an EasyFlash cartridge, or open it in a C64 Ultimate or Ultimate-II+. No ROM is needed.
- **Amiga** (`mare-nox-0.1.0-amiga.adf`, when present in the release): an 880 KB disk that boots from DF0. It runs on an
  A500 with 512 KB of chip memory and 512 KB of slow memory, or on an A1200. The disk holds no ROM; the machine's own
  system ROM is used.
- **Web** (`mare-nox-0.1.0-web.zip`, and the same game at https://www.dionysus.dk/marenox/): one page, `mare-nox.html`,
  that plays in a current browser with no server and no install. The recorded tunes play when the page is served over
  http from the folder that also holds `music/full`.

### Checked and not checked
- **Checked in CI:** the Windows and Linux programs run without a screen or sound card (dummy drivers and a virtual
  display) and draw the same pictures. The Commodore 64 game runs on a small C64 of our own and in the VICE emulator.
  The Amiga game runs in the vAmiga emulator on an A500 and an A1200, with free AROS ROMs. The DOS program runs in
  DOSBox-X without keys, with the mouse off and with sound only as DOSBox-X offers it. The web page runs in headless Chromium at set screen sizes.
- **Not checked on real hardware:** no real 486, MiSTer or other DOS machine has run the DOS program yet; its keys and
  mouse on a real machine are not tried, and its memory use is planned, not measured. The Commodore 64 flash and save
  driver and the cartridge's reset stub are not yet checked on a real cartridge, nor the save path on a C64 Ultimate.
  The Amiga game has not run on a real A500 or A1200, and the second floppy drive (DF1) is not tested. Real sound
  devices are not tried on Windows or Linux.

### Licences
- Mare Nox is MIT or Apache-2.0, as you like. The texts are in the repository.
- The Windows and Linux packages hold their third-party licences in `licences/`: SDL2 (zlib licence) and dr_mp3, the
  MP3 decoder (public domain or MIT-0).
- The DOS package does not yet hold the licence texts of Open Watcom and DOS/32 Advanced DOS Extender; its README says
  that the product uses DOS/32 technology. This is to be added before a sale (see docs/DOS.md).
