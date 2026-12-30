# Mare Nox - PC version

This folder holds the PC program: the game core (in `core/`) with a window (SDL2) on Windows and Linux, a headless build that plays scripts without a window, and the test scripts that drive both.

## Build

Python 3 is needed for the build and the data file.

    python pc/pack.py                  makes pc/built/MARENOX.DAT (the art, the words, the sound and the story)
    python pc/build.py sdl             pc/built/marenox(.exe): the program with a window
    python pc/build.py win64           pc/built/win64/marenox.exe: the Windows program, cross-built with mingw-w64
    python pc/build.py head            pc/built/head(.exe): the game without a window, used by the tests
    python pc/package.py               the package for this system (the zip on Windows, the tar.gz elsewhere); `python pc/package.py windows linux` for both

Linux needs `libsdl2-dev` (SDL2 from pkg-config). Windows downloads the SDL2 development package once (checked by sha256) into the build cache, never into the repository. The Windows program carries a manifest with UTF-8 as its code page (Windows 10 version 1903 or later), so the saves, the data file and the tunes open from a folder whose path has letters such as æ, ø or å (the user's name, where the program lies).

The recorded tunes (`music.c`, `music/`): the MP3 decoder is dr_mp3 (`pc/music/dr_mp3.h`, copied unchanged from github.com/mackron/dr_libs at commit 7f032b984ae5dd3ab8a58721375aca9200f91965; its licence is public domain or MIT-0, the text is in `pc/music/LICENSE-dr_mp3.txt`). `pc/music/mp3.c` is the only file that includes it; it is not C89, so `build.py` compiles it alone with `-std=gnu99 -w`. The game's own code stays C89. The SDL builds (`sdl`, `win64`) copy `music/full` (the MP3s and `music.json`) into `pc/built/music/full` beside the program. DOS never has any of it: the music files are not in its build. The compiler is clang, or gcc when clang is missing; `CC` chooses another one. The code is C89 with `-Wall -Wextra -pedantic -Werror`; it must also compile for Open Watcom on the DOS side (see `dos/`).

To run the program with an AddressSanitizer and UBSan build on Linux:

    CC=clang MARENOX_SANITIZE=1 python pc/build.py head

## Play

Start `marenox` (Windows: `marenox.exe`). The title menu has:

- Campaign - choose a side (the Quorum, the Mandate or the Remnant), then its six missions in order. A mission stays locked until the one before it is won.
- Watch two computers - two computer sides play each other: choose any two of the three sides, the map and start.
- Free war - choose your side and the side against you (the Quorum, the Mandate or the Remnant; the two must differ), one of the eight maps, and start.
- Language - switches between Dansk and English (the title menu shows the other language's name).
- Volume - the sound level (Lyd 1 to 8 af 8). Volume 0 is music off.
- Free war also has its computer level (easy first, then normal and hard; easy is kept).
- Continue (title) - the newest saved game; Load (title) - any of the four saved places: the side, mission or free war, the game time and the date are shown for each.
- In a war, Esc opens the war menu, which has Save and Load (not in a computer against computer war) and Leave the war. Esc again goes on, so two Escapes do not end a war. Leave the war asks "Forlad krigen?" / "Leave the war?" with three rows: Save and leave ("Gem og forlad" / "Save and leave": the war is saved and the title comes back, where Continue brings it back), Leave ("Forlad" / "Leave": the war ends without a save) and Go on ("Fortsæt" / "Go on", the highlighted row, and Esc too). Closing the window in a war asks the same question; Save and leave or Leave then closes the program. The game also saves itself every 2 minutes in a war. A damaged or foreign save is refused with a sentence, and the game goes on.

The tunes: the Windows and Linux programs play the recorded tunes of `music/full` (the MP3s, read from the folder `music/full` beside the program) with a cross-fade of about a second, and the notes of `music/*.mus` for any tune with no usable file (a missing, empty, cut or non-MP3 file falls back to the notes without a message). A tune that loops jumps back at its loop's end from a second decoder that is kept at the loop's start. Decoding happens in a thread of its own (`pc/music.c`); the sound callback only reads the rings. DOS, C64 and Amiga play the notes only.

In a war, the left mouse button selects units and buildings (drag a box to select several) and orders them: a click on the ground moves, a click on an enemy attacks. The right mouse button sends the chosen units to the place clicked, and cancels a building or aim being placed. A building is placed from its panel on the right: pick it, then click on the ground where it goes. The map scrolls with the arrow keys or WASD, and the minimap in the top right jumps the view. `p` pauses, `+` and `-` change the speed (also on the keypad, and `=`), and `1`-`9` set control groups (Ctrl+number sets, number recalls; the keypad's digits count too). With units chosen, `S` stops them and does not scroll the map. Esc deselects first; with nothing chosen it opens the war menu (go on, leave the war, give up).

The keys listed in `docs/WEB.md` are the ones the PC program is checked against.

Settings (language, sound, advice, the free war's computer level) and the progress of the campaign go to `MARENOX.SAV` in the user's preferences folder (SDL_GetPrefPath on Windows and Linux; beside the program on DOS). The saved games are `NOX1.SAV`, `NOX2.SAV`, `NOX3.SAV` (by hand) and `NOXAUTO.SAV` (written every 2 minutes in a war and when the window is closed in a war); each is written under a new name (NOXn.NEW); then the old one is renamed to NOXn.OLD, the new one to NOXn.SAV, and the old one is removed. So the old save is never removed before the new one stands, on every system. At the start, a change that stopped half way is finished: a whole NOXn.NEW with no NOXn.SAV is taken as the save, a NOXn.OLD with no NOXn.SAV is taken back, and a NOXn.OLD beside a save is removed. The headless program (`head`) reads and writes its files in the folder named by `NOX_DATA`, or in `pc/built` when that is not set.

## Tests and scripts

`pc/test/*.txt` are scripts for the headless program: `wait N` (pictures of 20 ms), `move X Y`, `click X Y`, `rclick`, `down`/`up`, `key NAME`, `hold NAME`, `free NAME`, `shot FILE.png`, `sound FILE.wav N` and `quit`. Coordinates are in the 320x200 picture. The plan scripts also use `tile X Y` (a ground click, the small map first when the tile is off the view), `own KIND` / `own? KIND` (a click on our building), `unit TAG`, `until COND` (time, helium, sand, houses, units, gone, queue, free, stand, over, won), the core's orders `army`, `group` and `hunt army` / `hunt kind K` / `hunt unit I`, and `? LINE` (the line counts only while the war goes on); `head.c` has the list. `NOX_TRACE=1` in the environment writes every script line to stderr with its game second.
Houses and units in `until` count both sides, as `core/mission.c` does.

- `python pc/build.py head` builds the headless program.
- `python pc/test/play.py` writes the generated scripts in `pc/test/` (the menus, the keys, the how-to pages, the free wars). CI checks that they are committed and up to date.
- `python pc/test/play.py run` writes and then runs every script, four at a time: those in `pc/test/`, and the generated ones in `test-results/pc/scripts/`: the campaign missions (each side's six, the first two also given up, mission 1 run out of its clock, the first mission of each side in English) and the mission plans (`mission-*-win`, `mission-*-lost`). Pictures go to `test-results/pc/`, named by the game time. Each run uses its own save folder under `test-results/pc/data/`, so a clean run does not need a fresh `MARENOX.SAV`. The last line says how many scripts ran to the end; a script line longer than 399 bytes (a picture name that would be cut) or a script that says it cannot read a line fails the run.
- `saves-da`, `saves-en` and `saves-damaged-da` (made by `play.py`) are the pictures of the saves: the war menu, the Save and Load place lists (side, war, game time, date), the two-minute save, the title with Continue and Load, and a damaged file's sentence. They write to `test-results/pc/`.
- `pc/test/NAME.c` files are unit checks built with `python pc/build.py test NAME`. `pak` (the data file: whole, cut, not ours, missing) writes `pc/built/pak-test.dat` and `saves` (a save keeps its two-hour game time) writes `pc/built/saves-test.bin`; each removes its own file again, and neither needs `NOX_DATA`. `hand` with `NOX_AIM_CHECK=1` (`./pc/built/test-hand FILE`, where FILE is any script, e.g. `quit`) checks the burning glass's and the driver's refusals against the core, and exits. `names` checks the war panel's cells: every unit and building of the three sides, in Danish and English, has a name no wider than a cell (`cell_name` in `pc/base.c`: the full name, or the short one of `short_*` in `pc/words.toml`). The music ones (`music-jump`, `music-fade`, `music-missing`, `music-volume`, `music-mem`, `music-time`) run from the repository folder (they read `music/full`) and open no device: the jump (the samples after the loop's jump are the samples at its start, straight through and by seek), the cross-fade (calm, battle, calm in quick order, then a victory), missing, empty, cut and junk files, volume and music off, the memory, and the decoding time (it must be at least ten times the speed of the music).

The headless program makes no sound at all (its sound call does nothing). The window tests in CI run on the dummy audio driver, so nothing is played on the CI machine.

CI (`.github/workflows/pc.yml`) builds both programs, runs all the scripts on Linux, runs the window under Xvfb, compares the menu pictures with the Windows program, and runs a separate job with AddressSanitizer and UBSan. The DOS build check and the DOSBox-X timing are in `dos.yml`.

## Not there yet

- No free war is won by a script. The free war against the computer is lost by giving up (the war menu) or by the core falling (`free-army-quorum`: the Quorum's army is lost at about 8 minutes). Every campaign mission has a win plan from `missions/*.toml` (`mission-NAME-win`, which reach the victory box and the scenes after it); all 18 win in the headless program. Mandate-6 also has the hidden ending (`mission-mandate-6-hidden`, a save with every sixth won). Quorum-1 is lost by the clock with its words (`mission-quorum-1-lost`). Every campaign mission is also played by doing nothing until it is lost (`mission-NAME-idle`, and `-en` in English): the end box then gives the one reason that happened: the clock, the main building (the core, the landing or the minehead), a give up, or else the mission's own words of its loss.
- The plan scripts click the panel and the ground the way a player does, except `army`, `group` and `hunt`, which call the core's orders because a mouse cannot give them (`army` is the same as a box, a key and a click on the ground). The order of a mission's play lists is taken from a run of the core's own player (`core/missions.py`, seed 1): each line goes in the order the core finishes it, so a list that waits does not hold back the others. An `again` list is written out once for each time the core repeats it, and its lines count only while the war goes on.
The win scripts (`mission-NAME-win`, one per mission of `missions/`) win in the headless program: all 18 missions, checked with `python pc/test/play.py run` (each script ends at the victory box). Their order of lists comes from the core's own player, so a change to a mission's timetable needs the scripts made again (`python pc/test/play.py`) and run.
- The head program has no middle mouse button and no wheel, so zoom and middle-button drag can only be tested by hand.
- The Open Watcom build of `game.c` for DOS is wired into `dos.yml`; it is run there, not on a 486.
- The PC font's lowercase `æ` is a PC-only design in `pc/pack.py` (`AE_LOWER`), 7 dots wide with its own advance of 8 (`ADVANCE`, written as `fontadv` in the data file; the other letters advance 6). Looked at at 6x beside `fortsætte`, `kæmper`, `lægge` and `træk`. The capital `Æ` is the shared one, not looked at again.
