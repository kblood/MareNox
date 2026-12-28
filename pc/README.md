# Mare Nox - PC version

This folder holds the PC program: the game core (in `core/`) with a window (SDL2) on Windows and Linux, a headless build that plays scripts without a window, and the test scripts that drive both.

## Build

Python 3 is needed for the build and the data file.

    python pc/pack.py                  makes pc/built/MARENOX.DAT (the art, the words, the sound and the story)
    python pc/build.py sdl             pc/built/marenox(.exe): the program with a window
    python pc/build.py win64           pc/built/win64/marenox.exe: the Windows program, cross-built with mingw-w64
    python pc/build.py head            pc/built/head(.exe): the game without a window, used by the tests
    python pc/package.py               the zip packages for Windows and Linux

Linux needs `libsdl2-dev` (SDL2 from pkg-config). Windows downloads the SDL2 development package once (checked by sha256) into the build cache, never into the repository. The compiler is clang, or gcc when clang is missing; `CC` chooses another one. The code is C89 with `-Wall -Wextra -pedantic -Werror`; it must also compile for Open Watcom on the DOS side (see `dos/`).

To run the program with an AddressSanitizer and UBSan build on Linux:

    CC=clang MARENOX_SANITIZE=1 python pc/build.py head

## Play

Start `marenox` (Windows: `marenox.exe`). The title menu has:

- Campaign - choose a side (the Quorum, the Mandate or the Remnant), then its six missions in order. A mission stays locked until the one before it is won.
- Watch two computers - two computer sides play each other: choose any two of the three sides, the map and start.
- Free war - choose your side and the side against you (the Quorum, the Mandate or the Remnant; the two must differ), one of the eight maps, and start.
- Language - switches between Dansk and English (the title menu shows the other language's name).
- Volume - the sound level (Lyd 1 to 8 af 8).

In a war, the left mouse button selects units and buildings (drag a box to select several) and orders them: a click on the ground moves, a click on an enemy attacks. The right mouse button cancels a choice. A building is placed from its panel on the right: pick it, then click on the ground where it goes. The map scrolls with the arrow keys or WASD, and the minimap in the top right jumps the view. `p` pauses, `+` and `-` change the speed, and `1`-`9` set control groups (Ctrl+number sets, number recalls). Esc deselects first; with nothing chosen it opens the war menu (go on, give up).

The keys listed in `docs/WEB.md` are the ones the PC program is checked against.

Save data goes to `MARENOX.SAV` in the folder of the program. The headless program (`head`) reads and writes its files in the folder named by `NOX_DATA`, or in `pc/built` when that is not set.

## Tests and scripts

`pc/test/*.txt` are scripts for the headless program: `wait N` (pictures of 20 ms), `move X Y`, `click X Y`, `rclick`, `down`/`up`, `key NAME`, `hold NAME`, `free NAME`, `shot FILE.png`, `sound FILE.wav N` and `quit`. Coordinates are in the 320x200 picture.

- `python pc/build.py head` builds the headless program.
- `python pc/test/play.py` writes the generated scripts in `pc/test/` (the menus, the keys, the how-to pages, the free wars). CI checks that they are committed and up to date.
- `python pc/test/play.py run` writes and then runs every script: those in `pc/test/` and the campaign missions (each side's six, the first two also given up, mission 1 run out of its clock, the first mission of each side in English) in `test-results/pc/scripts/`. Pictures go to `test-results/pc/`, named by the game time. Each run uses its own save folder under `test-results/pc/data/`, so a clean run does not need a fresh `MARENOX.SAV`. The last line says how many scripts ran to the end; a script line longer than 399 bytes (a picture name that would be cut) or a script that says it cannot read a line fails the run.
- `pc/test/NAME.c` files are unit checks built with `python pc/build.py test NAME`.

The headless program makes no sound at all (its sound call does nothing). The window tests in CI run on the dummy audio driver, so nothing is played on the CI machine.

CI (`.github/workflows/pc.yml`) builds both programs, runs all the scripts on Linux, runs the window under Xvfb, compares the menu pictures with the Windows program, and runs a separate job with AddressSanitizer and UBSan. The DOS build check and the DOSBox-X timing are in `dos.yml`.

## Not there yet

- No free war or campaign mission is won by a script. The free war against the computer is lost by giving up (the war menu) or by the core falling (`free-army-quorum`: the Quorum's army is lost at about 8 minutes). Mission 1 of the Quorum needs 200 helium in the bank by the 12-minute clock; no script builds that yet.
- The right button on the map with units chosen orders them to move there (hand.c `map_right`); the howto pages and the README say it cancels the choice. The code or the words need a decision; the keys script shows the order (`keys-...-right-click-orders.png`).
- The head program has no middle mouse button and no wheel, so zoom and middle-button drag can only be tested by hand.
- The Open Watcom build of `game.c` for DOS is wired into `dos.yml`; it is run there, not on a 486.
- The PC font's lowercase `æ` is drawn like an `e` at 5 by 7 dots, so "Ødelæg" reads "Ødeleg" in the boxes. The shared glyph table is in `tools/scene.py`; a new design needs a look at the pictures.
